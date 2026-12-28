// TriOS's own software OpenGL ES 2.0: objects and state, vertex shading, clipping, triangle/line/point drawing,
// fragment shading, depth/stencil tests and blending. Images are stored bottom row first, as OpenGL addresses them.
#include "glsl.h"
#include "gl.h"
#define MAXV 16
typedef struct{int id,used;int cube;int w[6],h[6];u32*px[6];int minf,magf,ws,wt,mips;}Tex;   // texels are R,G,B,A bytes
typedef struct{int id,used;u8*d;u32 n;}Buf;
typedef struct{int id,used;int w,h,fmt;u32*px;float*dep;u8*st;}Rb;
typedef struct{int id,used;int ctex,crb,drb,srb,cface;}Fbo;
typedef struct{int id,used,type,compiled;char*src;Shader sh;}Sobj;
typedef struct{char name[64];Ty ty;int vreg,freg;int sampler;}Uni;
typedef struct{int id,used,linked,vs,fs;Shader v,f;int vlink[32];int aloc[32];Uni uni[96];int nuni;float(*vr)[4],(*fr)[4];char log[512];int bind_n;char bind[16][64];int bind_l[16];int nvary;}Prog;
typedef struct{int on,size,type,norm,stride,buf;const u8*ptr;u32 div;}Attr;
typedef struct{Attr at[16];int ebuf,used;}Vao;  // a vertex array object (OpenGL ES 3)
struct GlCtx{int w,h;u32*color;float*depth;u8*stencil;u32 err;
    Tex*tex;int ntex;Buf*buf;int nbuf;Rb*rb;int nrb;Fbo*fbo;int nfbo;Sobj*sh;int nsh;Prog*prog;int nprog;
    int unit,bound2d[32],boundcube[32],abuf,ebuf,rbuf,fbuf,cur;Attr at[MAXV];float gen[MAXV][4];Vao*vao[256];u32 curvao;
    int vx,vy,vw,vh,sx,sy,sw,sh_,scissor,blend,depthtest,cull,stenciltest,dither,polyoff,sampcov;float cc[4],cd,dn,df,bc[4],lw,pof,pou;int cs,bsrc,bdst,bsrca,bdsta,beq,beqa,dfunc,dmask,cmask,cullface,front;
    int sfunc,sref,smask,swmask,sfail,szfail,szpass,unpack,pack;
    // the current draw target
    u32*tcol;float*tdep;u8*tst;int tw,th;};
static GlCtx*C;
GlCtx*gl_new(int w,int h){GlCtx*c=kzalloc(sizeof(GlCtx));c->lw=1;c->dn=0;c->df=1;c->cd=1;c->bsrc=c->bsrca=1;c->bdst=c->bdsta=0;c->beq=c->beqa=0x8006;c->dfunc=0x201;c->dmask=1;c->cmask=15;c->cullface=0x405;c->front=0x901;c->sfunc=0x207;c->smask=c->swmask=0xFFFFFFFF;c->sfail=c->szfail=c->szpass=0x1E00;c->unpack=c->pack=4;c->unit=0;
    for(int i=0;i<MAXV;i++){c->gen[i][3]=1;}gl_resize(c,w,h);c->vw=w;c->vh=h;c->sw=w;c->sh_=h;return c;}
void gl_resize(GlCtx*c,int w,int h){if(w<1)w=1;if(h<1)h=1;if(c->color&&c->w==w&&c->h==h)return;kfree(c->color);kfree(c->depth);kfree(c->stencil);c->w=w;c->h=h;c->color=kzalloc((size_t)w*h*4);c->depth=kmalloc((size_t)w*h*4);for(int i=0;i<w*h;i++)c->depth[i]=1;c->stencil=kzalloc((size_t)w*h);}
void gl_current(GlCtx*c){C=c;}GlCtx*gl_get_current(void){return C;}
u32*gl_pixels(GlCtx*c,int*w,int*h){*w=c->w;*h=c->h;return c->color;}
void gl_free(GlCtx*c){if(C==c)C=0;for(int i=0;i<256;i++)kfree(c->vao[i]);kfree(c->color);kfree(c->depth);kfree(c->stencil);kfree(c);}
static void seterr(u32 e){if(C&&!C->err)C->err=e;}
// ---- object tables: names are indexes
#define TABLE(T,arr,n) static T*get_##arr(int id,int make){if(id<=0)return 0;if(id>=C->n){if(!make)return 0;int nn=id*2+16;T*a=kzalloc(nn*sizeof(T));if(C->arr)memcpy(a,C->arr,C->n*sizeof(T));kfree(C->arr);C->arr=a;C->n=nn;}T*o=&C->arr[id];if(!o->used){if(!make)return 0;memset(o,0,sizeof*o);o->used=1;o->id=id;}return o;} \
 static int new_##arr(void){for(int i=1;;i++){if(i>=C->n||!C->arr[i].used){get_##arr(i,1);return i;}}}
TABLE(Tex,tex,ntex)TABLE(Buf,buf,nbuf)TABLE(Rb,rb,nrb)TABLE(Fbo,fbo,nfbo)TABLE(Sobj,sh,nsh)TABLE(Prog,prog,nprog)
void glGenTextures(int n,u32*o){for(int i=0;i<n;i++){o[i]=new_tex();Tex*t=get_tex(o[i],0);t->minf=0x2702;t->magf=0x2601;t->ws=t->wt=0x2901;}}
void glGenBuffers(int n,u32*o){for(int i=0;i<n;i++)o[i]=new_buf();}void glGenRenderbuffers(int n,u32*o){for(int i=0;i<n;i++)o[i]=new_rb();}void glGenFramebuffers(int n,u32*o){for(int i=0;i<n;i++)o[i]=new_fbo();}
void glDeleteTextures(int n,const u32*o){for(int i=0;i<n;i++){Tex*t=get_tex(o[i],0);if(!t)continue;for(int f=0;f<6;f++)kfree(t->px[f]);t->used=0;for(int u=0;u<32;u++){if(C->bound2d[u]==(int)o[i])C->bound2d[u]=0;if(C->boundcube[u]==(int)o[i])C->boundcube[u]=0;}}}
void glDeleteBuffers(int n,const u32*o){for(int i=0;i<n;i++){Buf*b=get_buf(o[i],0);if(!b)continue;kfree(b->d);b->used=0;if(C->abuf==(int)o[i])C->abuf=0;if(C->ebuf==(int)o[i])C->ebuf=0;}}
void glDeleteRenderbuffers(int n,const u32*o){for(int i=0;i<n;i++){Rb*r=get_rb(o[i],0);if(!r)continue;kfree(r->px);kfree(r->dep);kfree(r->st);r->used=0;}}
void glDeleteFramebuffers(int n,const u32*o){for(int i=0;i<n;i++){Fbo*f=get_fbo(o[i],0);if(!f)continue;f->used=0;if(C->fbuf==(int)o[i])C->fbuf=0;}}
int glIsTexture(u32 i){return get_tex(i,0)!=0;}int glIsBuffer(u32 i){return get_buf(i,0)!=0;}int glIsRenderbuffer(u32 i){return get_rb(i,0)!=0;}int glIsFramebuffer(u32 i){return get_fbo(i,0)!=0;}int glIsShader(u32 i){return get_sh(i,0)!=0;}int glIsProgram(u32 i){return get_prog(i,0)!=0;}
// ---- simple state
void glClearColor(float r,float g,float b,float a){C->cc[0]=r;C->cc[1]=g;C->cc[2]=b;C->cc[3]=a;}void glClearDepthf(float d){C->cd=d;}void glClearStencil(int s){C->cs=s;}
void glViewport(int x,int y,int w,int h){C->vx=x;C->vy=y;C->vw=w;C->vh=h;}void glScissor(int x,int y,int w,int h){C->sx=x;C->sy=y;C->sw=w;C->sh_=h;}
void glDepthRangef(float n,float f){C->dn=n;C->df=f;}void glLineWidth(float w){C->lw=w;}void glPolygonOffset(float f,float u){C->pof=f;C->pou=u;}
void glBlendFunc(u32 s,u32 d){C->bsrc=C->bsrca=s;C->bdst=C->bdsta=d;}void glBlendFuncSeparate(u32 s,u32 d,u32 sa,u32 da){C->bsrc=s;C->bdst=d;C->bsrca=sa;C->bdsta=da;}
void glBlendEquation(u32 e){C->beq=C->beqa=e;}void glBlendEquationSeparate(u32 e,u32 ea){C->beq=e;C->beqa=ea;}void glBlendColor(float r,float g,float b,float a){C->bc[0]=r;C->bc[1]=g;C->bc[2]=b;C->bc[3]=a;}
void glDepthFunc(u32 f){C->dfunc=f;}void glDepthMask(int m){C->dmask=m;}void glColorMask(int r,int g,int b,int a){C->cmask=(r?1:0)|(g?2:0)|(b?4:0)|(a?8:0);}void glCullFace(u32 m){C->cullface=m;}void glFrontFace(u32 m){C->front=m;}
void glStencilFunc(u32 f,int r,u32 m){C->sfunc=f;C->sref=r;C->smask=m;}void glStencilFuncSeparate(u32 face,u32 f,int r,u32 m){(void)face;glStencilFunc(f,r,m);}void glStencilMask(u32 m){C->swmask=m;}void glStencilMaskSeparate(u32 f,u32 m){(void)f;C->swmask=m;}
void glStencilOp(u32 a,u32 b,u32 c){C->sfail=a;C->szfail=b;C->szpass=c;}void glStencilOpSeparate(u32 f,u32 a,u32 b,u32 c){(void)f;glStencilOp(a,b,c);}
static int*cap(u32 c){switch(c){case 0xBE2:return &C->blend;case 0xB71:return &C->depthtest;case 0xB44:return &C->cull;case 0xC11:return &C->scissor;case 0xB90:return &C->stenciltest;case 0xBD0:return &C->dither;case 0x8037:return &C->polyoff;case 0x809E:case 0x80A0:return &C->sampcov;}return 0;}
void glEnable(u32 c){int*p=cap(c);if(p)*p=1;}void glDisable(u32 c){int*p=cap(c);if(p)*p=0;}int glIsEnabled(u32 c){int*p=cap(c);return p?*p:0;}
void glHint(u32 a,u32 b){(void)a;(void)b;}void glFinish(void){}void glFlush(void){}void glPixelStorei(u32 p,int v){if(p==0xCF5)C->unpack=v;else if(p==0xD05)C->pack=v;}void glSampleCoverage(float v,int i){(void)v;(void)i;}
u32 glGetError(void){u32 e=C?C->err:0;if(C)C->err=0;return e;}
void glActiveTexture(u32 t){C->unit=(t-0x84C0)&31;}
// ---- draw target
static void target(void){C->tcol=C->color;C->tdep=C->depth;C->tst=C->stencil;C->tw=C->w;C->th=C->h;if(!C->fbuf)return;Fbo*f=get_fbo(C->fbuf,0);if(!f)return;
    if(f->ctex){Tex*t=get_tex(f->ctex,0);if(t&&t->px[f->cface]){C->tcol=t->px[f->cface];C->tw=t->w[f->cface];C->th=t->h[f->cface];}}else if(f->crb){Rb*r=get_rb(f->crb,0);if(r&&r->px){C->tcol=r->px;C->tw=r->w;C->th=r->h;}}else C->tcol=0;
    C->tdep=0;C->tst=0;if(f->drb){Rb*r=get_rb(f->drb,0);if(r&&r->dep&&r->w==C->tw&&r->h==C->th)C->tdep=r->dep;if(r&&r->st&&r->w==C->tw)C->tst=r->st;}if(f->srb){Rb*r=get_rb(f->srb,0);if(r&&r->st&&r->w==C->tw&&r->h==C->th)C->tst=r->st;}}
void glBindFramebuffer(u32 t,u32 f){(void)t;if(f)get_fbo(f,1);C->fbuf=f;}void glBindRenderbuffer(u32 t,u32 r){(void)t;if(r)get_rb(r,1);C->rbuf=r;}
void glRenderbufferStorage(u32 t,u32 fmt,int w,int h){(void)t;Rb*r=get_rb(C->rbuf,0);if(!r){seterr(0x502);return;}kfree(r->px);kfree(r->dep);kfree(r->st);r->px=0;r->dep=0;r->st=0;r->w=w;r->h=h;r->fmt=fmt;
    if(fmt==0x81A5||fmt==0x81A6||fmt==0x88F0||fmt==0x8CAC){r->dep=kmalloc((size_t)w*h*4+4);for(int i=0;i<w*h;i++)r->dep[i]=1;if(fmt==0x88F0)r->st=kzalloc((size_t)w*h+1);}else if(fmt==0x8D48)r->st=kzalloc((size_t)w*h+1);else r->px=kzalloc((size_t)w*h*4+4);}
void glFramebufferTexture2D(u32 t,u32 att,u32 tt,u32 tex,int lvl){(void)t;(void)lvl;Fbo*f=get_fbo(C->fbuf,0);if(!f){seterr(0x502);return;}if(att==0x8CE0){f->ctex=tex;f->crb=0;f->cface=tt>=0x8515&&tt<=0x851A?tt-0x8515:0;}}
void glFramebufferRenderbuffer(u32 t,u32 att,u32 rt,u32 r){(void)t;(void)rt;Fbo*f=get_fbo(C->fbuf,0);if(!f){seterr(0x502);return;}if(att==0x8CE0){f->crb=r;f->ctex=0;}else if(att==0x8D00)f->drb=r;else if(att==0x8D20)f->srb=r;else if(att==0x821A){f->drb=r;f->srb=r;}}
u32 glCheckFramebufferStatus(u32 t){(void)t;if(!C->fbuf)return 0x8CD5;Fbo*f=get_fbo(C->fbuf,0);if(!f||(!f->ctex&&!f->crb))return 0x8CD7;return 0x8CD5;}
void glGetFramebufferAttachmentParameteriv(u32 t,u32 a,u32 p,int*o){(void)t;Fbo*f=get_fbo(C->fbuf,0);*o=0;if(!f)return;if(p==0x8CD0)*o=a==0x8CE0?(f->ctex?0x1702:f->crb?0x8D41:0):a==0x8D00&&f->drb?0x8D41:0;else if(p==0x8CD1)*o=a==0x8CE0?(f->ctex?f->ctex:f->crb):f->drb;}
void glGetRenderbufferParameteriv(u32 t,u32 p,int*o){(void)t;Rb*r=get_rb(C->rbuf,0);*o=0;if(!r)return;if(p==0x8D42)*o=r->w;else if(p==0x8D43)*o=r->h;else if(p==0x8D44)*o=r->fmt;else if(p>=0x8D50&&p<=0x8D55)*o=p==0x8D54?24:p==0x8D55?8:8;}
// ---- clear
void glClear(u32 m){target();int x0=0,y0=0,x1=C->tw,y1=C->th;if(C->scissor){x0=MAX(x0,C->sx);y0=MAX(y0,C->sy);x1=MIN(x1,C->sx+C->sw);y1=MIN(y1,C->sy+C->sh_);}
    u32 col=0;for(int k=0;k<4;k++){float v=C->cc[k];v=v<0?0:v>1?1:v;col|=(u32)(v*255+0.5f)<<(8*k);}u32 keep=0;for(int k=0;k<4;k++)if(!(C->cmask>>k&1))keep|=0xFFu<<(8*k);
    for(int y=y0;y<y1;y++){if(m&0x4000&&C->tcol){u32*r=C->tcol+(size_t)y*C->tw;if(!keep)for(int x=x0;x<x1;x++)r[x]=col;else for(int x=x0;x<x1;x++)r[x]=(r[x]&keep)|(col&~keep);}
        if(m&0x100&&C->tdep&&C->dmask){float*d=C->tdep+(size_t)y*C->tw;float v=C->cd<0?0:C->cd>1?1:C->cd;for(int x=x0;x<x1;x++)d[x]=v;}if(m&0x400&&C->tst){u8*s=C->tst+(size_t)y*C->tw;for(int x=x0;x<x1;x++)s[x]=(s[x]&~C->swmask)|(C->cs&C->swmask);}}}
// ---- buffers
static Buf*bufof(u32 t){return get_buf(t==0x8893?C->ebuf:C->abuf,0);}
void glBindBuffer(u32 t,u32 b){if(b)get_buf(b,1);if(t==0x8893)C->ebuf=b;else C->abuf=b;}
void glBufferData(u32 t,long n,const void*d,u32 u){(void)u;Buf*b=bufof(t);if(!b){seterr(0x502);return;}kfree(b->d);b->d=kzalloc(n+16);b->n=n;if(d)memcpy(b->d,d,n);}
void glBufferSubData(u32 t,long o,long n,const void*d){Buf*b=bufof(t);if(!b||o<0||o+n>b->n){seterr(0x501);return;}memcpy(b->d+o,d,n);}
void glGetBufferParameteriv(u32 t,u32 p,int*o){Buf*b=bufof(t);*o=b?(p==0x8764?(int)b->n:0x88E4):0;}
// ---- textures
static Tex*texof(u32 tgt){int cube=tgt!=0xDE1;int id=cube?C->boundcube[C->unit]:C->bound2d[C->unit];return get_tex(id,0);}
void glBindTexture(u32 t,u32 id){if(id){Tex*x=get_tex(id,1);if(!x->minf){x->minf=0x2702;x->magf=0x2601;x->ws=x->wt=0x2901;}x->cube=t==0x8513;}if(t==0x8513)C->boundcube[C->unit]=id;else C->bound2d[C->unit]=id;}
static int face(u32 tt){return tt>=0x8515&&tt<=0x851A?tt-0x8515:0;}
static u32 cvt(const u8*p,u32 fmt,u32 type,int*bytes){u32 r=0,g=0,b=0,a=255;switch(type){case 0x8363:{u16 v=*(u16*)p;r=(v>>11)*255/31;g=((v>>5)&63)*255/63;b=(v&31)*255/31;*bytes=2;break;}case 0x8033:{u16 v=*(u16*)p;r=(v>>12)*17;g=((v>>8)&15)*17;b=((v>>4)&15)*17;a=(v&15)*17;*bytes=2;break;}case 0x8034:{u16 v=*(u16*)p;r=(v>>11)*255/31;g=((v>>6)&31)*255/31;b=((v>>1)&31)*255/31;a=(v&1)*255;*bytes=2;break;}
    default:switch(fmt){case 0x1908:case 0x8058:r=p[0];g=p[1];b=p[2];a=p[3];*bytes=4;break;case 0x80E1:b=p[0];g=p[1];r=p[2];a=p[3];*bytes=4;break;case 0x1907:case 0x8051:r=p[0];g=p[1];b=p[2];*bytes=3;break;case 0x1909:r=g=b=p[0];*bytes=1;break;case 0x1906:r=g=b=0;a=p[0];*bytes=1;break;case 0x190A:r=g=b=p[0];a=p[1];*bytes=2;break;default:r=p[0];g=p[1];b=p[2];a=p[3];*bytes=4;}}return r|(g<<8)|(b<<16)|(a<<24);}
static void upload(u32*dst,int dw,int x0,int y0,int w,int h,u32 fmt,u32 type,const u8*src){if(!src)return;int bpp;cvt(src,fmt,type,&bpp);int rowb=w*bpp;int al=C->unpack;int stride=(rowb+al-1)/al*al;for(int y=0;y<h;y++){const u8*p=src+(size_t)y*stride;u32*d=dst+(size_t)(y0+y)*dw+x0;for(int x=0;x<w;x++){int k;d[x]=cvt(p,fmt,type,&k);p+=k;}}}
void glTexImage2D(u32 tt,int lvl,int ifmt,int w,int h,int border,u32 fmt,u32 type,const void*d){(void)ifmt;(void)border;Tex*t=texof(tt==0xDE1?0xDE1:0x8513);if(!t){seterr(0x502);return;}if(lvl>0){t->mips=1;return;}int f=face(tt);kfree(t->px[f]);t->w[f]=w;t->h[f]=h;t->px[f]=kzalloc((size_t)w*h*4+4);upload(t->px[f],w,0,0,w,h,fmt,type,d);}
void glTexSubImage2D(u32 tt,int lvl,int x,int y,int w,int h,u32 fmt,u32 type,const void*d){if(lvl>0)return;Tex*t=texof(tt==0xDE1?0xDE1:0x8513);int f=face(tt);if(!t||!t->px[f]||x<0||y<0||x+w>t->w[f]||y+h>t->h[f]){seterr(0x501);return;}upload(t->px[f],t->w[f],x,y,w,h,fmt,type,d);}
void glCopyTexImage2D(u32 tt,int lvl,u32 ifmt,int x,int y,int w,int h,int b){(void)ifmt;(void)b;if(lvl>0)return;target();Tex*t=texof(tt==0xDE1?0xDE1:0x8513);int f=face(tt);if(!t)return;kfree(t->px[f]);t->w[f]=w;t->h[f]=h;t->px[f]=kzalloc((size_t)w*h*4+4);for(int j=0;j<h;j++)for(int i=0;i<w;i++){int sx=x+i,sy=y+j;if(sx>=0&&sy>=0&&sx<C->tw&&sy<C->th&&C->tcol)t->px[f][(size_t)j*w+i]=C->tcol[(size_t)sy*C->tw+sx];}}
void glCopyTexSubImage2D(u32 tt,int lvl,int xo,int yo,int x,int y,int w,int h){if(lvl>0)return;target();Tex*t=texof(tt==0xDE1?0xDE1:0x8513);int f=face(tt);if(!t||!t->px[f])return;for(int j=0;j<h;j++)for(int i=0;i<w;i++){int sx=x+i,sy=y+j,dx=xo+i,dy=yo+j;if(sx>=0&&sy>=0&&sx<C->tw&&sy<C->th&&dx>=0&&dy>=0&&dx<t->w[f]&&dy<t->h[f]&&C->tcol)t->px[f][(size_t)dy*t->w[f]+dx]=C->tcol[(size_t)sy*C->tw+sx];}}
// ETC1 compressed textures (the only compressed format OpenGL ES 2.0 promises)
static int clamp255(int v){return v<0?0:v>255?255:v;}
static void etc1(const u8*b,u32*out,int stride){static const int tab[8][4]={{2,8,-2,-8},{5,17,-5,-17},{9,29,-9,-29},{13,42,-13,-42},{18,60,-18,-60},{24,80,-24,-80},{33,106,-33,-106},{47,183,-47,-183}};int diff=b[3]&2,flip=b[3]&1;int base[2][3];
    if(diff){for(int c=0;c<3;c++){int v=b[c]>>3;int d=b[c]&7;if(d>=4)d-=8;int v2=v+d;base[0][c]=(v<<3)|(v>>2);base[1][c]=(v2<<3)|(v2>>2);}}else for(int c=0;c<3;c++){int v1=b[c]>>4,v2=b[c]&15;base[0][c]=v1*17;base[1][c]=v2*17;}
    int t1=(b[3]>>5)&7,t2=(b[3]>>2)&7;u32 bits=((u32)b[4]<<24)|((u32)b[5]<<16)|((u32)b[6]<<8)|b[7];for(int x=0;x<4;x++)for(int y=0;y<4;y++){int sub=flip?(y>=2):(x>=2);int i=x*4+y;int msb=(bits>>(16+i))&1,lsb=(bits>>i)&1;int idx=(msb<<1)|lsb;int m=tab[sub?t2:t1][idx==0?0:idx==1?1:idx==2?2:3];int r=clamp255(base[sub][0]+m),g=clamp255(base[sub][1]+m),bl=clamp255(base[sub][2]+m);out[y*stride+x]=r|(g<<8)|(bl<<16)|0xFF000000u;}}
void glCompressedTexImage2D(u32 tt,int lvl,u32 fmt,int w,int h,int border,int size,const void*d){(void)border;(void)size;if(lvl>0)return;Tex*t=texof(tt==0xDE1?0xDE1:0x8513);int f=face(tt);if(!t)return;kfree(t->px[f]);t->w[f]=w;t->h[f]=h;t->px[f]=kzalloc((size_t)w*h*4+4);
    if(fmt==0x8D64&&d){const u8*p=d;u32 blk[16];for(int by=0;by<(h+3)/4;by++)for(int bx=0;bx<(w+3)/4;bx++){etc1(p,blk,4);p+=8;for(int y=0;y<4;y++)for(int x=0;x<4;x++){int X=bx*4+x,Y=by*4+y;if(X<w&&Y<h)t->px[f][(size_t)Y*w+X]=blk[y*4+x];}}}else{for(int i=0;i<w*h;i++)t->px[f][i]=0xFFFF00FF;}}
void glCompressedTexSubImage2D(u32 tt,int l,int x,int y,int w,int h,u32 fmt,int s,const void*d){(void)tt;(void)l;(void)x;(void)y;(void)w;(void)h;(void)fmt;(void)s;(void)d;}
void glGenerateMipmap(u32 t){Tex*x=texof(t);if(x)x->mips=1;}
void glTexParameteri(u32 tt,u32 p,int v){Tex*t=texof(tt);if(!t)return;switch(p){case 0x2801:t->minf=v;break;case 0x2800:t->magf=v;break;case 0x2802:t->ws=v;break;case 0x2803:t->wt=v;break;}}
void glTexParameterf(u32 tt,u32 p,float v){glTexParameteri(tt,p,(int)v);}void glTexParameteriv(u32 tt,u32 p,const int*v){glTexParameteri(tt,p,v[0]);}void glTexParameterfv(u32 tt,u32 p,const float*v){glTexParameteri(tt,p,(int)v[0]);}
void glGetTexParameteriv(u32 tt,u32 p,int*o){Tex*t=texof(tt);*o=0;if(!t)return;*o=p==0x2801?t->minf:p==0x2800?t->magf:p==0x2802?t->ws:p==0x2803?t->wt:0;}void glGetTexParameterfv(u32 tt,u32 p,float*o){int v;glGetTexParameteriv(tt,p,&v);*o=v;}
static float wrap(float s,int mode,int n,int*i0){float x=s*n-0.5f;int k=(int)(x>=0?x:x-1);float fr=x-k;(void)mode;*i0=k;return fr;}
static int wi(int i,int n,int mode){if(mode==0x2901){i%=n;if(i<0)i+=n;return i;}if(mode==0x8370){int p=2*n;i%=p;if(i<0)i+=p;return i<n?i:p-1-i;}return i<0?0:i>=n?n-1:i;}
static void texel(u32 v,float*o){o[0]=(v&255)*(1/255.0f);o[1]=((v>>8)&255)*(1/255.0f);o[2]=((v>>16)&255)*(1/255.0f);o[3]=(v>>24)*(1/255.0f);}
static void sample2(const u32*px,int w,int h,int ws,int wt,int lin,float s,float t,float*o){if(!lin){float x=s*w,y=t*h;int i=(int)(x>=0?x:x-1),j=(int)(y>=0?y:y-1);texel(px[(size_t)wi(j,h,wt)*w+wi(i,w,ws)],o);return;}
    int i0,j0;float fx=wrap(s,ws,w,&i0),fy=wrap(t,wt,h,&j0);int i1=wi(i0+1,w,ws),j1=wi(j0+1,h,wt);i0=wi(i0,w,ws);j0=wi(j0,h,wt);float a[4],b[4],c[4],d[4];texel(px[(size_t)j0*w+i0],a);texel(px[(size_t)j0*w+i1],b);texel(px[(size_t)j1*w+i0],c);texel(px[(size_t)j1*w+i1],d);
    for(int k=0;k<4;k++){float top=a[k]+(b[k]-a[k])*fx,bot=c[k]+(d[k]-c[k])*fx;o[k]=top+(bot-top)*fy;}}
static int texfn(void*ctx,int unit,int cube,const float*co,float bias,float*o){(void)ctx;(void)bias;unit&=31;Tex*t=get_tex(cube?C->boundcube[unit]:C->bound2d[unit],0);if(!t){o[0]=o[1]=o[2]=0;o[3]=1;return 1;}int f=0;float s=co[0],tt=co[1];
    if(cube){float x=co[0],y=co[1],z=co[2],ax=x<0?-x:x,ay=y<0?-y:y,az=z<0?-z:z,ma,sc,tc;if(ax>=ay&&ax>=az){f=x>0?0:1;ma=ax;sc=x>0?-z:z;tc=-y;}else if(ay>=az){f=y>0?2:3;ma=ay;sc=x;tc=y>0?z:-z;}else{f=z>0?4:5;ma=az;sc=z>0?x:-x;tc=-y;}s=(sc/ma+1)/2;tt=(tc/ma+1)/2;}
    if(!t->px[f]){o[0]=o[1]=o[2]=0;o[3]=1;return 1;}int lin=t->magf==0x2601;sample2(t->px[f],t->w[f],t->h[f],cube?0x812F:t->ws,cube?0x812F:t->wt,lin,s,tt,o);return 1;}
// ---- shaders and programs
u32 glCreateShader(u32 type){int id=new_sh();Sobj*s=get_sh(id,0);s->type=type;return id;}
void glShaderSource(u32 id,int n,const char*const*str,const int*len){Sobj*s=get_sh(id,0);if(!s){seterr(0x501);return;}int tot=0;for(int i=0;i<n;i++)tot+=len&&len[i]>=0?len[i]:(int)strlen(str[i]);kfree(s->src);s->src=kmalloc(tot+1);int k=0;for(int i=0;i<n;i++){int l=len&&len[i]>=0?len[i]:(int)strlen(str[i]);memcpy(s->src+k,str[i],l);k+=l;}s->src[k]=0;}
void glCompileShader(u32 id){Sobj*s=get_sh(id,0);if(!s)return;s->compiled=glsl_compile(s->type==0x8B30?1:0,s->src?s->src:"",&s->sh);}
void glDeleteShader(u32 id){Sobj*s=get_sh(id,0);if(s){kfree(s->src);s->used=0;}}
void glGetShaderiv(u32 id,u32 p,int*o){Sobj*s=get_sh(id,0);*o=0;if(!s)return;switch(p){case 0x8B4F:*o=s->type;break;case 0x8B81:*o=s->compiled;break;case 0x8B84:*o=strlen(s->sh.log)+1;break;case 0x8B88:*o=s->src?strlen(s->src)+1:0;break;}}
void glGetShaderInfoLog(u32 id,int max,int*len,char*o){Sobj*s=get_sh(id,0);const char*l=s?s->sh.log:"";int n=strlen(l);if(max>0){if(n>max-1)n=max-1;memcpy(o,l,n);o[n]=0;}if(len)*len=n;}
void glGetShaderSource(u32 id,int max,int*len,char*o){Sobj*s=get_sh(id,0);const char*l=s&&s->src?s->src:"";int n=strlen(l);if(max>0){if(n>max-1)n=max-1;memcpy(o,l,n);o[n]=0;}if(len)*len=n;}
void glGetShaderPrecisionFormat(u32 st,u32 pt,int*range,int*prec){(void)st;if(pt>=0x8DF3){range[0]=range[1]=31;*prec=0;}else{range[0]=range[1]=127;*prec=23;}}
void glReleaseShaderCompiler(void){}void glShaderBinary(int n,const u32*s,u32 f,const void*b,int l){(void)n;(void)s;(void)f;(void)b;(void)l;seterr(0x500);}
u32 glCreateProgram(void){return new_prog();}void glDeleteProgram(u32 id){Prog*p=get_prog(id,0);if(p){kfree(p->vr);kfree(p->fr);p->used=0;if(C->cur==(int)id)C->cur=0;}}
void glAttachShader(u32 p,u32 s){Prog*x=get_prog(p,0);Sobj*o=get_sh(s,0);if(!x||!o){seterr(0x501);return;}if(o->type==0x8B30)x->fs=s;else x->vs=s;}void glDetachShader(u32 p,u32 s){Prog*x=get_prog(p,0);if(!x)return;if(x->fs==(int)s)x->fs=0;if(x->vs==(int)s)x->vs=0;}
void glBindAttribLocation(u32 p,u32 loc,const char*n){Prog*x=get_prog(p,0);if(!x||x->bind_n>=16)return;strlcpy(x->bind[x->bind_n],n,64);x->bind_l[x->bind_n++]=loc;}
static void seedconsts(float(*r)[4],const Shader*s){for(int i=0;i<s->nconst;i++)memcpy(r[s->constbase+i],s->consts[i],16);}
void glLinkProgram(u32 id){Prog*p=get_prog(id,0);if(!p)return;p->linked=0;Sobj*v=get_sh(p->vs,0),*f=get_sh(p->fs,0);if(!v||!f||!v->compiled||!f->compiled){strlcpy(p->log,"Attached shaders are missing or did not compile.",512);return;}
    p->v=v->sh;p->f=f->sh;// varyings: each fragment input takes the vertex output of the same name
    for(int i=0;i<p->f.nin;i++){p->vlink[i]=-1;for(int j=0;j<p->v.nout;j++)if(!strcmp(p->f.in[i].name,p->v.out[j].name))p->vlink[i]=j;if(p->vlink[i]<0){ksnprintf(p->log,512,"Varying %s is not written by the vertex shader.",p->f.in[i].name);return;}}
    int used=0;for(int i=0;i<p->v.nin;i++){p->aloc[i]=-1;if(p->v.in[i].loc>=0)p->aloc[i]=p->v.in[i].loc;else for(int k=0;k<p->bind_n;k++)if(!strcmp(p->bind[k],p->v.in[i].name))p->aloc[i]=p->bind_l[k];if(p->aloc[i]>=0)used|=1<<p->aloc[i];}
    for(int i=0;i<p->v.nin;i++)if(p->aloc[i]<0){int l=0;while(used>>l&1)l++;p->aloc[i]=l;used|=1<<l;}
    p->nuni=0;for(int st=0;st<2;st++){Shader*s=st?&p->f:&p->v;for(int i=0;i<s->nuni;i++){Uni*u=0;for(int k=0;k<p->nuni;k++)if(!strcmp(p->uni[k].name,s->uni[i].name))u=&p->uni[k];if(!u&&p->nuni<96){u=&p->uni[p->nuni++];strlcpy(u->name,s->uni[i].name,64);u->ty=s->uni[i].ty;u->vreg=u->freg=-1;}if(u){if(st)u->freg=s->uni[i].reg;else u->vreg=s->uni[i].reg;}}}
    kfree(p->vr);kfree(p->fr);p->vr=kzalloc((size_t)p->v.nregs*16+16);p->fr=kzalloc((size_t)p->f.nregs*16+16);seedconsts(p->vr,&p->v);seedconsts(p->fr,&p->f);p->linked=1;p->log[0]=0;}
void glUseProgram(u32 id){C->cur=id;}void glValidateProgram(u32 id){(void)id;}
void glGetProgramiv(u32 id,u32 pn,int*o){Prog*p=get_prog(id,0);*o=0;if(!p)return;switch(pn){case 0x8B82:case 0x8B83:*o=p->linked;break;case 0x8B84:*o=strlen(p->log)+1;break;case 0x8B85:*o=(p->vs?1:0)+(p->fs?1:0);break;case 0x8B89:*o=p->linked?p->v.nin:0;break;case 0x8B8A:*o=64;break;case 0x8B86:*o=p->linked?p->nuni:0;break;case 0x8B87:*o=64;break;case 0x8B80:*o=0;break;}}
void glGetProgramInfoLog(u32 id,int max,int*len,char*o){Prog*p=get_prog(id,0);const char*l=p?p->log:"";int n=strlen(l);if(max>0){if(n>max-1)n=max-1;memcpy(o,l,n);o[n]=0;}if(len)*len=n;}
void glGetAttachedShaders(u32 id,int max,int*cnt,u32*o){Prog*p=get_prog(id,0);int n=0;if(p){if(p->vs&&n<max)o[n++]=p->vs;if(p->fs&&n<max)o[n++]=p->fs;}if(cnt)*cnt=n;}
int glGetAttribLocation(u32 id,const char*n){Prog*p=get_prog(id,0);if(!p||!p->linked)return -1;for(int i=0;i<p->v.nin;i++)if(!strcmp(p->v.in[i].name,n))return p->aloc[i];return -1;}
static u32 gltype(Ty t){if(t.t==T_S2D)return 0x8B5E;if(t.t==T_SCUBE)return 0x8B60;if(t.cols>1)return t.cols==2?0x8B5A:t.cols==3?0x8B5B:0x8B5C;if(t.t==T_FLOAT)return t.n==1?0x1406:0x8B50+t.n-2;if(t.t==T_INT)return t.n==1?0x1404:0x8B53+t.n-2;return t.n==1?0x8B56:0x8B57+t.n-2;}
static void active(const char*nm,Ty t,int max,int*len,int*size,u32*type,char*o){int n=strlen(nm);if(max>0){if(n>max-1)n=max-1;memcpy(o,nm,n);o[n]=0;}if(len)*len=n;if(size)*size=t.arr?t.arr:1;if(type)*type=gltype(t);}
void glGetActiveAttrib(u32 id,u32 i,int max,int*len,int*size,u32*type,char*o){Prog*p=get_prog(id,0);if(!p||i>=(u32)p->v.nin){seterr(0x501);return;}active(p->v.in[i].name,p->v.in[i].ty,max,len,size,type,o);}
void glGetActiveUniform(u32 id,u32 i,int max,int*len,int*size,u32*type,char*o){Prog*p=get_prog(id,0);if(!p||i>=(u32)p->nuni){seterr(0x501);return;}char nm[70];strlcpy(nm,p->uni[i].name,64);if(p->uni[i].ty.arr){int l=strlen(nm);strlcpy(nm+l,"[0]",6);}active(nm,p->uni[i].ty,max,len,size,type,o);}
// uniform locations: index*256 + array element
int glGetUniformLocation(u32 id,const char*n){Prog*p=get_prog(id,0);if(!p||!p->linked)return -1;char b[80];strlcpy(b,n,80);int el=0;char*br=strchr(b,'[');if(br){el=0;for(char*q=br+1;*q>='0'&&*q<='9';q++)el=el*10+*q-'0';*br=0;}for(int i=0;i<p->nuni;i++)if(!strcmp(p->uni[i].name,b)){if(el&&el>=(p->uni[i].ty.arr?p->uni[i].ty.arr:1))return -1;return i*256+el;}return -1;}
static void setuni(int loc,int comps,int cnt,const float*v,int isint){Prog*p=get_prog(C->cur,0);if(!p||loc<0)return;Uni*u=&p->uni[(loc>>8)%96];if((loc>>8)>=p->nuni)return;int el=loc&255,cols=u->ty.cols;int total=u->ty.arr?u->ty.arr:1;(void)isint;
    for(int k=0;k<cnt&&el+k<total;k++)for(int c=0;c<cols;c++){float x[4]={0,0,0,0};for(int q=0;q<comps;q++)x[q]=v[(k*cols+c)*comps+q];int reg=(el+k)*cols+c;if(u->vreg>=0)memcpy(p->vr[u->vreg+reg],x,16);if(u->freg>=0)memcpy(p->fr[u->freg+reg],x,16);}}
void glUniform1f(int l,float a){float v[1]={a};setuni(l,1,1,v,0);}void glUniform2f(int l,float a,float b){float v[2]={a,b};setuni(l,2,1,v,0);}void glUniform3f(int l,float a,float b,float c){float v[3]={a,b,c};setuni(l,3,1,v,0);}void glUniform4f(int l,float a,float b,float c,float d){float v[4]={a,b,c,d};setuni(l,4,1,v,0);}
void glUniform1i(int l,int a){float v[1]={(float)a};setuni(l,1,1,v,1);}void glUniform2i(int l,int a,int b){float v[2]={(float)a,(float)b};setuni(l,2,1,v,1);}void glUniform3i(int l,int a,int b,int c){float v[3]={(float)a,(float)b,(float)c};setuni(l,3,1,v,1);}void glUniform4i(int l,int a,int b,int c,int d){float v[4]={(float)a,(float)b,(float)c,(float)d};setuni(l,4,1,v,1);}
void glUniform1fv(int l,int n,const float*v){setuni(l,1,n,v,0);}void glUniform2fv(int l,int n,const float*v){setuni(l,2,n,v,0);}void glUniform3fv(int l,int n,const float*v){setuni(l,3,n,v,0);}void glUniform4fv(int l,int n,const float*v){setuni(l,4,n,v,0);}
static void iv(int l,int c,int n,const int*v){float t[256];int m=c*n;if(m>256)m=256;for(int i=0;i<m;i++)t[i]=v[i];setuni(l,c,m/c,t,1);}
void glUniform1iv(int l,int n,const int*v){iv(l,1,n,v);}void glUniform2iv(int l,int n,const int*v){iv(l,2,n,v);}void glUniform3iv(int l,int n,const int*v){iv(l,3,n,v);}void glUniform4iv(int l,int n,const int*v){iv(l,4,n,v);}
static void umat(int l,int d,int n,int tr,const float*v){float t[1024];int m=d*d*n;if(m>1024)m=1024;for(int k=0;k<m/(d*d);k++)for(int c=0;c<d;c++)for(int r=0;r<d;r++)t[k*d*d+c*d+r]=tr?v[k*d*d+r*d+c]:v[k*d*d+c*d+r];setuni(l,d,m/(d*d),t,0);}
void glUniformMatrix2fv(int l,int n,int tr,const float*v){umat(l,2,n,tr,v);}void glUniformMatrix3fv(int l,int n,int tr,const float*v){umat(l,3,n,tr,v);}void glUniformMatrix4fv(int l,int n,int tr,const float*v){umat(l,4,n,tr,v);}
void glGetUniformfv(u32 id,int loc,float*o){Prog*p=get_prog(id,0);if(!p||loc<0||(loc>>8)>=p->nuni)return;Uni*u=&p->uni[loc>>8];int reg=(loc&255)*u->ty.cols;float(*r)[4]=u->vreg>=0?p->vr:p->fr;int base=u->vreg>=0?u->vreg:u->freg;for(int c=0;c<u->ty.cols;c++)for(int q=0;q<u->ty.n;q++)o[c*u->ty.n+q]=r[base+reg+c][q];}
void glGetUniformiv(u32 id,int loc,int*o){float f[16];memset(f,0,sizeof f);glGetUniformfv(id,loc,f);for(int i=0;i<16;i++)o[i]=(int)f[i];}
// ---- vertex attributes
void glEnableVertexAttribArray(u32 i){if(i<MAXV)C->at[i].on=1;}void glDisableVertexAttribArray(u32 i){if(i<MAXV)C->at[i].on=0;}
void glVertexAttribPointer(u32 i,int size,u32 type,int norm,int stride,const void*p){if(i>=MAXV){seterr(0x501);return;}Attr*a=&C->at[i];a->size=size;a->type=type;a->norm=norm;a->stride=stride;a->buf=C->abuf;a->ptr=p;}
void glVertexAttrib4f(u32 i,float x,float y,float z,float w){if(i<MAXV){C->gen[i][0]=x;C->gen[i][1]=y;C->gen[i][2]=z;C->gen[i][3]=w;}}void glVertexAttrib1f(u32 i,float x){glVertexAttrib4f(i,x,0,0,1);}void glVertexAttrib2f(u32 i,float x,float y){glVertexAttrib4f(i,x,y,0,1);}void glVertexAttrib3f(u32 i,float x,float y,float z){glVertexAttrib4f(i,x,y,z,1);}
void glVertexAttrib1fv(u32 i,const float*v){glVertexAttrib4f(i,v[0],0,0,1);}void glVertexAttrib2fv(u32 i,const float*v){glVertexAttrib4f(i,v[0],v[1],0,1);}void glVertexAttrib3fv(u32 i,const float*v){glVertexAttrib4f(i,v[0],v[1],v[2],1);}void glVertexAttrib4fv(u32 i,const float*v){glVertexAttrib4f(i,v[0],v[1],v[2],v[3]);}
void glGetVertexAttribiv(u32 i,u32 p,int*o){*o=0;if(i>=MAXV)return;Attr*a=&C->at[i];switch(p){case 0x8622:*o=a->on;break;case 0x8623:*o=a->size?a->size:4;break;case 0x8624:*o=a->stride;break;case 0x8625:*o=a->type?a->type:0x1406;break;case 0x886A:*o=a->norm;break;case 0x889F:*o=a->buf;break;case 0x8626:*o=(int)C->gen[i][0];break;}}
void glGetVertexAttribfv(u32 i,u32 p,float*o){if(p==0x8626&&i<MAXV){memcpy(o,C->gen[i],16);return;}int v;glGetVertexAttribiv(i,p,&v);*o=v;}
void glGetVertexAttribPointerv(u32 i,u32 p,void**o){(void)p;*o=i<MAXV?(void*)C->at[i].ptr:0;}
static void fetch(Attr*a,int loc,int idx,float*o){if(!a->on){memcpy(o,C->gen[loc],16);return;}const u8*base;if(a->buf){Buf*b=get_buf(a->buf,0);if(!b||!b->d){o[0]=o[1]=o[2]=0;o[3]=1;return;}base=b->d+(uintptr_t)a->ptr;}else base=a->ptr;if(!base){o[0]=o[1]=o[2]=0;o[3]=1;return;}
    int es=a->type==0x1400||a->type==0x1401?1:a->type==0x1402||a->type==0x1403?2:4;int stride=a->stride?a->stride:es*a->size;const u8*p=base+(size_t)idx*stride;o[0]=o[1]=o[2]=0;o[3]=1;
    for(int k=0;k<a->size&&k<4;k++){float v;switch(a->type){case 0x1400:{i8 x=((const i8*)p)[k];v=a->norm?(x<-127?-1:x/127.0f):x;break;}case 0x1401:{u8 x=p[k];v=a->norm?x/255.0f:x;break;}case 0x1402:{i16 x=((const i16*)p)[k];v=a->norm?x/32767.0f:x;break;}case 0x1403:{u16 x=((const u16*)p)[k];v=a->norm?x/65535.0f:x;break;}case 0x140C:{i32 x=((const i32*)p)[k];v=a->norm?x/65536.0f:x/65536.0f;break;}case 0x1404:v=(float)((const i32*)p)[k];break;case 0x1405:v=(float)((const u32*)p)[k];break;default:v=((const float*)p)[k];}o[k]=v;}}
// ---- the pipeline
typedef struct{float p[4];float v[32][4];float ps;}Vx;             // clip-space position, varyings, point size
typedef struct{float x,y,z,iw;float v[32][4];}Sv;                   // window position and 1/w; varyings divided by w
static Prog*GP;static int NV;static Run FR;static int FACING;
static int INST;  // the instance being drawn (instanced drawing)
static void shade_vertex(int idx,Vx*o){Shader*s=&GP->v;float(*r)[4]=GP->vr;for(int i=0;i<s->nin;i++){int l=GP->aloc[i];if(l<MAXV)fetch(&C->at[l],l,C->at[l].div?INST/(int)C->at[l].div:idx,r[s->in[i].reg]);}r[s->psize_reg][0]=1;Run rn={r,0,texfn};glsl_run(s,&rn);memcpy(o->p,r[s->pos_reg],16);o->ps=r[s->psize_reg][0];for(int i=0;i<NV;i++){int j=GP->vlink[i];memcpy(o->v[i],r[s->out[j].reg],16);}}
static float bf(int f,const float*s,const float*d,int k){switch(f){case 0:return 0;case 1:return 1;case 0x300:return s[k];case 0x301:return 1-s[k];case 0x302:return s[3];case 0x303:return 1-s[3];case 0x304:return d[3];case 0x305:return 1-d[3];case 0x306:return d[k];case 0x307:return 1-d[k];case 0x308:{float a=s[3],b=1-d[3];return k==3?1:(a<b?a:b);}
    case 0x8001:return C->bc[k];case 0x8002:return 1-C->bc[k];case 0x8003:return C->bc[3];case 0x8004:return 1-C->bc[3];}return 1;}
static int dtest(float z,float d){switch(C->dfunc){case 0x200:return 0;case 0x201:return z<d;case 0x202:return z==d;case 0x203:return z<=d;case 0x204:return z>d;case 0x205:return z!=d;case 0x206:return z>=d;}return 1;}
static int stest(int s){int r=C->sref&C->smask,v=s&C->smask;switch(C->sfunc){case 0x200:return 0;case 0x201:return r<v;case 0x202:return r==v;case 0x203:return r<=v;case 0x204:return r>v;case 0x205:return r!=v;case 0x206:return r>=v;}return 1;}
static u8 sop(u32 op,u8 s){switch(op){case 0:return 0;case 0x1E01:return C->sref;case 0x1E02:return s<255?s+1:255;case 0x1E03:return s?s-1:0;case 0x150A:return ~s;case 0x8507:return s+1;case 0x8508:return s-1;}return s;}
static void stw(u8*p,u32 op){*p=(*p&~C->swmask)|(sop(op,*p)&C->swmask);}
static int CX0,CY0,CX1,CY1;
static void fragment(int x,int y,float z,const float*vary,float pcx,float pcy){size_t k=(size_t)y*C->tw+x;
    if(C->stenciltest&&C->tst){if(!stest(C->tst[k])){stw(&C->tst[k],C->sfail);return;}}
    if(C->depthtest&&C->tdep){if(!dtest(z,C->tdep[k])){if(C->stenciltest&&C->tst)stw(&C->tst[k],C->szfail);return;}}
    float(*r)[4]=GP->fr;Shader*fs=&GP->f;for(int i=0;i<NV;i++)memcpy(r[fs->in[i].reg],vary+4*i,16);r[fs->fragcoord_reg][0]=x+0.5f;r[fs->fragcoord_reg][1]=y+0.5f;r[fs->fragcoord_reg][2]=z;r[fs->fragcoord_reg][3]=1;r[fs->frontfacing_reg][0]=FACING;r[fs->pointcoord_reg][0]=pcx;r[fs->pointcoord_reg][1]=pcy;
    if(!glsl_run(fs,&FR))return;if(C->stenciltest&&C->tst)stw(&C->tst[k],C->szpass);if(C->depthtest&&C->tdep&&C->dmask)C->tdep[k]=z;if(!C->tcol)return;
    float s[4];for(int q=0;q<4;q++){float v=r[fs->fragcolor_reg][q];s[q]=v!=v?0:v<0?0:v>1?1:v;}u32 old=C->tcol[k];
    if(C->blend){float d[4];texel(old,d);float o[4];for(int q=0;q<4;q++){int al=q==3;float sf=bf(al?C->bsrca:C->bsrc,s,d,q),df=bf(al?C->bdsta:C->bdst,s,d,q);u32 eq=al?C->beqa:C->beq;float v=eq==0x800A?s[q]*sf-d[q]*df:eq==0x800B?d[q]*df-s[q]*sf:eq==0x8007?(s[q]<d[q]?s[q]:d[q]):eq==0x8008?(s[q]>d[q]?s[q]:d[q]):s[q]*sf+d[q]*df;o[q]=v<0?0:v>1?1:v;}memcpy(s,o,16);}
    u32 c=0;for(int q=0;q<4;q++)c|=(u32)(s[q]*255+0.5f)<<(8*q);if(C->cmask!=15){u32 keep=0;for(int q=0;q<4;q++)if(!(C->cmask>>q&1))keep|=0xFFu<<(8*q);c=(c&~keep)|(old&keep);}C->tcol[k]=c;}
static void tosv(const Vx*v,Sv*s){float iw=1/v->p[3];s->x=C->vx+(v->p[0]*iw+1)*0.5f*C->vw;s->y=C->vy+(v->p[1]*iw+1)*0.5f*C->vh;float z=v->p[2]*iw;s->z=C->dn+(z+1)*0.5f*(C->df-C->dn);s->iw=iw;for(int i=0;i<NV;i++)for(int q=0;q<4;q++)s->v[i][q]=v->v[i][q]*iw;}
// edge function, exactly antisymmetric: E(p,q) == -E(q,p) bit for bit, so neighbouring triangles agree on shared edges
static float edgef(const Sv*p,const Sv*q,float px,float py){if(p->y>q->y||(p->y==q->y&&p->x>q->x))return -((p->x-q->x)*(py-q->y)-(p->y-q->y)*(px-q->x));return (q->x-p->x)*(py-p->y)-(q->y-p->y)*(px-p->x);}
static int owns(const Sv*p,const Sv*q){float dx=q->x-p->x,dy=q->y-p->y;return dy>0||(dy==0&&dx>0);}
static void tri_raster(const Sv*a,const Sv*b,const Sv*c){float area=(b->x-a->x)*(c->y-a->y)-(c->x-a->x)*(b->y-a->y);if(area==0||area!=area)return;int ccw=area>0;FACING=(C->front==0x901)?ccw:!ccw;
    if(C->cull){if(C->cullface==0x408)return;int back=!FACING;if((C->cullface==0x405&&back)||(C->cullface==0x404&&!back))return;}
    if(!ccw){const Sv*t=b;b=c;c=t;area=-area;}
    float minx=a->x,maxx=a->x,miny=a->y,maxy=a->y;if(b->x<minx)minx=b->x;if(c->x<minx)minx=c->x;if(b->x>maxx)maxx=b->x;if(c->x>maxx)maxx=c->x;if(b->y<miny)miny=b->y;if(c->y<miny)miny=c->y;if(b->y>maxy)maxy=b->y;if(c->y>maxy)maxy=c->y;
    int x0=(int)(minx>CX0?minx:CX0),x1=(int)(maxx+1<CX1?maxx+1:CX1),y0=(int)(miny>CY0?miny:CY0),y1=(int)(maxy+1<CY1?maxy+1:CY1);if(x0>=x1||y0>=y1)return;
    float ia=1/area;float zo=C->polyoff?C->pou*(1/16777216.0f):0;float vary[32*4];int o0=owns(b,c),o1=owns(c,a),o2=owns(a,b);
    for(int y=y0;y<y1;y++){float py=y+0.5f;for(int x=x0;x<x1;x++){float px=x+0.5f;float e0=edgef(b,c,px,py),e1=edgef(c,a,px,py),e2=edgef(a,b,px,py);
        if(e0<0||e1<0||e2<0)continue;if((e0==0&&!o0)||(e1==0&&!o1)||(e2==0&&!o2))continue;float w0=e0*ia,w1=e1*ia,w2=e2*ia;
        float z=w0*a->z+w1*b->z+w2*c->z+zo;float iw=w0*a->iw+w1*b->iw+w2*c->iw;float w=1/iw;for(int i=0;i<NV;i++)for(int q=0;q<4;q++)vary[4*i+q]=(w0*a->v[i][q]+w1*b->v[i][q]+w2*c->v[i][q])*w;
        fragment(x,y,z<0?0:z>1?1:z,vary,0,0);}}}
// clipping against the near plane (z = -w) keeps divisions by w safe; the rest is cut by the screen rectangle
static void lerpv(const Vx*a,const Vx*b,float t,Vx*o){for(int q=0;q<4;q++)o->p[q]=a->p[q]+(b->p[q]-a->p[q])*t;for(int i=0;i<NV;i++)for(int q=0;q<4;q++)o->v[i][q]=a->v[i][q]+(b->v[i][q]-a->v[i][q])*t;o->ps=a->ps;}
static void triangle(const Vx*a,const Vx*b,const Vx*c){const Vx*in[3]={a,b,c};float d[3];int nin=0;for(int i=0;i<3;i++){d[i]=in[i]->p[2]+in[i]->p[3];if(d[i]>=0&&in[i]->p[3]>1e-6f)nin++;}
    if(nin==3){Sv s[3];tosv(a,&s[0]);tosv(b,&s[1]);tosv(c,&s[2]);tri_raster(&s[0],&s[1],&s[2]);return;}if(nin==0)return;
    static Vx poly[6];int n=0;for(int i=0;i<3;i++){const Vx*p=in[i],*q=in[(i+1)%3];float dp=d[i],dq=d[(i+1)%3];if(dp>=0)poly[n++]=*p;if((dp>=0)!=(dq>=0)){float t=dp/(dp-dq);lerpv(p,q,t,&poly[n++]);}}
    Sv s[6];for(int i=0;i<n;i++){if(poly[i].p[3]<1e-6f)poly[i].p[3]=1e-6f;tosv(&poly[i],&s[i]);}for(int i=1;i+1<n;i++)tri_raster(&s[0],&s[i],&s[i+1]);}
static void line(const Vx*a,const Vx*b){if(a->p[3]<=1e-6f||b->p[3]<=1e-6f)return;Sv s,e;tosv(a,&s);tosv(b,&e);FACING=1;float dx=e.x-s.x,dy=e.y-s.y;int n=(int)((dx<0?-dx:dx)>(dy<0?-dy:dy)?(dx<0?-dx:dx):(dy<0?-dy:dy))+1;float vary[32*4];int wdt=(int)(C->lw+0.5f);if(wdt<1)wdt=1;
    for(int i=0;i<n;i++){float t=n>1?(float)i/(n-1):0;float x=s.x+dx*t,y=s.y+dy*t,z=s.z+(e.z-s.z)*t,iw=s.iw+(e.iw-s.iw)*t;for(int k=0;k<NV;k++)for(int q=0;q<4;q++)vary[4*k+q]=(s.v[k][q]+(e.v[k][q]-s.v[k][q])*t)/iw;
        for(int o=0;o<wdt;o++){int px=(int)x,py=(int)y;if((dx<0?-dx:dx)>(dy<0?-dy:dy))py+=o-wdt/2;else px+=o-wdt/2;if(px>=CX0&&px<CX1&&py>=CY0&&py<CY1)fragment(px,py,z<0?0:z>1?1:z,vary,0,0);}}}
static void point(const Vx*a){if(a->p[3]<=1e-6f)return;Sv s;tosv(a,&s);FACING=1;float ps=a->ps<1?1:a->ps;float vary[32*4];for(int k=0;k<NV;k++)for(int q=0;q<4;q++)vary[4*k+q]=s.v[k][q]/s.iw;int x0=(int)(s.x-ps/2+0.5f),y0=(int)(s.y-ps/2+0.5f),n=(int)(ps+0.5f);
    for(int j=0;j<n;j++)for(int i=0;i<n;i++){int px=x0+i,py=y0+j;if(px>=CX0&&px<CX1&&py>=CY0&&py<CY1)fragment(px,py,s.z,vary,(i+0.5f)/n,1-(j+0.5f)/n);}}
static Vx*vcache;static int vcap;
static void draw(u32 mode,int count,const u32*idx,int first){if(count<=0)return;GP=get_prog(C->cur,0);if(!GP||!GP->linked)return;target();NV=GP->f.nin;if(NV>32)NV=32;FR.r=GP->fr;FR.tex=texfn;
    CX0=0;CY0=0;CX1=C->tw;CY1=C->th;if(C->scissor){CX0=MAX(CX0,C->sx);CY0=MAX(CY0,C->sy);CX1=MIN(CX1,C->sx+C->sw);CY1=MIN(CY1,C->sy+C->sh_);}if(CX0>=CX1||CY0>=CY1)return;
    // every vertex is shaded once
    int lo=first,hi=first+count-1;if(idx){lo=0x7FFFFFFF;hi=0;for(int i=0;i<count;i++){if((int)idx[i]<lo)lo=idx[i];if((int)idx[i]>hi)hi=idx[i];}}int nvx=hi-lo+1;if(nvx<=0||nvx>(1<<22))return;if(nvx>vcap){kfree(vcache);vcap=nvx+256;vcache=kmalloc((size_t)vcap*sizeof(Vx));if(!vcache){vcap=0;return;}}
    if(idx){u8*done=kzalloc(nvx);for(int i=0;i<count;i++){int k=idx[i]-lo;if(!done[k]){done[k]=1;shade_vertex(idx[i],&vcache[k]);}}kfree(done);}else for(int i=0;i<nvx;i++)shade_vertex(lo+i,&vcache[i]);
#define V(i) (&vcache[(idx?(int)idx[i]:first+(i))-lo])
    switch(mode){case 4:for(int i=0;i+2<count;i+=3)triangle(V(i),V(i+1),V(i+2));break;case 5:for(int i=0;i+2<count;i++){if(i&1)triangle(V(i+1),V(i),V(i+2));else triangle(V(i),V(i+1),V(i+2));}break;case 6:for(int i=1;i+1<count;i++)triangle(V(0),V(i),V(i+1));break;
    case 1:for(int i=0;i+1<count;i+=2)line(V(i),V(i+1));break;case 3:for(int i=0;i+1<count;i++)line(V(i),V(i+1));break;case 2:for(int i=0;i<count;i++)line(V(i),V((i+1)%count));break;case 0:for(int i=0;i<count;i++)point(V(i));break;}
#undef V
}
void glDrawArrays(u32 mode,int first,int count){draw(mode,count,0,first);}
// ---- OpenGL ES 3: vertex array objects and instanced drawing
_Static_assert(MAXV<=16,"Vao holds 16 attributes");
static Vao*vao_get(u32 v){if(v>=256)return 0;if(!C->vao[v])C->vao[v]=kzalloc(sizeof(Vao));return C->vao[v];}
void glGenVertexArrays(int n,u32*o){for(int i=0;i<n;i++){o[i]=0;for(u32 v=1;v<256;v++)if(!C->vao[v]||!C->vao[v]->used){Vao*a=vao_get(v);memset(a,0,sizeof*a);a->used=1;o[i]=v;break;}}}
void glBindVertexArray(u32 v){if(v==C->curvao)return;Vao*a=vao_get(v);if(!a||(v&&!a->used)){seterr(0x502);return;}Vao*old=vao_get(C->curvao);memcpy(old->at,C->at,sizeof(Attr)*MAXV);old->ebuf=C->ebuf;memcpy(C->at,a->at,sizeof(Attr)*MAXV);C->ebuf=a->ebuf;C->curvao=v;}
void glDeleteVertexArrays(int n,const u32*v){for(int i=0;i<n;i++)if(v[i]&&v[i]<256&&C->vao[v[i]]){if(C->curvao==v[i])glBindVertexArray(0);C->vao[v[i]]->used=0;}}
int glIsVertexArray(u32 v){return v&&v<256&&C->vao[v]&&C->vao[v]->used;}
void glVertexAttribDivisor(u32 i,u32 d){if(i>=MAXV){seterr(0x501);return;}C->at[i].div=d;}
void glDrawArraysInstanced(u32 mode,int first,int count,int n){for(INST=0;INST<n;INST++)draw(mode,count,0,first);INST=0;}
void glInvalidateFramebuffer(u32 t,int n,const u32*a){(void)t;(void)n;(void)a;}
void glDrawElementsInstanced(u32 mode,int count,u32 type,const void*ind,int n){const u8*p=ind;if(C->ebuf){Buf*b=get_buf(C->ebuf,0);if(!b||!b->d)return;p=b->d+(uintptr_t)ind;}if(!p||count<=0)return;u32*ix=kmalloc((size_t)count*4);for(int i=0;i<count;i++)ix[i]=type==0x1401?p[i]:type==0x1403?((const u16*)p)[i]:((const u32*)p)[i];for(INST=0;INST<n;INST++)draw(mode,count,ix,0);INST=0;kfree(ix);}
void glDrawElements(u32 mode,int count,u32 type,const void*ind){glDrawElementsInstanced(mode,count,type,ind,1);}
// ---- reading pixels and asking about state
void glReadPixels(int x,int y,int w,int h,u32 fmt,u32 type,void*o){target();if(!C->tcol)return;u8*d=o;int bpp=fmt==0x1907?3:4;(void)type;int rowb=w*bpp,stride=(rowb+C->pack-1)/C->pack*C->pack;for(int j=0;j<h;j++)for(int i=0;i<w;i++){int sx=x+i,sy=y+j;u32 v=sx>=0&&sy>=0&&sx<C->tw&&sy<C->th?C->tcol[(size_t)sy*C->tw+sx]:0;u8*p=d+(size_t)j*stride+i*bpp;if(fmt==0x80E1){p[0]=v>>16;p[1]=v>>8;p[2]=v;p[3]=v>>24;}else{p[0]=v;p[1]=v>>8;p[2]=v>>16;if(bpp==4)p[3]=v>>24;}}}
static int geti(u32 p,int*o){switch(p){case 0xD33:o[0]=4096;return 1;case 0x8869:o[0]=MAXV;return 1;case 0x8872:case 0x8B4C:o[0]=16;return 1;case 0x8B4D:o[0]=32;return 1;case 0x8DFB:o[0]=256;return 1;case 0x8DFD:o[0]=224;return 1;case 0x8DFC:o[0]=15;return 1;case 0x84E8:o[0]=4096;return 1;case 0x851C:o[0]=2048;return 1;case 0xD3A:o[0]=o[1]=4096;return 2;
    case 0xBA2:o[0]=C->vx;o[1]=C->vy;o[2]=C->vw;o[3]=C->vh;return 4;case 0xC10:o[0]=C->sx;o[1]=C->sy;o[2]=C->sw;o[3]=C->sh_;return 4;case 0x8CA6:o[0]=C->fbuf;return 1;case 0x8CA7:o[0]=C->rbuf;return 1;case 0x8894:o[0]=C->abuf;return 1;case 0x8895:o[0]=C->ebuf;return 1;case 0x8069:o[0]=C->bound2d[C->unit];return 1;case 0x8514:o[0]=C->boundcube[C->unit];return 1;case 0x8B8D:o[0]=C->cur;return 1;case 0x84E0:o[0]=0x84C0+C->unit;return 1;
    case 0xD52:case 0xD53:case 0xD54:case 0xD55:o[0]=8;return 1;case 0xD56:o[0]=24;return 1;case 0xD57:o[0]=8;return 1;case 0xD50:o[0]=4;return 1;case 0x8B9A:o[0]=0x1908;return 1;case 0x8B9B:o[0]=0x1401;return 1;case 0x86A2:o[0]=1;return 1;case 0x86A3:o[0]=0x8D64;return 1;case 0x8DF9:o[0]=0;return 1;case 0x80A8:case 0x80A9:o[0]=0;return 1;case 0xCF5:o[0]=C->unpack;return 1;case 0xD05:o[0]=C->pack;return 1;
    case 0x846D:case 0x846E:o[0]=1;o[1]=p==0x846D?64:8;return 2;case 0xB74:o[0]=C->dfunc;return 1;case 0xB72:o[0]=C->dmask;return 1;case 0xBE2:o[0]=C->blend;return 1;case 0xB71:o[0]=C->depthtest;return 1;case 0x80C8:o[0]=C->bsrc;return 1;case 0x80C9:o[0]=C->bdst;return 1;case 0x80CA:o[0]=C->bdsta;return 1;case 0x80CB:o[0]=C->bsrca;return 1;case 0x8009:o[0]=C->beq;return 1;case 0x883D:o[0]=C->beqa;return 1;
    case 0xB45:o[0]=C->cullface;return 1;case 0xB46:o[0]=C->front;return 1;case 0xC23:for(int k=0;k<4;k++)o[k]=C->cmask>>k&1;return 4;case 0xB98:o[0]=C->swmask;return 1;case 0xB97:o[0]=C->sref;return 1;case 0xB92:o[0]=C->sfunc;return 1;case 0xB93:o[0]=C->smask;return 1;case 0xB91:o[0]=C->cs;return 1;case 0x8CDF:o[0]=1;return 1;}return 0;}
void glGetIntegerv(u32 p,int*o){if(geti(p,o))return;if(p==0xC22){for(int k=0;k<4;k++)o[k]=(int)(C->cc[k]*2147483647.0f);return;}if(p==0xB21){o[0]=(int)C->lw;return;}o[0]=0;}
void glGetFloatv(u32 p,float*o){int v[4]={0,0,0,0};int n=geti(p,v);if(n){for(int k=0;k<n;k++)o[k]=v[k];return;}if(p==0xC22){memcpy(o,C->cc,16);return;}if(p==0xB21){o[0]=C->lw;return;}if(p==0xB70){o[0]=C->dn;o[1]=C->df;return;}if(p==0xB73){o[0]=C->cd;return;}if(p==0x8005){memcpy(o,C->bc,16);return;}o[0]=0;}
void glGetBooleanv(u32 p,u8*o){int v[4]={0,0,0,0};int n=geti(p,v);if(!n){int*c=cap(p);v[0]=c?*c:0;n=1;}for(int k=0;k<n;k++)o[k]=v[k]!=0;}
const char*glGetString(u32 n){switch(n){case 0x1F00:return "TriOS";case 0x1F01:return "TriOS software renderer";case 0x1F02:return "OpenGL ES 2.0 TriOS";case 0x8B8C:return "OpenGL ES GLSL ES 1.00";case 0x1F03:return "GL_OES_rgb8_rgba8 GL_OES_depth24 GL_OES_packed_depth_stencil GL_OES_element_index_uint GL_OES_texture_npot GL_EXT_texture_format_BGRA8888 GL_OES_compressed_ETC1_RGB8_texture GL_EXT_blend_minmax";}return 0;}
