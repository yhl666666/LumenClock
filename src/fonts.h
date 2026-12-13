// Use GDI glyph coverage as input to the same glass shader as the built-in digits.
static FIXED fixedScale(float v){
    DWORD bits=(DWORD)(v*65536.f+.5f);
    return (FIXED){(WORD)bits,(SHORT)(bits>>16)};
}

static const WCHAR symbols[]=L"0123456789:";
static BOOL fontMask(HDC dc,const ClockFont *font,Layout l,const int *digits,int first,float *field){
    HFONT h=CreateFontW(-256,0,0,0,font->weight,font->italic,0,0,DEFAULT_CHARSET,
        OUT_TT_ONLY_PRECIS,CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,DEFAULT_PITCH,font->face);
    if(!h) return FALSE;
    HGDIOBJ old=SelectObject(dc,h);
    BYTE *pixels=NULL;
    BOOL success=FALSE;
    WCHAR name[LF_FACESIZE]={0};
    WORD idx[11];
    GLYPHMETRICS gm[11];
    MAT2 mat={.eM11={0,1},.eM22={0,1}};
    if(!GetTextFaceW(dc,LF_FACESIZE,name)||lstrcmpiW(name,font->face)) goto done;
    if(GetGlyphIndicesW(dc,symbols,11,idx,GGI_MARK_NONEXISTING_GLYPHS)!=11) goto done;
    int high=0,low=0,wide=0;
    for(int j=0;j<11;j++){
        if(idx[j]==0xffff || !idx[j] ||
           GetGlyphOutlineW(dc,symbols[j],GGO_METRICS,&gm[j],0,NULL,&mat)==GDI_ERROR ||
           !gm[j].gmBlackBoxX || !gm[j].gmBlackBoxY) goto done;
        high=max(high,gm[j].gmptGlyphOrigin.y);
        low=min(low,gm[j].gmptGlyphOrigin.y-(int)gm[j].gmBlackBoxY);
        if(j!=10) wide=max(wide,(int)gm[j].gmBlackBoxX);
    }
    // Measure all digits so the scale and baseline stay fixed across minute changes.
    if(high<=low || !wide) goto done;
    float natural=150.f/(high-low);
    float fit=425.f/(4*wide+gm[10].gmBlackBoxX);
    if(natural>16 || fit>16) goto done;
    if(!field){success=TRUE;goto done;}
    mat.eM11=fixedScale(min(natural,fit)*l.sx);
    mat.eM22=fixedScale(natural*l.sy);
    DWORD capacity=0;
    int width=0,space=max(2,(int)(9*l.sx+.5f));
    for(int i=first;i<5;i++){
        int d=digits[i];
        DWORD bytes=GetGlyphOutlineW(dc,symbols[d],GGO_GRAY8_BITMAP,&gm[d],0,NULL,&mat);
        if(bytes==GDI_ERROR || !bytes || bytes>4*1024*1024) goto done;
        capacity=max(capacity,bytes);
        width+=gm[d].gmBlackBoxX+(i==first?0:space);
    }
    if(width>l.w) goto done;
    pixels=reserve(capacity);
    if(!pixels) goto done;
    int x=(l.w-width)/2;
    int baseline=(int)(l.top+high*natural*l.sy+.5f);
    for(int i=first;i<5;i++){
        int d=digits[i];
        GLYPHMETRICS g;
        DWORD bytes=GetGlyphOutlineW(dc,symbols[d],GGO_GRAY8_BITMAP,&g,capacity,pixels,&mat);
        if(bytes==GDI_ERROR || bytes>capacity) goto done;
        int y=baseline-g.gmptGlyphOrigin.y;
        int w=g.gmBlackBoxX,hgt=g.gmBlackBoxY,stride=(w+3)&~3;
        if(w<=0 || hgt<=0 || x+w>l.w || y<0 || y+hgt>l.h ||
           (size_t)stride*hgt>bytes) goto done;
        for(int row=0;row<hgt;row++)
            for(int col=0;col<w;col++)
                field[(y+row)*l.w+x+col]=pixels[row*stride+col]/64.f;
        x+=w+space;
    }
    success=TRUE;
done:
    if(!success && field) ZeroMemory(field,(size_t)l.w*l.h*sizeof(*field));
    discard(pixels);
    SelectObject(dc,old);
    DeleteObject(h);
    return success;
}
