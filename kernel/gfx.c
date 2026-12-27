// Software drawing with clipping, alpha and anti-aliased text.
#include "kernel.h"
#include "font.h"
void g_init(Surf*s,u32*px,int w,int h){*s=(Surf){px,w,h,0,0,0,0,w,h};}
Surf g_sub(Surf*s,int x,int y,int w,int h){Surf r=*s;r.ox+=x;r.oy+=y;r.cx0=MAX(s->cx0,r.ox);r.cy0=MAX(s->cy0,r.oy);r.cx1=MIN(s->cx1,r.ox+MAX(w,0));r.cy1=MIN(s->cy1,r.oy+MAX(h,0));return r;}
static inline u32 mix(u32 d,u32 c,int a){u32 rb=((c&0xFF00FF)*a+(d&0xFF00FF)*(255-a)+0x800080)>>8&0xFF00FF,g=((c&0xFF00)*a+(d&0xFF00)*(255-a)+0x8000)>>8&0xFF00;return rb|g;}
static inline void raw(Surf*s,int x,int y,u32 c,int a){if(x<s->cx0||y<s->cy0||x>=s->cx1||y>=s->cy1)return;u32*p=&s->px[y*s->w+x];*p=a>=255?c&0xFFFFFF:a>0?mix(*p,c,a):*p;}
void g_px(Surf*s,int x,int y,u32 c,int a){raw(s,x+s->ox,y+s->oy,c,a);}
void g_fill(Surf*s,int x,int y,int w,int h,u32 c){x+=s->ox;y+=s->oy;int x1=MIN(x+w,s->cx1),y1=MIN(y+h,s->cy1);x=MAX(x,s->cx0);y=MAX(y,s->cy0);c&=0xFFFFFF;for(;y<y1;y++){u32*p=s->px+y*s->w;for(int i=x;i<x1;i++)p[i]=c;}}
void g_frame(Surf*s,int x,int y,int w,int h,u32 c){g_fill(s,x,y,w,1,c);g_fill(s,x,y+h-1,w,1,c);g_fill(s,x,y,1,h,c);g_fill(s,x+w-1,y,1,h,c);}
static int cov(double d){return d<=-0.5?255:d>=0.5?0:(int)((0.5-d)*255);}
void g_round(Surf*s,int x,int y,int w,int h,int r,u32 c){r=MIN(r,MIN(w,h)/2);g_fill(s,x+r,y,w-2*r,h,c);g_fill(s,x,y+r,r,h-2*r,c);g_fill(s,x+w-r,y+r,r,h-2*r,c);
    for(int j=0;j<r;j++)for(int i=0;i<r;i++){double dx=r-i-0.5,dy=r-j-0.5;int a=cov(ksqrt(dx*dx+dy*dy)-r);if(!a)continue;g_px(s,x+i,y+j,c,a);g_px(s,x+w-1-i,y+j,c,a);g_px(s,x+i,y+h-1-j,c,a);g_px(s,x+w-1-i,y+h-1-j,c,a);}}
void g_ellipse(Surf*s,double cx,double cy,double rx,double ry,u32 c){if(rx<=0||ry<=0)return;double m=MIN(rx,ry);
    int y0=MAX(kfloor(cy-ry-1),s->cy0-s->oy),y1=MIN(kceil(cy+ry+1),s->cy1-s->oy),x0=MAX(kfloor(cx-rx-1),s->cx0-s->ox),x1=MIN(kceil(cx+rx+1),s->cx1-s->ox);
    for(int y=y0;y<y1;y++)for(int x=x0;x<x1;x++){double dx=(x+0.5-cx)/rx,dy=(y+0.5-cy)/ry;int a=cov((ksqrt(dx*dx+dy*dy)-1)*m);if(a)g_px(s,x,y,c,a);}}
void g_ring(Surf*s,double cx,double cy,double rx,double ry,double th,u32 c){if(rx<=0||ry<=0)return;double m=MIN(rx,ry);
    int y0=MAX(kfloor(cy-ry-th-1),s->cy0-s->oy),y1=MIN(kceil(cy+ry+th+1),s->cy1-s->oy),x0=MAX(kfloor(cx-rx-th-1),s->cx0-s->ox),x1=MIN(kceil(cx+rx+th+1),s->cx1-s->ox);
    for(int y=y0;y<y1;y++)for(int x=x0;x<x1;x++){double dx=(x+0.5-cx)/rx,dy=(y+0.5-cy)/ry,d=(ksqrt(dx*dx+dy*dy)-1)*m;if(d<0)d=-d;int a=cov(d-th/2);if(a)g_px(s,x,y,c,a);}}
void g_line(Surf*s,int x0,int y0,int x1,int y1,int th,u32 c){
    if(th<=1&&(x0==x1||y0==y1)){g_fill(s,MIN(x0,x1),MIN(y0,y1),x0==x1?1:(x1>x0?x1-x0:x0-x1),y0==y1?1:(y1>y0?y1-y0:y0-y1),c);return;}
    double dx=x1-x0,dy=y1-y0,l2=dx*dx+dy*dy,h=th/2.0;int p=th/2+2;
    int ya=MAX(MIN(y0,y1)-p,s->cy0-s->oy),yb=MIN(MAX(y0,y1)+p,s->cy1-s->oy),xa=MAX(MIN(x0,x1)-p,s->cx0-s->ox),xb=MIN(MAX(x0,x1)+p,s->cx1-s->ox);
    for(int y=ya;y<=yb;y++)for(int x=xa;x<=xb;x++){double t=l2?((x-x0)*dx+(y-y0)*dy)/l2:0;t=t<0?0:t>1?1:t;double ex=x-x0-t*dx,ey=y-y0-t*dy;int a=cov(ksqrt(ex*ex+ey*ey)-h);if(a)g_px(s,x,y,c,a);}}
void g_blit(Surf*s,int x,int y,const u32*src,int w,int h,int st){x+=s->ox;y+=s->oy;for(int j=MAX(0,s->cy0-y);j<h&&y+j<s->cy1;j++){int a=MAX(0,s->cx0-x),b=MIN(w,s->cx1-x);if(b>a)memcpy(s->px+(y+j)*s->w+x+a,src+j*st+a,(b-a)*4);}}
static const Glyph*glyph(int c,int f){const Font*F=&fonts[f];int lo=0,hi=F->n-1;while(lo<=hi){int m=(lo+hi)/2;if(F->g[m].cp==c)return &F->g[m];if(F->g[m].cp<c)lo=m+1;else hi=m-1;}return c=='?'?&F->g[0]:glyph('?',f);}
int g_fonth(int f){return fonts[f].h;}
int g_char(Surf*s,int x,int y,int ch,u32 c,int f){const Glyph*g=glyph(ch==0xA0?' ':ch,f);if(s){const u8*p=fonts[f].px+g->off;for(int j=0;j<g->h;j++)for(int i=0;i<g->w;i++,p++)if(*p)g_px(s,x+g->x+i,y+g->y+j,c,*p);}return g->adv;}
int g_text(Surf*s,int x,int y,const char*t,u32 c,int f){int x0=x;while(*t){int ch=utf8_dec(&t);if(ch=='\t'){x+=g_fonth(f)*2;continue;}if(ch>=32)x+=g_char(s,x,y,ch,c,f);}return x-x0;}
int g_textw(const char*t,int f,int n){int w=0;const char*e=n<0?(char*)-1:t+n;while(t<e&&*t){int ch=utf8_dec(&t);if(ch=='\t')w+=g_fonth(f)*2;else if(ch>=32)w+=glyph(ch==0xA0?' ':ch,f)->adv;}return w;}
int g_wrap(Surf*s,int x,int y,int w,const char*t,u32 c,int f,int al){int y0=y;
    while(1){const char*e=t,*sp=0;while(*e&&*e!='\n'){if(*e==' ')sp=e;const char*n=e;utf8_dec(&n);if(w>0&&g_textw(t,f,n-t)>w&&e>t){if(sp)e=sp;break;}e=n;}
        if(s){char b[512];strlcpy(b,t,MIN((size_t)(e-t)+1,sizeof b));int tw=g_textw(b,f,-1);g_text(s,al==1?x+(w-tw)/2:al==2?x+w-tw:x,y,b,c,f);}
        y+=g_fonth(f);if(!*e)break;t=e+(*e=='\n'||*e==' ');}
    return y-y0;}
int font_for(int px){return px>=34?F_HUGE:px>=23?F_BIG:px>=17?F_MED:F_UI;}
