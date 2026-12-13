#include "../src/clock.h"
#include <stdio.h>

int wmain(int argc, WCHAR **argv){
    if(argc<3) return 1;
    CoInitializeEx(NULL,COINIT_APARTMENTTHREADED);
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    SYSTEMTIME time;
    GetLocalTime(&time);
    opt=defaults;
    if(argc>3) {int n=_wtoi(argv[3]); time.wHour=n/100; time.wMinute=n%100;}
    if(argc>4) opt.date=_wtoi(argv[4]);
    if(argc>5) opt.stretch=_wtoi(argv[5]);
    if(argc>6) opt.fill=_wtoi(argv[6]);
    if(argc>7) opt.size=_wtoi(argv[7]);
    if(argc>8 && lstrcmpW(argv[8],L"-")){
        lstrcpynW(opt.font.face,argv[8],LF_FACESIZE);
        opt.font.weight=argc>9?_wtoi(argv[9]):700;
        HDC dc=CreateCompatibleDC(NULL);
        BOOL supported=fontMask(dc,&opt.font,(Layout){0},NULL,0,NULL);
        DeleteDC(dc);
        if(!supported) return 4;
    }
    if(argc>10){
        int pos=_wtoi(argv[10]);
        if(pos>=0 && pos<DATE_POS_COUNT) opt.datePos=pos;
    }
    if(argc>11){
        int fmt=_wtoi(argv[11]);
        if(fmt>=0 && fmt<DATE_FMT_COUNT) opt.dateFormat=fmt;
    }
    if(argc>12 && lstrcmpW(argv[12],L"-")){
        lstrcpynW(opt.dateFont.face,argv[12],LF_FACESIZE);
        opt.dateFont.weight=argc>13?_wtoi(argv[13]):600;
    }
    if(argc>14){
        int ds=_wtoi(argv[14]);
        if(ds>=60 && ds<=200) opt.dateSize=ds;
    }
    if(argc>15){
        int rim=_wtoi(argv[15]);
        if(rim>=0 && rim<=150) opt.rim=rim;
    }
    if(argc>16){
        int op=_wtoi(argv[16]);
        if(op>=20 && op<=100) opt.opacity=op;
    }
    RECT screen={0,0,GetSystemMetrics(SM_CXSCREEN),GetSystemMetrics(SM_CYSCREEN)};
    opt.cx=screen.right/2;opt.cy=screen.bottom*16/100;
    Layout l=layout(screen,time);
    int pad=min(l.y,60);
    l.w+=160; l.h+=2*pad; l.x-=80;l.y-=pad;l.top+=pad;
    Surface s=render(l,argv[1][0]=='-'?NULL:argv[1]);
    if(!s.dc||!bg.valid) return 2;
    for(int i=0;i<l.w*l.h;i++){
        Pixel *p=s.pixels+i,b=bg.data[i];
        p->b+=b.b*(255-p->a)/255; p->g+=b.g*(255-p->a)/255;p->r+=b.r*(255-p->a)/255;p->a=255;
    }
    FILE *f=_wfopen(argv[2],L"wb");
    if(!f) return 3;
    BITMAPFILEHEADER head={0x4d42,54+l.w*l.h*4,0,0,54};
    BITMAPINFOHEADER info={40,l.w,-l.h,1,32,BI_RGB};
    fwrite(&head,sizeof(head),1,f);fwrite(&info,40,1,f);fwrite(s.pixels,4,l.w*l.h,f);fclose(f);
    releaseSurface(s);invalidate();CoUninitialize();
    return 0;
}
