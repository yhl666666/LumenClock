// Original rounded numerals. Coordinates use a 150-unit cap height.
// M x y, L x y, C x1 y1 x2 y2 x y, terminated by zero. Even-odd holes.
static const short zero[] = {
 'M',50,0, 'C',82,0,100,21,100,55,'L',100,95,'C',100,129,82,150,50,150,
 'C',18,150,0,129,0,95,'L',0,55,'C',0,21,18,0,50,0,
 'M',50,26,'C',35,26,29,37,29,56,'L',29,94,'C',29,113,35,124,50,124,
 'C',65,124,71,113,71,94,'L',71,56,'C',71,37,65,26,50,26,0
};
static const short one[] = {
 'M',49,2,'C',58,2,64,8,64,18,'L',64,134,'C',64,143,58,149,49,149,
 'C',40,149,34,143,34,134,'L',34,40,'L',21,50,'C',9,59,-7,42,4,30,
 'L',35,7,'C',39,4,43,2,49,2,0
};
static const short two[] = {
 'M',2,42,'C',2,23,19,0,51,0,'C',82,0,99,18,99,43,
 'C',99,64,88,76,70,93,'L',39,122,'L',88,122,'C',105,122,105,148,88,148,
 'L',16,148,'C',0,148,-5,130,6,119,'L',51,75,
 'C',64,62,70,56,70,44,'C',70,33,63,26,50,26,'C',38,26,33,33,29,45,
 'C',24,61,2,58,2,42,0
};
static const short three[] = {
 'M',3,38,'C',3,22,20,0,51,0,'C',82,0,99,16,99,40,
 'C',99,57,88,68,77,72,'C',94,76,103,89,103,106,
 'C',103,133,82,150,51,150,'C',19,150,0,131,0,112,
 'C',0,97,21,93,27,108,'C',31,119,38,124,51,124,
 'C',65,124,73,117,73,105,'C',73,92,63,86,48,86,'L',44,86,
 'C',27,86,27,62,44,62,'L',48,62,'C',62,62,70,55,70,43,
 'C',70,32,62,25,50,25,'C',39,25,32,31,29,41,'C',24,56,3,53,3,38,0
};
static const short four[] = {
 'M',70,1,'C',83,1,91,9,91,23,'L',91,92,'L',96,92,
 'C',113,92,113,117,96,117,'L',91,117,'L',91,135,
 'C',91,154,63,154,63,135,'L',63,117,'L',18,117,
 'C',1,117,-4,102,4,88,'L',48,15,'C',54,5,60,1,70,1,
 'M',63,37,'L',31,92,'L',63,92,'L',63,37,0
};
static const short five[] = {
 'M',25,2,'L',84,2,'C',101,2,101,28,84,28,'L',35,28,'L',33,58,
 'C',39,53,47,50,58,50,'C',84,50,102,70,102,98,'C',102,130,81,150,50,150,
 'C',19,150,0,130,0,114,'C',0,98,21,95,27,109,'C',32,119,39,124,50,124,
 'C',64,124,73,114,73,99,'C',73,84,64,74,50,74,'C',42,74,36,78,30,83,
 'C',20,92,3,87,4,72,'L',8,19,'C',9,8,14,2,25,2,0
};
static const short six[] = {
 'M',29,67,'C',36,59,47,54,59,54,'C',84,54,103,73,103,100,
 'C',103,129,82,150,52,150,'C',18,150,0,127,0,83,'L',0,72,
 'C',0,25,20,0,54,0,'C',81,0,100,17,100,33,
 'C',100,47,81,51,74,39,'C',69,30,63,25,53,25,
 'C',37,25,29,39,29,67,
 'M',52,78,'C',39,78,30,88,30,101,'C',30,115,39,125,52,125,
 'C',65,125,74,115,74,101,'C',74,87,65,78,52,78,0
};
static const short seven[] = {
 'M',14,2,'L',83,2,'C',98,2,104,15,97,30,'L',47,140,
 'C',39,158,11,149,20,128,'L',67,29,'L',14,29,'C',-4,29,-4,2,14,2,0
};
static const short eight[] = {
 'M',52,0,'C',81,0,99,16,99,40,'C',99,55,91,66,79,72,
 'C',94,78,104,90,104,107,'C',104,133,83,150,52,150,'C',21,150,0,133,0,107,
 'C',0,90,10,78,25,72,'C',13,66,5,55,5,40,'C',5,16,23,0,52,0,
 'M',52,24,'C',40,24,33,32,33,43,'C',33,54,40,62,52,62,
 'C',64,62,71,54,71,43,'C',71,32,64,24,52,24,
 'M',52,85,'C',38,85,29,93,29,106,'C',29,118,38,126,52,126,
 'C',66,126,75,118,75,106,'C',75,93,66,85,52,85,0
};
static const short dots[] = {
 'M',16,30,'C',37,30,37,62,16,62,'C',-5,62,-5,30,16,30,
 'M',16,88,'C',37,88,37,120,16,120,'C',-5,120,-5,88,16,88,0
};
static const short *const glyphs[]={zero,one,two,three,four,five,six,seven,eight,six,dots};
static const int widths[]={100,64,101,103,109,102,103,100,104,103,32};

typedef struct { float x,y; } Vec;
typedef struct { Vec a,b; } Line;
static int flatten(int digit, Line *lines) {
    const short *p=glyphs[digit];
    Vec a={0},last={0};
    int n=0;
    while (*p) {
        int op=*p++;
        Vec b={p[0],p[1]}; p+=2;
        if (op=='C') {
            Vec c={p[0],p[1]}, d={p[2],p[3]}; p+=4;
            for(int i=1;i<=20;i++){
                float t=i*.05f, s=1-t;
                Vec next={s*s*s*a.x+3*s*s*t*b.x+3*s*t*t*c.x+t*t*t*d.x,
                          s*s*s*a.y+3*s*s*t*b.y+3*s*t*t*c.y+t*t*t*d.y};
                lines[n++]=(Line){last,next};
                last=next;
            }
            a=last=d;
        } else {
            if(op=='L') lines[n++]=(Line){a,b};
            a=last=b;
        }
    }
    return n;
}

// Integrate spans horizontally, supersample vertically. No font dependency.
static void raster(float *field,int w,int h,int digit,float left,float top,float sx,float sy){
    Line lines[512];
    int n=flatten(digit,lines);
    for(int y=(int)top;y<top+150*sy && y<h;y++){
        for(int sub=0;sub<4;sub++){
            float row=(y+.125f+sub*.25f-top)/sy;
            if(digit==10){
                float center=row<75?46:104;
                row=center+(row-center)*sy/sx;
                if(row<center-16||row>center+16) continue;
            }
            if(digit==9) row=150-row;
            float cut[32]; int count=0;
            for(int k=0;k<n;k++){
                Vec a=lines[k].a,b=lines[k].b;
                if((a.y>row)==(b.y>row)) continue;
                float x=a.x+(b.x-a.x)*(row-a.y)/(b.y-a.y);
                if(digit==9) x=103-x;
                x=x*sx+left;
                int j=count++;
                while(j && cut[j-1]>x){cut[j]=cut[j-1];--j;}
                cut[j]=x;
            }
            for(int i=0;i+1<count;i+=2)
                for(int x=(int)cut[i];x<cut[i+1] && x<w;x++)
                    field[y*w+x]+=.25f*(min(x+1.f,cut[i+1])-max((float)x,cut[i]));
        }
    }
}
