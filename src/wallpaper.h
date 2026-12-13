// Only retain the wallpaper rectangle behind the clock. No screen capture.
typedef struct { BYTE b,g,r,a; } Pixel;
typedef struct { int x,y,w,h; Pixel *data; BOOL valid; } Patch;
static Patch bg;
static void *reserve(size_t size){
    return VirtualAlloc(NULL,size,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE);
}
static void discard(void *p){ if(p) VirtualFree(p,0,MEM_RELEASE); }
static void invalidate(void){ discard(bg.data); bg=(Patch){0}; }

static void sourceFor(RECT *r,WCHAR *path,int *mode,COLORREF *fill){
    *fill=GetSysColor(COLOR_BACKGROUND);
    DWORD style=10,tile=0;
    WCHAR s[16]={0}; DWORD len=sizeof(s);
    if(!RegGetValueW(HKEY_CURRENT_USER,L"Control Panel\\Desktop",L"WallpaperStyle",RRF_RT_REG_SZ,NULL,s,&len))
        style=_wtoi(s);
    len=sizeof(s);
    if(!RegGetValueW(HKEY_CURRENT_USER,L"Control Panel\\Desktop",L"TileWallpaper",RRF_RT_REG_SZ,NULL,s,&len))
        tile=_wtoi(s);
    *mode=tile?DWPOS_TILE:style==0?DWPOS_CENTER:style==2?DWPOS_STRETCH:style==6?DWPOS_FIT:style==22?DWPOS_SPAN:DWPOS_FILL;
    SystemParametersInfoW(SPI_GETDESKWALLPAPER,MAX_PATH,path,0);
    if(GetSystemMetrics(SM_CMONITORS)>1){
        IDesktopWallpaper *desk=NULL;
        const GUID clsid={0xc2cf3110,0x460e,0x4fc1,{0xb9,0xd0,0x8a,0x1c,0x0c,0x9c,0xc4,0xbd}};
        const GUID iid={0xb92b56a9,0x8b55,0x4e14,{0x9a,0x89,0x01,0x99,0xbb,0xb6,0xf9,0x3b}};
        if(SUCCEEDED(CoCreateInstance(&clsid,NULL,CLSCTX_ALL,&iid,(void**)&desk))){
            UINT n=0;
            IDesktopWallpaper_GetMonitorDevicePathCount(desk,&n);
            for(UINT k=0;k<n;k++){
                LPWSTR id=NULL,wall=NULL; RECT m;
                if(FAILED(IDesktopWallpaper_GetMonitorDevicePathAt(desk,k,&id))) continue;
                BOOL found=SUCCEEDED(IDesktopWallpaper_GetMonitorRECT(desk,id,&m)) && EqualRect(&m,r);
                if(found && SUCCEEDED(IDesktopWallpaper_GetWallpaper(desk,id,&wall)) && wall)
                    lstrcpynW(path,wall,MAX_PATH);
                CoTaskMemFree(id);
                CoTaskMemFree(wall);
                if(found) break;
            }
            IDesktopWallpaper_Release(desk);
        }
    }
    if(*mode==DWPOS_SPAN){
        r->left=GetSystemMetrics(SM_XVIRTUALSCREEN);
        r->top=GetSystemMetrics(SM_YVIRTUALSCREEN);
        r->right=r->left+GetSystemMetrics(SM_CXVIRTUALSCREEN);
        r->bottom=r->top+GetSystemMetrics(SM_CYVIRTUALSCREEN);
    }
}

#define RELEASE_IF(T,v) do { if(v) T##_Release(v); } while(0)
#define TRY_WIC(call) do{if(FAILED(call)) goto cleanup;}while(0)
static BOOL decode(const WCHAR *path,RECT screen,int mode){
    IWICImagingFactory *factory=NULL;
    IWICBitmapDecoder *decoder=NULL;
    IWICBitmapFrameDecode *frame=NULL;
    IWICBitmapScaler *scale=NULL;
    IWICFormatConverter *convert=NULL;
    UINT ow,oh;
    BOOL ok=FALSE;
    TRY_WIC(CoCreateInstance(&CLSID_WICImagingFactory,NULL,CLSCTX_INPROC_SERVER,&IID_IWICImagingFactory,(void**)&factory));
    TRY_WIC(IWICImagingFactory_CreateDecoderFromFilename(factory,path,NULL,GENERIC_READ,WICDecodeMetadataCacheOnDemand,&decoder));
    TRY_WIC(IWICBitmapDecoder_GetFrame(decoder,0,&frame));
    TRY_WIC(IWICBitmapFrameDecode_GetSize(frame,&ow,&oh));
    if(!ow||!oh||ow>65535||oh>65535) goto cleanup;
    int sw=screen.right-screen.left,sh=screen.bottom-screen.top;
    int dw=ow,dh=oh;
    if(mode==DWPOS_STRETCH){dw=sw;dh=sh;}
    if(mode==DWPOS_FILL || mode==DWPOS_FIT || mode==DWPOS_SPAN){
        double a=(double)sw/ow,b=(double)sh/oh;
        double factor=mode==DWPOS_FIT?min(a,b):max(a,b);
        if(factor*ow>65535 || factor*oh>65535) goto cleanup;
        dw=max(1,(int)(ow*factor+.5)); dh=max(1,(int)(oh*factor+.5));
    }
    IWICBitmapSource *src=(IWICBitmapSource*)frame;
    if(dw!=(int)ow || dh!=(int)oh){
        TRY_WIC(IWICImagingFactory_CreateBitmapScaler(factory,&scale));
        TRY_WIC(IWICBitmapScaler_Initialize(scale,src,dw,dh,WICBitmapInterpolationModeLinear));
        src=(IWICBitmapSource*)scale;
    }
    TRY_WIC(IWICImagingFactory_CreateFormatConverter(factory,&convert));
    TRY_WIC(IWICFormatConverter_Initialize(convert,src,&GUID_WICPixelFormat32bppBGR,WICBitmapDitherTypeNone,NULL,0,WICBitmapPaletteTypeCustom));
    int dx=screen.left+(sw-dw)/2-bg.x,dy=screen.top+(sh-dh)/2-bg.y;
    if(mode==DWPOS_TILE){
        dx=((-bg.x%dw)-dw)%dw; dy=((-bg.y%dh)-dh)%dh;
    }
    int stride=bg.w*4;
    for(int y=dy;y<bg.h;y+=dh){
        for(int x=dx;x<bg.w;x+=dw){
            int left=max(0,x),top=max(0,y);
            WICRect region={left-x,top-y,min(bg.w,x+dw)-left,min(bg.h,y+dh)-top};
            if(region.Width>0 && region.Height>0){
                int i=top*bg.w+left;
                TRY_WIC(IWICFormatConverter_CopyPixels(convert,&region,stride,4*(bg.w*bg.h-i),(BYTE*)(bg.data+i)));
            }
            if(mode!=DWPOS_TILE) break;
        }
        if(mode!=DWPOS_TILE) break;
    }
    ok=TRUE;
cleanup:
    RELEASE_IF(IWICFormatConverter,convert);
    RELEASE_IF(IWICBitmapScaler,scale);
    RELEASE_IF(IWICBitmapFrameDecode,frame);
    RELEASE_IF(IWICBitmapDecoder,decoder);
    RELEASE_IF(IWICImagingFactory,factory);
    return ok;
}

static BOOL wallpaper(int x,int y,int w,int h,RECT monitor,const WCHAR *override){
    if(bg.data && bg.x==x && bg.y==y && bg.w==w && bg.h==h) return TRUE;
    invalidate();
    bg=(Patch){x,y,w,h,reserve((size_t)w*h*4),FALSE};
    if(!bg.data) return FALSE;
    WCHAR path[MAX_PATH]={0}; COLORREF fill=0; int mode=DWPOS_FILL;
    if(override) lstrcpynW(path,override,MAX_PATH);
    else sourceFor(&monitor,path,&mode,&fill);
    Pixel flat={GetBValue(fill),GetGValue(fill),GetRValue(fill),255};
    for(int i=0;i<w*h;i++) bg.data[i]=flat;
    bg.valid=!path[0]||decode(path,monitor,mode);
    return TRUE;
}
