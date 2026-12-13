#include "digits.h"
#include "wallpaper.h"

typedef struct {
    WCHAR face[LF_FACESIZE];
    int weight,italic;
} ClockFont;
typedef struct {
    int cx,cy,size,stretch,bend,fill,date,twelve,through,shadow,lockDrag;
    ClockFont font;
} Options;
static const Options defaults={0,0,100,100,100,42,0,0,0,1,0,{{0},0,0}};
static Options opt;
typedef struct {
    int x,y,w,h;
    float sx,sy,top;
    SYSTEMTIME now;
    RECT monitor;
} Layout;

static Layout layout(RECT screen,SYSTEMTIME time){
    int sw=screen.right-screen.left,sh=screen.bottom-screen.top;
    float sx=min(sw/1510.f,sh/850.f)*opt.size*.01f;
    sx=min(3.3f,min(sx,(sw-2)/534.f));
    float sy=sx*opt.stretch*.01f;
    float top=30*sx+(opt.date?38*sx:0);
    int w=(int)ceilf(534*sx),h=(int)ceilf(top+150*sy+30*sx);
    return (Layout){opt.cx-w/2,opt.cy-h/2,w,h,sx,sy,top,time,screen};
}
#include "fonts.h"
static void typeset(Layout l,float *field,HDC dc){
    int hour=l.now.wHour;
    if(opt.twelve) hour=(hour+11)%12+1;
    int digits[]={hour/10,hour%10,10,l.now.wMinute/10,l.now.wMinute%10};
    int first=opt.twelve && hour<10;
    if(opt.font.face[0] && fontMask(dc,&opt.font,l,digits,first,field)) return;
    int width=0;
    for(int i=first;i<5;i++) width+=widths[digits[i]]+(i==first?0:i==2||i==3?12:8);
    float x=(l.w-width*l.sx)*.5f;
    for(int i=first;i<5;i++){
        if(i!=first) x+=(i==2||i==3?12:8)*l.sx;
        int d=digits[i];
        raster(field,l.w,l.h,d,x,l.top,l.sx,l.sy);
        x+=widths[d]*l.sx;
    }
}

static float unit(float f){return f<0?0:f>1?1:f;}
static BYTE channel(float f){return f<0?0:f>255?255:(BYTE)(f+.5f);}
static float sq(float f){return f*f;}
static float gauss(float d){ return 1/(1+d*d*(1+.65f*d*d)); }

// Subpixel signed distance. Two chamfer sweeps propagate the outline seeds.
static void distanceField(float *a,int w,int h){
    int n=w*h;
    for(int i=0;i<n;i++){
        float f=a[i];
        a[i]=f<=.001f?-1000.f:f>=.999f?1000.f:f-.5f;
    }
    for(int dir=1;dir>=-1;dir-=2){
        int dy=w*dir;
        for(int y=1;y<h-1;y++){
            int i=dir>0?y*w+1:(h-y)*w-2;
            for(int x=1;x<w-1;x++,i+=dir){
                float f=a[i],sign=f<0?-1.f:1.f;
                float best=f*sign;
                if(best<=.5f) continue;
                float side=a[i-dir]*sign,above=a[i-dy]*sign;
                float d1=a[i-dy-dir]*sign,d2=a[i-dy+dir]*sign;
                float straight=min(side,above),diag=min(d1,d2);
                float s=straight<-.5f?.5f:straight+1;
                float d=diag<-.5f?.7071f:diag+1.4142f;
                a[i]=sign*min(best,min(s,d));
            }
        }
    }
}

static Pixel sample(float x,float y){
    x=min(bg.w-1.01f,max(0.f,x));y=min(bg.h-1.01f,max(0.f,y));
    int ix=(int)x,iy=(int)y;
    float u=x-ix,v=y-iy;
    Pixel *p=bg.data+iy*bg.w+ix,*q=p+bg.w;
    #define MIX(c) (BYTE)(((1-u)*p[0].c+u*p[1].c)*(1-v)+((1-u)*q[0].c+u*q[1].c)*v+.5f)
    Pixel res={MIX(b),MIX(g),MIX(r),255};
    #undef MIX
    return res;
}
static void box(float *src,float *dst,int w,int h,int r){
    for(int y=0;y<h;y++){
        float total=0;
        for(int x=0;x<2*r;x++) total+=src[y*w+x];
        for(int x=r;x<w-r;x++){
            total+=src[y*w+x+r];
            dst[x*h+y]=total/(2*r+1);
            total-=src[y*w+x-r];
        }
    }
}
static void shade(Layout l,float *field,Pixel *out){
    int w=l.w,h=l.h;
    float scale=l.sx,base=opt.fill*.01f;
    int k=max(1,(int)(2.4f*scale+.5f)),dy=k*w;
    float bend=opt.bend*.01f;
    float *smooth=reserve((size_t)w*h*sizeof(float));
    if(smooth){
        box(field,(float*)out,w,h,k);
        box((float*)out,smooth,h,w,k);
        ZeroMemory(out,(size_t)w*h*4);
    }else smooth=field;
    for(int y=k;y<h-k;y++){
        for(int x=k;x<w-k;x++){
            int i=y*w+x;
            float sd=field[i],d=sd/scale;
            if(d < -25) continue;
            float mask=unit(sd+.5f);
            float shadow=0;
            if(opt.shadow && mask<1){
                float below=-field[max(i-(int)(4*scale)*w,0)]/scale;
                shadow=(.24f*gauss(max(below,0.f)/7.f)+.22f*gauss(d/1.7f))*unit((d+25)*.14f);
            }
            if(!mask){out[i].a=channel(255*shadow); continue;}
            float nx=(smooth[i+k]-smooth[i-k])/(2*k);
            float ny=(smooth[i+dy]-smooth[i-dy])/(2*k);
            float norm=sqrtf(nx*nx+ny*ny+.002f);
            nx/=max(norm,1.f);ny/=max(norm,1.f);
            float edge=unit(1-max(d,smooth[i]/scale)/15.f);
            float shift=scale*bend*(9.f*edge+17.f*edge*edge);
            // Sample the curved wall of the lens with slight RGB dispersion.
            float u=x+nx*shift, v=y+ny*shift;
            Pixel glass=sample(u,v);
            if(shift>2){
                float spread=.055f*shift;
                glass.r=sample(u+nx*spread,v+ny*spread).r;
                glass.b=sample(u-nx*spread,v-ny*spread).b;
            }
            float light=nx*.54f+ny*.84f, diagonal=nx*.84f-ny*.54f;
            float rim=gauss((sd-.86f*scale)/(.66f*scale+.22f));
            float bright=sq(light);
            float reflection=gauss((d-3.2f)/2.9f)*(.08f+.26f*bright);
            float shine=rim*(.36f+.75f*bright)+reflection
                +.15f*gauss((d-7.5f)/4.f)*sq(diagonal)*edge;
            float shade=.24f*gauss((d-2.9f)/1.65f)*sq(diagonal)+.11f*edge;
            float veil=base*(.76f+.34f*unit(1-(y-l.top)/(150*l.sy)))+.065f*light*edge;
            float lum=(glass.r*2+glass.g*5+glass.b)*.125f;
            // Bright backgrounds need a darker bevel to stay legible.
            shade+=unit((lum-172)/70)*(.16f*gauss((d-3)/3.f)+.07f);
            float tint=unit(veil+shine*(1-veil));
            float pass=(1-tint)*(1-shade);
            float a=bg.valid?.965f:unit(base+shine+.09f);
            float alpha=mask*a;
            #define COLOR(c,white) channel(min(255.f,(pass*(lum+(glass.c-lum)*1.12f)+tint*white))*alpha)
            out[i]=(Pixel){COLOR(b,255),COLOR(g,253),COLOR(r,250),channel(255*(alpha+shadow*(1-mask)))};
            #undef COLOR
        }
    }
    if(smooth!=field) discard(smooth);
}

static void dateText(Layout l,HDC dc,Pixel *out){
    WCHAR text[64];
    wsprintfW(text,L"%d月%d日  星期%c",l.now.wMonth,l.now.wDay,L"日一二三四五六"[l.now.wDayOfWeek]);
    HFONT font=CreateFontW(-(int)(23*l.sx+.5f),0,0,0,600,0,0,0,DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,DEFAULT_PITCH,L"Microsoft YaHei UI");
    if(!font) return;
    HGDIOBJ prev=SelectObject(dc,font);
    SetTextColor(dc,RGB(255,255,255)); SetBkMode(dc,TRANSPARENT);
    RECT r={0,(LONG)(l.top-48*l.sx),l.w,(LONG)(l.top-12*l.sx)};
    DrawTextW(dc,text,-1,&r,DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_NOPREFIX);
    GdiFlush();
    for(int y=r.bottom+3;y>=r.top-1;y--){
        for(int x=1;x<l.w-1;x++){
            Pixel *p=out+y*l.w+x;
            int v=p->g*235/255;
            int shadow=opt.shadow?(p[-l.w].g*2+p[-l.w-1].g+p[-l.w+1].g)/12:0;
            *p=(Pixel){v,v,v,v+shadow*(255-v)/255};
        }
    }
    SelectObject(dc,prev);DeleteObject(font);
}

typedef struct { HDC dc; HBITMAP bitmap; HGDIOBJ old; Pixel *pixels; } Surface;
static void releaseSurface(Surface s){
    if(s.old) SelectObject(s.dc,s.old);
    if(s.bitmap) DeleteObject(s.bitmap);
    if(s.dc) DeleteDC(s.dc);
}
static Surface render(Layout l, const WCHAR *path){
    Surface s={0};
    if(!wallpaper(l.x,l.y,l.w,l.h,l.monitor,path)) return s;
    BITMAPINFO info={0};
    info.bmiHeader=(BITMAPINFOHEADER){sizeof(BITMAPINFOHEADER),l.w,-l.h,1,32,BI_RGB,0,0,0,0,0};
    float *field=reserve((size_t)l.w*l.h*sizeof(float));
    s.dc=CreateCompatibleDC(NULL);
    s.bitmap=CreateDIBSection(s.dc,&info,DIB_RGB_COLORS,(void**)&s.pixels,NULL,0);
    if(!field || !s.dc || !s.bitmap){
        discard(field); releaseSurface(s); return (Surface){0};
    }
    s.old=SelectObject(s.dc,s.bitmap);
    ZeroMemory(s.pixels,(size_t)l.w*l.h*4);
    typeset(l,field,s.dc);
    distanceField(field,l.w,l.h);
    shade(l,field,s.pixels);
    if(opt.date) dateText(l,s.dc,s.pixels);
    discard(field);
    return s;
}
