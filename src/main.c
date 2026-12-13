#include "clock.h"
#include <imm.h>
#include <commdlg.h>

#define CLASS L"LumenGlassClock"
#define TITLE L"澄时 · 液态玻璃时钟"
enum { T_MINUTE=1,T_RELOAD,T_RESIZE,T_TRAY, MSG_TRAY=WM_APP+1, MSG_SHOW };
enum { CMD_DATE=10,CMD_TWELVE,CMD_CLICK,CMD_SHADOW,CMD_CENTER,CMD_HOME,
       CMD_REFRESH,CMD_RESET,CMD_CLOSE,CMD_TOP,CMD_LOCK_DRAG,CMD_STARTUP,CMD_SIZE=100,CMD_HEIGHT=200,
       CMD_BEND=300,CMD_FILL=400,CMD_RIM=420,CMD_OPACITY=440,CMD_FONT=500,CMD_CHOOSE=550,
       CMD_DATE_POS=600,CMD_DATE_FMT=610,CMD_DATE_SIZE=620,CMD_DATE_FONT=650,CMD_CHOOSE_DATE=700 };
static const ClockFont fonts[]={
    {{0},0,0},{L"Segoe UI",700,0},{L"Bahnschrift",700,0},{L"Arial Black",900,0},
    {L"Impact",400,0},{L"Consolas",700,0},{L"Georgia",700,0}
};
static const WCHAR *fontNames[]={L"澄时圆体",L"Segoe UI  ·  粗体",L"Bahnschrift  ·  粗体",
    L"Arial Black",L"Impact（默认）",L"Consolas  ·  粗体",L"Georgia  ·  粗体"};
static const ClockFont dateFonts[]={
    {L"Impact",400,0},{L"Microsoft YaHei UI",600,0},{L"Segoe UI",700,0},{L"Bahnschrift",700,0},
    {L"Arial Black",900,0},{L"Georgia",700,0},{L"SimHei",400,0},{L"KaiTi",400,0}
};
static const WCHAR *dateFontNames[]={L"Impact（默认）",L"微软雅黑  ·  半粗",L"Segoe UI  ·  粗体",
    L"Bahnschrift  ·  粗体",L"Arial Black",L"Georgia  ·  粗体",L"黑体",L"楷体"};
static const int sizes[]={50,65,80,100,120,150,180},heights[]={100,115,130,150,175};
static const int bends[]={0,55,100,145,190},fills[]={14,26,42,58,74};
static const int rims[]={0,25,45,70,100,130},opacities[]={35,50,65,80,90,100};
static const int dateSizes[]={70,85,100,120,145,175};
static HWND clockWindow;
static UINT taskbarCreated;
static NOTIFYICONDATAW tray;
static WCHAR ini[MAX_PATH];
static BOOL dragging,menuOpen;
static POINT anchor;
static Layout current;
static BOOL fontSupported(const ClockFont *font){
    if(!font->face[0]) return TRUE;
    if(font->face[LF_FACESIZE-1] || font->face[0]=='@' || font->weight<0 ||
       font->weight>1000 || (font->italic!=0 && font->italic!=1)) return FALSE;
    HDC dc=CreateCompatibleDC(NULL);
    if(!dc) return FALSE;
    BOOL ok=fontMask(dc,font,(Layout){0},NULL,0,NULL);
    DeleteDC(dc);
    return ok;
}
static int CALLBACK enumFontFound(const LOGFONTW *lf,const TEXTMETRICW *tm,DWORD type,LPARAM lp){
    (void)lf;(void)tm;(void)type;
    *(BOOL*)lp=TRUE;
    return 0;
}
static BOOL dateFontSupported(const ClockFont *font){
    if(!font->face[0]) return TRUE;
    if(font->face[LF_FACESIZE-1] || font->face[0]=='@' || font->weight<0 ||
       font->weight>1000 || (font->italic!=0 && font->italic!=1)) return FALSE;
    HDC dc=CreateCompatibleDC(NULL);
    if(!dc) return FALSE;
    LOGFONTW lf={.lfCharSet=DEFAULT_CHARSET};
    lstrcpynW(lf.lfFaceName,font->face,LF_FACESIZE);
    BOOL ok=FALSE;
    EnumFontFamiliesExW(dc,&lf,enumFontFound,(LPARAM)&ok,0);
    DeleteDC(dc);
    return ok;
}

static int limit(int value,int lo,int hi){
    return value<lo?lo:value>hi?hi:value;
}
static MONITORINFO monitorAt(int x,int y){
    HMONITOR mon=MonitorFromPoint((POINT){x,y},MONITOR_DEFAULTTONEAREST);
    MONITORINFO info={.cbSize=sizeof(info)};
    GetMonitorInfoW(mon,&info);
    return info;
}
static void alignClock(int mode){
    RECT area=monitorAt(opt.cx,opt.cy).rcMonitor;
    opt.cx=(area.left+area.right)/2;
    if(mode==CMD_TOP) opt.cy=area.top;
    if(mode==CMD_HOME) opt.cy=(area.top+area.bottom)/2;
}
static void loadOptions(void){
    opt=defaults;
    alignClock(CMD_TOP);
    if(FAILED(SHGetFolderPathW(NULL,CSIDL_LOCAL_APPDATA|CSIDL_FLAG_CREATE,NULL,0,ini))
        || lstrlenW(ini)>MAX_PATH-30){ini[0]=0;return;}
    lstrcatW(ini,L"\\LumenClock");CreateDirectoryW(ini,NULL);
    lstrcatW(ini,L"\\settings.ini");
    #define READ(key,lo,hi) opt.key=limit((int)GetPrivateProfileIntW(L"Clock",L"" #key,opt.key,ini),lo,hi)
    READ(cx,-100000,100000);READ(cy,-100000,100000);READ(size,40,185);
    READ(stretch,100,175);READ(bend,0,190);READ(fill,10,80);READ(rim,0,150);READ(opacity,20,100);
    READ(date,0,1);READ(twelve,0,1);READ(through,0,1);READ(shadow,0,1);READ(lockDrag,0,1);
    READ(datePos,0,DATE_POS_COUNT-1);READ(dateFormat,0,DATE_FMT_COUNT-1);READ(dateSize,60,200);
    #undef READ
    ClockFont f={0};
    if(GetPrivateProfileStructW(L"Font",L"Digits",&f,sizeof(f),ini) && fontSupported(&f))
        opt.font=f;
    ClockFont df={0};
    if(GetPrivateProfileStructW(L"Font",L"Date",&df,sizeof(df),ini) && df.face[0] && dateFontSupported(&df))
        opt.dateFont=df;
}
static void saveOptions(void){
    if(!*ini) return;
    WCHAR line[64],section[512]={0},*pos=section;
    #define WRITE(key) do{int n=wsprintfW(line,L"" #key L"=%d",opt.key);lstrcpyW(pos,line);pos+=n+1;}while(0)
    WRITE(cx);WRITE(cy);WRITE(size);WRITE(stretch);WRITE(bend);WRITE(fill);WRITE(rim);WRITE(opacity);
    WRITE(date);WRITE(twelve);WRITE(through);WRITE(shadow);WRITE(lockDrag);
    WRITE(datePos);WRITE(dateFormat);WRITE(dateSize);
    #undef WRITE
    WritePrivateProfileSectionW(L"Clock",section,ini);
    WritePrivateProfileStructW(L"Font",L"Digits",&opt.font,sizeof(opt.font),ini);
    WritePrivateProfileStructW(L"Font",L"Date",&opt.dateFont,sizeof(opt.dateFont),ini);
}

// Keep the common dialog and its font enumeration out of the resident process.
static int chooseFontDialog(BOOL forDate){
    HWND owner=FindWindowW(CLASS,NULL);
    if(!owner) return 1;
    HANDLE mutex=CreateMutexW(NULL,FALSE,L"Local\\LumenGlassClock.Picker");
    if(!mutex || GetLastError()==ERROR_ALREADY_EXISTS) return 0;
    loadOptions();
    ClockFont initial=forDate
        ?(opt.dateFont.face[0]?opt.dateFont:(ClockFont){L"Impact",400,0})
        :(opt.font.face[0]?opt.font:fonts[1]);
    LOGFONTW lf={.lfHeight=-32,.lfWeight=initial.weight,.lfItalic=(BYTE)initial.italic,
                 .lfCharSet=DEFAULT_CHARSET};
    lstrcpyW(lf.lfFaceName,initial.face);
    CHOOSEFONTW cf={.lStructSize=sizeof(cf),.hwndOwner=owner,.lpLogFont=&lf,
        .Flags=CF_SCREENFONTS|CF_INITTOLOGFONTSTRUCT|(forDate?0:CF_TTONLY)|CF_NOVERTFONTS|
               CF_NOSIZESEL|CF_FORCEFONTEXIST};
    HMODULE dlg=LoadLibraryExW(L"comdlg32.dll",NULL,LOAD_LIBRARY_SEARCH_SYSTEM32);
    typedef BOOL (WINAPI *ChooseFn)(LPCHOOSEFONTW);
    ChooseFn choose=dlg?(ChooseFn)(void*)GetProcAddress(dlg,"ChooseFontW"):NULL;
    if(!choose) MessageBoxW(NULL,L"无法打开系统字体选择器。",TITLE,MB_ICONERROR);
    while(choose && IsWindow(owner) && choose(&cf)){
        ClockFont selected={.weight=lf.lfWeight,.italic=!!lf.lfItalic};
        lstrcpynW(selected.face,lf.lfFaceName,LF_FACESIZE);
        BOOL ok=selected.face[0] && (forDate?dateFontSupported(&selected):fontSupported(&selected));
        if(ok){
            COPYDATASTRUCT data={forDate?CMD_CHOOSE_DATE:CMD_CHOOSE,sizeof(selected),&selected};
            SendMessageW(owner,WM_COPYDATA,0,(LPARAM)&data);
            break;
        }
        MessageBoxW(NULL,forDate?L"无法加载这款字体，请换一款。":L"这款字体无法显示完整的数字和冒号，请换一款。",TITLE,MB_ICONINFORMATION);
    }
    if(dlg) FreeLibrary(dlg);
    CloseHandle(mutex);
    return 0;
}
static void launchPicker(BOOL forDate){
    WCHAR exe[MAX_PATH],args[64];
    lstrcpyW(args,forDate?L"LumenClock.exe --choose-date-font":L"LumenClock.exe --choose-font");
    STARTUPINFOW si={.cb=sizeof(si)};
    PROCESS_INFORMATION pi={0};
    DWORD n=GetModuleFileNameW(NULL,exe,MAX_PATH);
    if(!n || n>=MAX_PATH || !CreateProcessW(exe,args,NULL,NULL,FALSE,0,NULL,NULL,&si,&pi)){
        MessageBoxW(NULL,L"无法打开系统字体选择器。",TITLE,MB_ICONERROR);
        return;
    }
    CloseHandle(pi.hThread);CloseHandle(pi.hProcess);
}

static void syncStyle(void){
    LONG_PTR s=GetWindowLongPtrW(clockWindow,GWL_EXSTYLE);
    SetWindowLongPtrW(clockWindow,GWL_EXSTYLE,opt.through?s|WS_EX_TRANSPARENT:s&~WS_EX_TRANSPARENT);
}
static void constrain(int width,int height,RECT area){
    opt.cx=limit(opt.cx,area.left+width/2,area.right-(width+1)/2);
    opt.cy=limit(opt.cy,area.top+height/2,area.bottom-(height+1)/2);
}
static BOOL redraw(void){
    SYSTEMTIME t;GetLocalTime(&t);
    SetTimer(clockWindow,T_MINUTE,60000-t.wSecond*1000-t.wMilliseconds+25,NULL);
    if(dragging) return TRUE;
    MONITORINFO m=monitorAt(opt.cx,opt.cy);
    Layout l=layout(m.rcMonitor,t);
    constrain(l.w,l.h,m.rcWork);
    l.x=opt.cx-l.w/2;l.y=opt.cy-l.h/2;
    Surface s=render(l,NULL);
    if(!s.dc) return FALSE;
    POINT dst={l.x,l.y},src={0};
    SIZE size={l.w,l.h};
    BLENDFUNCTION bf={AC_SRC_OVER,0,255,AC_SRC_ALPHA};
    BOOL ok=UpdateLayeredWindow(clockWindow,NULL,&dst,&size,s.dc,&src,0,&bf,ULW_ALPHA);
    releaseSurface(s);
    current=l;
    return ok;
}
static void addTray(void){
    if(Shell_NotifyIconW(NIM_ADD,&tray)||Shell_NotifyIconW(NIM_MODIFY,&tray))
        KillTimer(clockWindow,T_TRAY);
    else SetTimer(clockWindow,T_TRAY,5000,NULL);
}
static void menuItem(HMENU m,UINT cmd,LPCWSTR text,BOOL checked){
    AppendMenuW(m,MF_STRING|(checked?MF_CHECKED:MF_UNCHECKED),cmd,text);
}
static void group(HMENU m,LPCWSTR title,int start,const int *values,int count,int value,const WCHAR **names){
    HMENU sub=CreatePopupMenu();
    WCHAR label[64];
    for(int i=0;i<count;i++){
        wsprintfW(label,L"%d%%",values[i]);
        menuItem(sub,start+i,names?names[i]:label,values[i]==value);
    }
    AppendMenuW(m,MF_POPUP,(UINT_PTR)sub,title);
}
// Query the current user's actual registration every time the menu opens.
static const WCHAR runKey[]=L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
static const WCHAR runName[]=L"LumenClock";
static BOOL startupEnabled(void){
    WCHAR exe[MAX_PATH],value[MAX_PATH+4]={0};
    DWORD n=GetModuleFileNameW(NULL,exe,MAX_PATH),bytes=sizeof(value);
    if(!n || n>=MAX_PATH || RegGetValueW(HKEY_CURRENT_USER,runKey,runName,
        RRF_RT_REG_SZ,NULL,value,&bytes)!=ERROR_SUCCESS) return FALSE;
    int len=lstrlenW(value);
    if(len>=2 && value[0]=='"' && value[len-1]=='"'){
        value[len-1]=0;
        return !lstrcmpiW(value+1,exe);
    }
    return !lstrcmpiW(value,exe);
}
static void toggleStartup(void){
    BOOL enable=!startupEnabled();
    LSTATUS status;
    if(enable){
        WCHAR exe[MAX_PATH],command[MAX_PATH+4];
        DWORD n=GetModuleFileNameW(NULL,exe,MAX_PATH);
        if(!n || n+2>=MAX_PATH){
            MessageBoxW(NULL,L"程序路径过长，请移到较短的路径后再启用开机自启。",TITLE,MB_ICONWARNING);
            return;
        }
        int len=wsprintfW(command,L"\"%s\"",exe);
        status=RegSetKeyValueW(HKEY_CURRENT_USER,runKey,runName,REG_SZ,command,(len+1)*sizeof(WCHAR));
    }else{
        status=RegDeleteKeyValueW(HKEY_CURRENT_USER,runKey,runName);
    }
    if(status!=ERROR_SUCCESS || startupEnabled()!=enable)
        MessageBoxW(NULL,L"无法更新开机自启设置，请检查当前账户的启动项权限。",TITLE,MB_ICONWARNING);
}
static void execute(int cmd){
    switch(cmd){
    case CMD_CHOOSE:launchPicker(FALSE);return;
    case CMD_CHOOSE_DATE:launchPicker(TRUE);return;
    case CMD_DATE:opt.date^=1;break;
    case CMD_TWELVE:opt.twelve^=1;break;
    case CMD_CLICK:opt.through^=1;syncStyle();saveOptions();return;
    case CMD_LOCK_DRAG:opt.lockDrag^=1;saveOptions();return;
    case CMD_STARTUP:toggleStartup();return;
    case CMD_SHADOW:opt.shadow^=1;break;
    case CMD_CENTER:case CMD_HOME:case CMD_TOP:alignClock(cmd);break;
    case CMD_REFRESH: invalidate();break;
    case CMD_RESET:opt=defaults;alignClock(CMD_TOP);syncStyle();invalidate();break;
    case CMD_CLOSE:DestroyWindow(clockWindow);return;
    default:
        if(cmd>=CMD_SIZE && cmd<CMD_SIZE+(int)ARRAYSIZE(sizes)) opt.size=sizes[cmd-CMD_SIZE];
        else if(cmd>=CMD_HEIGHT && cmd<CMD_HEIGHT+(int)ARRAYSIZE(heights)) opt.stretch=heights[cmd-CMD_HEIGHT];
        else if(cmd>=CMD_BEND && cmd<CMD_BEND+(int)ARRAYSIZE(bends)) opt.bend=bends[cmd-CMD_BEND];
        else if(cmd>=CMD_FILL && cmd<CMD_FILL+(int)ARRAYSIZE(fills)) opt.fill=fills[cmd-CMD_FILL];
        else if(cmd>=CMD_RIM && cmd<CMD_RIM+(int)ARRAYSIZE(rims)) opt.rim=rims[cmd-CMD_RIM];
        else if(cmd>=CMD_OPACITY && cmd<CMD_OPACITY+(int)ARRAYSIZE(opacities)) opt.opacity=opacities[cmd-CMD_OPACITY];
        else if(cmd>=CMD_DATE_POS && cmd<CMD_DATE_POS+DATE_POS_COUNT){opt.datePos=cmd-CMD_DATE_POS;opt.date=1;}
        else if(cmd>=CMD_DATE_FMT && cmd<CMD_DATE_FMT+DATE_FMT_COUNT){opt.dateFormat=cmd-CMD_DATE_FMT;opt.date=1;}
        else if(cmd>=CMD_DATE_SIZE && cmd<CMD_DATE_SIZE+(int)ARRAYSIZE(dateSizes)){opt.dateSize=dateSizes[cmd-CMD_DATE_SIZE];opt.date=1;}
        else if(cmd>=CMD_DATE_FONT && cmd<CMD_DATE_FONT+(int)ARRAYSIZE(dateFonts)){
            ClockFont f=dateFonts[cmd-CMD_DATE_FONT];
            if(!dateFontSupported(&f)){
                MessageBoxW(NULL,L"本机找不到这款字体，请选择其他系统字体。",TITLE,MB_ICONINFORMATION);
                return;
            }
            opt.dateFont=f;
            opt.date=1;
        }
        else if(cmd>=CMD_FONT && cmd<CMD_FONT+(int)ARRAYSIZE(fonts)){
            ClockFont f=fonts[cmd-CMD_FONT];
            if(!fontSupported(&f)){
                MessageBoxW(NULL,L"本机找不到这款字体，请选择其他系统字体。",TITLE,MB_ICONINFORMATION);
                return;
            }
            opt.font=f;
        }
        else return;
    }
    redraw();saveOptions();
}
static void showMenu(void){
    if(menuOpen || dragging) return;
    menuOpen=TRUE;
    POINT p;GetCursorPos(&p);
    HMENU menu=CreatePopupMenu(),position=CreatePopupMenu();
    WCHAR label[64];wsprintfW(label,L"澄时   ·   %d%%",opt.size);
    AppendMenuW(menu,MF_DISABLED|MF_GRAYED,0,label);
    AppendMenuW(menu,MF_SEPARATOR,0,NULL);
    const WCHAR *bendText[]={L"关闭折射",L"轻微",L"标准",L"强烈",L"极强"};
    const WCHAR *fillText[]={L"清透",L"轻盈",L"柔光",L"明亮",L"高对比"};
    const WCHAR *rimText[]={L"关闭（无白边）",L"微光  ·  25%",L"轻柔  ·  45%",L"柔和  ·  70%",L"标准  ·  100%",L"明亮  ·  130%"};
    group(menu,L"时钟大小",CMD_SIZE,sizes,ARRAYSIZE(sizes),opt.size,NULL);
    HMENU type=CreatePopupMenu();
    BOOL matched=FALSE;
    for(int i=0;i<(int)ARRAYSIZE(fonts);i++){
        BOOL active=!lstrcmpiW(opt.font.face,fonts[i].face) &&
                    opt.font.weight==fonts[i].weight && opt.font.italic==fonts[i].italic;
        matched|=active;
        menuItem(type,CMD_FONT+i,fontNames[i],active);
    }
    AppendMenuW(type,MF_SEPARATOR,0,NULL);
    if(!matched){
        wsprintfW(label,L"当前字体   %s",opt.font.face);
        menuItem(type,CMD_CHOOSE,label,TRUE);
    }
    menuItem(type,CMD_CHOOSE,L"选择其他系统字体…",FALSE);
    AppendMenuW(menu,MF_POPUP,(UINT_PTR)type,L"数字字体");
    group(menu,L"数字高度",CMD_HEIGHT,heights,ARRAYSIZE(heights),opt.stretch,NULL);
    group(menu,L"棱镜折射",CMD_BEND,bends,ARRAYSIZE(bends),opt.bend,bendText);
    group(menu,L"玻璃亮度",CMD_FILL,fills,ARRAYSIZE(fills),opt.fill,fillText);
    group(menu,L"边框高光",CMD_RIM,rims,ARRAYSIZE(rims),opt.rim,rimText);
    group(menu,L"整体不透明度",CMD_OPACITY,opacities,ARRAYSIZE(opacities),opt.opacity,NULL);
    menuItem(menu,CMD_SHADOW,L"柔和阴影",opt.shadow);
    AppendMenuW(menu,MF_SEPARATOR,0,NULL);
    menuItem(menu,CMD_DATE,L"显示日期",opt.date);
    HMENU dateMenu=CreatePopupMenu(),dateFontMenu=CreatePopupMenu();
    menuItem(dateMenu,CMD_DATE_POS+DATE_POS_TOP,L"显示在数字上方",opt.datePos==DATE_POS_TOP);
    menuItem(dateMenu,CMD_DATE_POS+DATE_POS_BOTTOM,L"显示在数字下方（默认）",opt.datePos==DATE_POS_BOTTOM);
    AppendMenuW(dateMenu,MF_SEPARATOR,0,NULL);
    menuItem(dateMenu,CMD_DATE_FMT+DATE_FMT_EN,L"英文极简（Sun, Dec 13）（默认）",opt.dateFormat==DATE_FMT_EN);
    menuItem(dateMenu,CMD_DATE_FMT+DATE_FMT_CN,L"中文（12月13日 星期日）",opt.dateFormat==DATE_FMT_CN);
    AppendMenuW(dateMenu,MF_SEPARATOR,0,NULL);
    group(dateMenu,L"日期大小",CMD_DATE_SIZE,dateSizes,ARRAYSIZE(dateSizes),opt.dateSize,NULL);
    BOOL dateMatched=FALSE;
    for(int i=0;i<(int)ARRAYSIZE(dateFonts);i++){
        BOOL active=!lstrcmpiW(opt.dateFont.face,dateFonts[i].face) &&
                    opt.dateFont.weight==dateFonts[i].weight && opt.dateFont.italic==dateFonts[i].italic;
        dateMatched|=active;
        menuItem(dateFontMenu,CMD_DATE_FONT+i,dateFontNames[i],active);
    }
    AppendMenuW(dateFontMenu,MF_SEPARATOR,0,NULL);
    if(!dateMatched && opt.dateFont.face[0]){
        wsprintfW(label,L"当前字体   %s",opt.dateFont.face);
        menuItem(dateFontMenu,CMD_CHOOSE_DATE,label,TRUE);
    }
    menuItem(dateFontMenu,CMD_CHOOSE_DATE,L"选择其他系统字体…",FALSE);
    AppendMenuW(dateMenu,MF_POPUP,(UINT_PTR)dateFontMenu,L"日期字体");
    AppendMenuW(menu,MF_POPUP,(UINT_PTR)dateMenu,L"日期设置");
    menuItem(menu,CMD_TWELVE,L"12 小时制",opt.twelve);
    menuItem(position,CMD_TOP,L"顶部居中",FALSE);
    menuItem(position,CMD_CENTER,L"水平居中",FALSE);
    menuItem(position,CMD_HOME,L"屏幕中央",FALSE);
    AppendMenuW(menu,MF_POPUP,(UINT_PTR)position,L"时钟位置");
    menuItem(menu,CMD_LOCK_DRAG,L"禁止拖动",opt.lockDrag);
    menuItem(menu,CMD_CLICK,L"禁止拖动与点击（鼠标穿透）",opt.through);
    AppendMenuW(menu,MF_SEPARATOR,0,NULL);
    menuItem(menu,CMD_STARTUP,L"开机自启",startupEnabled());
    menuItem(menu,CMD_REFRESH,L"刷新壁纸",FALSE);
    menuItem(menu,CMD_RESET,L"恢复默认设置",FALSE);
    menuItem(menu,CMD_CLOSE,L"退出澄时",FALSE);
    SetForegroundWindow(clockWindow);
    int cmd=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_RIGHTBUTTON|TPM_NONOTIFY,p.x,p.y,0,clockWindow,NULL);
    DestroyMenu(menu);
    PostMessageW(clockWindow,WM_NULL,0,0);
    SetWindowPos(clockWindow,HWND_BOTTOM,0,0,0,0,SWP_NOACTIVATE|SWP_NOMOVE|SWP_NOSIZE);
    menuOpen=FALSE;
    if(cmd) execute(cmd);
}
static void finishDrag(void){
    if(!dragging) return;
    dragging=FALSE;
    if(GetCapture()==clockWindow) ReleaseCapture();
    redraw(); saveOptions();
}
static LRESULT CALLBACK clockProc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp){
    if(msg==taskbarCreated && taskbarCreated){
        addTray();
        SetWindowPos(hwnd,HWND_BOTTOM,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);
        SetTimer(hwnd,T_RELOAD,600,NULL);
        return 0;
    }
    switch(msg){
    case WM_COPYDATA:{
        const COPYDATASTRUCT *data=(const COPYDATASTRUCT*)lp;
        if(!data || (data->dwData!=CMD_CHOOSE && data->dwData!=CMD_CHOOSE_DATE) ||
           data->cbData!=sizeof(ClockFont) || !data->lpData)
            return FALSE;
        ClockFont selected;
        CopyMemory(&selected,data->lpData,sizeof(selected));
        if(data->dwData==CMD_CHOOSE_DATE){
            if(!dateFontSupported(&selected)) return FALSE;
            opt.dateFont=selected;
            opt.date=1;
        }else{
            if(!fontSupported(&selected)) return FALSE;
            opt.font=selected;
        }
        redraw();saveOptions();
        SetWindowPos(hwnd,HWND_BOTTOM,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);
        return TRUE;
    }
    case WM_MOUSEACTIVATE:return MA_NOACTIVATE;
    case WM_SYSCOMMAND:if((wp&0xfff0)==SC_MINIMIZE) return 0;break;
    case WM_TIMER:
        if(wp==T_TRAY){addTray();return 0;}
        KillTimer(hwnd,wp);
        if(wp==T_RELOAD) invalidate();
        redraw();
        if(wp==T_RESIZE)saveOptions();
        return 0;
    case WM_TIMECHANGE: redraw();return 0;
    case WM_POWERBROADCAST:
        if(wp==PBT_APMRESUMEAUTOMATIC||wp==PBT_APMRESUMESUSPEND) SetTimer(hwnd,T_RELOAD,300,NULL);
        return TRUE;
    case WM_SETTINGCHANGE:
        if(wp!=SPI_SETDESKWALLPAPER && wp!=SPI_SETWORKAREA && wp!=0) break;
        // fall through
    case WM_DISPLAYCHANGE:case WM_SYSCOLORCHANGE:case WM_THEMECHANGED:case WM_DPICHANGED:
        SetTimer(hwnd,T_RELOAD,400,NULL);return 0;
    case WM_LBUTTONDOWN:
        if(!menuOpen && !opt.through && !opt.lockDrag){
            GetCursorPos(&anchor);anchor.x-=opt.cx;anchor.y-=opt.cy;
            SetCapture(hwnd);dragging=TRUE;
        }return 0;
    case WM_MOUSEMOVE:
        if(dragging){
            POINT p;GetCursorPos(&p);opt.cx=p.x-anchor.x;opt.cy=p.y-anchor.y;
            SetWindowPos(hwnd,NULL,opt.cx-current.w/2,opt.cy-current.h/2,0,0,SWP_NOSIZE|SWP_NOACTIVATE|SWP_NOZORDER);
        }return 0;
    case WM_LBUTTONUP:case WM_CAPTURECHANGED:case WM_CANCELMODE:finishDrag();return 0;
    case WM_MOUSEWHEEL:
        if(!dragging && !opt.through){
            opt.size=limit(opt.size+(GET_WHEEL_DELTA_WPARAM(wp)>0?5:-5),40,185);
            SetTimer(hwnd,T_RESIZE,90,NULL);
        }return 0;
    case WM_RBUTTONUP:if(!opt.through) showMenu();return 0;
    case MSG_SHOW:showMenu();return 0;
    case MSG_TRAY:
        if(lp==WM_RBUTTONUP || lp==WM_LBUTTONUP) showMenu();
        return 0;
    case WM_COMMAND:execute(LOWORD(wp));return 0;
    case WM_DESTROY:
        Shell_NotifyIconW(NIM_DELETE,&tray);
        PostQuitMessage(0);return 0;
    }
    return DefWindowProcW(hwnd,msg,wp,lp);
}
int WINAPI wWinMain(HINSTANCE inst,HINSTANCE prev,LPWSTR args,int show){
    (void)prev;(void)show;
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    if(!lstrcmpW(args,L"--choose-font")) return chooseFontDialog(FALSE);
    if(!lstrcmpW(args,L"--choose-date-font")) return chooseFontDialog(TRUE);
    // The resident clock has no editable text controls.
    ImmDisableIME(0);
    HANDLE single=CreateMutexW(NULL,FALSE,L"Local\\LumenGlassClock.Instance");
    if(single && GetLastError()==ERROR_ALREADY_EXISTS){
        HWND existing=FindWindowW(CLASS,NULL);
        if(existing){DWORD pid;GetWindowThreadProcessId(existing,&pid);AllowSetForegroundWindow(pid);PostMessageW(existing,MSG_SHOW,0,0);}
        CloseHandle(single);return 0;
    }
    CoInitializeEx(NULL,COINIT_APARTMENTTHREADED);
    loadOptions();
    WNDCLASSW wc={.lpfnWndProc=clockProc,.hInstance=inst,.lpszClassName=CLASS,
        .hCursor=LoadCursorW(NULL,IDC_HAND),.hIcon=LoadIconW(inst,MAKEINTRESOURCEW(1))};
    if(!wc.hIcon) wc.hIcon=LoadIconW(NULL,IDI_APPLICATION);
    if(!RegisterClassW(&wc)) return 1;
    taskbarCreated=RegisterWindowMessageW(L"TaskbarCreated");
    clockWindow=CreateWindowExW(WS_EX_LAYERED|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,
        CLASS,TITLE,WS_POPUP,0,0,0,0,NULL,NULL,inst,NULL);
    if(!clockWindow||!redraw()){
        MessageBoxW(NULL,L"无法创建时钟窗口。请检查桌面显示设置。",TITLE,MB_ICONERROR);return 2;
    }
    syncStyle();
    SetWindowPos(clockWindow,HWND_BOTTOM,0,0,0,0,SWP_NOACTIVATE|SWP_NOMOVE|SWP_NOSIZE|SWP_SHOWWINDOW);
    tray=(NOTIFYICONDATAW){.cbSize=sizeof(tray),.hWnd=clockWindow,.uID=1,
        .uFlags=NIF_MESSAGE|NIF_ICON|NIF_TIP,.uCallbackMessage=MSG_TRAY,.hIcon=wc.hIcon};
    lstrcpyW(tray.szTip,TITLE L"  ·  点击设置");
    addTray();
    MSG msg;
    while(GetMessageW(&msg,NULL,0,0)>0){TranslateMessage(&msg);DispatchMessageW(&msg);}
    invalidate();
    CoUninitialize();
    if(single) CloseHandle(single);
    return 0;
}
