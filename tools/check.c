// Offline rendering smoke test. No windows or changes to user settings.
#include "../src/clock.h"
#include <stdio.h>
int main(void) {
    CoInitializeEx(NULL,COINIT_APARTMENTTHREADED);
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    RECT monitor={0,0,GetSystemMetrics(SM_CXSCREEN),GetSystemMetrics(SM_CYSCREEN)};
    SYSTEMTIME t={0};GetLocalTime(&t);
    opt=defaults;
    opt.cx=monitor.right/2;opt.cy=monitor.bottom/2;
    LARGE_INTEGER freq,begin,end;
    QueryPerformanceFrequency(&freq);
    const ClockFont tests[]={{{0},0,0},{L"Segoe UI",700,0},{L"Georgia",700,1},
        {L"Impact",400,0},{L"Arial Black",900,0},{L"Bahnschrift",700,0},{L"Consolas",700,0}};
    for(int run=0;run<10+DATE_FMT_COUNT*DATE_POS_COUNT;run++){
        int mode=run%4;
        opt=defaults;
        opt.cx=monitor.right/2;opt.cy=monitor.bottom/2;
        if(run<10){
            opt.font=tests[run<4?0:run-3];
            opt.date=mode==1;
            opt.twelve=mode==2;
            opt.size=mode==2?40:mode==3?185:100;
            opt.stretch=mode==3?175:100;
            opt.bend=mode==3?190:100;
            opt.fill=mode==3?74:42;
        }else{
            int dr=run-10;
            opt.date=1;
            opt.datePos=dr/DATE_FMT_COUNT;
            opt.dateFormat=dr%DATE_FMT_COUNT;
            opt.dateSize=opt.datePos?145:100;
            opt.rim=dr==0?0:dr==1?25:dr==2?45:130;
            opt.opacity=dr==1?65:dr==2?80:100;
            if(opt.dateFormat==DATE_FMT_CN) opt.dateFont=(ClockFont){L"Microsoft YaHei UI",600,0};
        }
        for(int i=0;i<=24;i++){
            t.wHour=i%24;t.wMinute=i%2?60-i:i;
            Layout l=layout(monitor,t);
            Surface s=render(l,NULL);
            if(!s.dc||!bg.valid)return 1;
            if(opt.font.face[0]){
                int hour=opt.twelve?(t.wHour+11)%12+1:t.wHour;
                int digits[]={hour/10,hour%10,10,t.wMinute/10,t.wMinute%10};
                float *mask=reserve((size_t)l.w*l.h*sizeof(float));
                if(!mask || !fontMask(s.dc,&opt.font,l,digits,opt.twelve&&hour<10,mask))return 4;
                discard(mask);
            }
            int occupied=0, minAlpha=200*opt.opacity/100;
            for(int p=0;p<l.w*l.h;p++){
                Pixel v=s.pixels[p];
                if(v.r>v.a||v.g>v.a||v.b>v.a)return 2;
                if(v.a>minAlpha)occupied++;
            }
            if(occupied<l.w*l.h/25)return 3;
            releaseSurface(s);
            if(i==0) QueryPerformanceCounter(&begin);
        }
        QueryPerformanceCounter(&end);
        printf("size %d%%, stretch %d%%, date %d(pos=%d,fmt=%d), twelve %d, mean %.2f ms/frame incl. checks\n",
            opt.size,opt.stretch,opt.date,opt.datePos,opt.dateFormat,opt.twelve,1000.*(end.QuadPart-begin.QuadPart)/freq.QuadPart/24.);
    }
    invalidate();
    CoUninitialize();
    return 0;
}
