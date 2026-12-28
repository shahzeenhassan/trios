// TriOS's own AArch64 interpreter: the base instruction set, floating point and the common Advanced SIMD (NEON) instructions.
#include "arm64.h"
#define B(v,hi,lo) (((v)>>(lo))&(u32)((1ull<<((hi)-(lo)+1))-1))
#define BIT(v,n) (((v)>>(n))&1)
Host arm_hosts[1024];static int nhost=1;u32*arm_thunks;void(*arm_unknown)(Cpu*c,u32 ins);
void arm_init(void){if(arm_thunks)return;arm_thunks=kmalloc(1024*8+8);for(int i=0;i<1024;i++){arm_thunks[2*i]=0xD4400000u|((u32)i<<5);arm_thunks[2*i+1]=0xD65F03C0u;}}
int arm_host_add(Host h){arm_init();if(nhost>=1023)return 0;arm_hosts[nhost]=h;return nhost++;}
u64 arm_thunk(int i){arm_init();return (u64)(uintptr_t)&arm_thunks[2*i];}
static u32 retcode[2]={0xD4400000u|(ARM_RET_MAGIC<<5),0};
static inline u64 X(Cpu*c,int r){return r==31?0:c->x[r];}
static inline void SX(Cpu*c,int r,u64 v){if(r!=31)c->x[r]=v;}
static inline u64 msk(int w){return w>=64?~0ull:((1ull<<w)-1);}
static inline i64 sxt(u64 x,int bits){return bits>=64?(i64)x:(i64)(x<<(64-bits))>>(64-bits);}
static inline u64 rd8(u64 a){return *(u8*)(uintptr_t)a;}static inline u64 rd16(u64 a){return *(u16*)(uintptr_t)a;}static inline u64 rd32(u64 a){return *(u32*)(uintptr_t)a;}static inline u64 rd64(u64 a){return *(u64*)(uintptr_t)a;}
static inline u64 ld(u64 a,int sz){switch(sz){case 0:return rd8(a);case 1:return rd16(a);case 2:return rd32(a);default:return rd64(a);}}
static inline void st(u64 a,int sz,u64 v){switch(sz){case 0:*(u8*)(uintptr_t)a=v;break;case 1:*(u16*)(uintptr_t)a=v;break;case 2:*(u32*)(uintptr_t)a=v;break;default:*(u64*)(uintptr_t)a=v;}}
static int cond(Cpu*c,int cd){int r;switch(cd>>1){case 0:r=c->fz;break;case 1:r=c->fc;break;case 2:r=c->fn;break;case 3:r=c->fv;break;case 4:r=c->fc&&!c->fz;break;case 5:r=c->fn==c->fv;break;case 6:r=c->fn==c->fv&&!c->fz;break;default:return 1;}return (cd&1)?!r:r;}
static u64 addc(Cpu*c,u64 a,u64 b,int ci,int sf,int setf){u64 r;if(sf){u64 t=a+b;int c1=t<a;r=t+ci;int c2=r<t;if(setf){c->fn=r>>63;c->fz=r==0;c->fc=c1|c2;c->fv=((~(a^b))&(a^r))>>63;}}else{u32 x=a,y=b;u64 w=(u64)x+y+ci;u32 rr=w;if(setf){c->fn=rr>>31;c->fz=rr==0;c->fc=w>>32;c->fv=((~(x^y))&(x^rr))>>31;}r=rr;}return r;}
static void nzcv(Cpu*c,int f){c->fn=f>>3&1;c->fz=f>>2&1;c->fc=f>>1&1;c->fv=f&1;}
static u64 shiftr(u64 v,int type,int amt,int sf){int ds=sf?64:32;if(!sf)v&=0xFFFFFFFF;amt%=ds;if(!amt)return v;switch(type){case 0:v<<=amt;break;case 1:v>>=amt;break;case 2:v=sf?(u64)((i64)v>>amt):(u64)(u32)((i32)v>>amt);break;default:v=(v>>amt)|(v<<(ds-amt));}return sf?v:(v&0xFFFFFFFF);}
static u64 extreg(u64 v,int opt,int sh){switch(opt){case 0:v&=0xFF;break;case 1:v&=0xFFFF;break;case 2:v&=0xFFFFFFFF;break;case 4:v=sxt(v,8);break;case 5:v=sxt(v,16);break;case 6:v=sxt(v,32);break;}return v<<sh;}
static int bitmask(int n,int imms,int immr,int sf,u64*o){int x=(n<<6)|(~imms&0x3f),len=-1;for(int i=6;i>=0;i--)if(x>>i&1){len=i;break;}if(len<1)return 0;int size=1<<len,lv=size-1,s=imms&lv,r=immr&lv;if(s==lv)return 0;u64 w=msk(s+1),m=msk(size);if(r)w=((w>>r)|(w<<(size-r)))&m;for(int e=size;e<64;e*=2)w|=w<<e;*o=sf?w:(w&0xFFFFFFFF);return 1;}
static void mul128(u64 a,u64 b,u64*hi,u64*lo){u64 a0=(u32)a,a1=a>>32,b0=(u32)b,b1=b>>32;u64 p00=a0*b0,p01=a0*b1,p10=a1*b0,p11=a1*b1;u64 mid=(p00>>32)+(u32)p01+(u32)p10;*lo=(mid<<32)|(u32)p00;*hi=p11+(p01>>32)+(p10>>32)+(mid>>32);}
static int clz64(u64 v){if(!v)return 64;int n=0;while(!(v>>63)){v<<=1;n++;}return n;}
static u64 rbit(u64 v,int ds){u64 r=0;for(int i=0;i<ds;i++)if(v>>i&1)r|=1ull<<(ds-1-i);return r;}
static u64 bswap(u64 v,int bytes){u64 r=0;for(int i=0;i<bytes;i++)r|=((v>>(8*i))&0xFF)<<(8*(bytes-1-i));return r;}
// ---- floating point helpers
static float h2f(u16 h){u32 s=(h>>15)&1,e=(h>>10)&31,m=h&1023,r;if(e==0){if(!m)r=s<<31;else{e=127-15+1;while(!(m&1024)){m<<=1;e--;}m&=1023;r=(s<<31)|(e<<23)|(m<<13);}}else if(e==31)r=(s<<31)|(0xFF<<23)|(m<<13);else r=(s<<31)|((e+112)<<23)|(m<<13);float f;memcpy(&f,&r,4);return f;}
static u16 f2h(float f){u32 x;memcpy(&x,&f,4);u32 s=(x>>16)&0x8000;int e=((x>>23)&255)-127+15;u32 m=x&0x7FFFFF;if(((x>>23)&255)==255)return s|0x7C00|(m?0x200:0);if(e>=31)return s|0x7C00;if(e<=0){if(e<-10)return s;m|=0x800000;int sh=14-e;u32 hm=m>>sh,rem=m&((1u<<sh)-1),half=1u<<(sh-1);if(rem>half||(rem==half&&(hm&1)))hm++;return s|hm;}u32 hm=m>>13,rem=m&0x1FFF;u32 r=s|(e<<10)|hm;if(rem>0x1000||(rem==0x1000&&(hm&1)))r++;return r;}
static double fget(Cpu*c,int r,int t){if(t==0)return c->v[r].f[0];if(t==1)return c->v[r].g[0];return h2f(c->v[r].h[0]);}
static void fset(Cpu*c,int r,int t,double d){Vr*v=&c->v[r];v->d[0]=v->d[1]=0;if(t==0)v->f[0]=(float)d;else if(t==1)v->g[0]=d;else v->h[0]=f2h((float)d);}
static int isnan_(double d){return d!=d;}
static double ftrunc(double d){if(isnan_(d)||d>=4503599627370496.0||d<=-4503599627370496.0)return d;double t=(double)(i64)d;if(t==0&&d<0)return -0.0;return t;}
static double ffloor(double d){double t=ftrunc(d);return t>d?t-1:t;}
static double fceil(double d){double t=ftrunc(d);double r=t<d?t+1:t;if(r==0&&d<0)return -0.0;return r;}
static double fround(double d,int mode){switch(mode){case 0:{double f=ffloor(d),df=d-f;double r=df>0.5?f+1:df<0.5?f:(ftrunc(f/2)*2==f?f:f+1);if(r==0&&d<0)return -0.0;return r;}case 1:return fceil(d);case 2:return ffloor(d);case 3:return ftrunc(d);default:{double r=d<0?-ffloor(-d+0.5):ffloor(d+0.5);if(ftrunc(d)==d)return d;if(r==0&&d<0)return -0.0;return r;}}}
static u64 fcvti(double d,int mode,int sf,int uns){if(isnan_(d))return 0;d=fround(d,mode);if(uns){double mx=sf?18446744073709551615.0:4294967295.0;if(d<=0)return 0;if(d>=mx)return sf?~0ull:0xFFFFFFFF;return d>=9223372036854775808.0?(u64)(i64)(d-9223372036854775808.0)+0x8000000000000000ull:(u64)(i64)d;}
    if(sf){if(d>=9223372036854775807.0)return 0x7FFFFFFFFFFFFFFFull;if(d<=-9223372036854775808.0)return 0x8000000000000000ull;return (u64)(i64)d;}if(d>=2147483647.0)return 0x7FFFFFFF;if(d<=-2147483648.0)return 0x80000000;return (u32)(i32)d;}
static double fmaxmin(double a,double b,int mx,int nm){if(nm){if(isnan_(a)&&!isnan_(b))return b;if(isnan_(b)&&!isnan_(a))return a;}if(isnan_(a)||isnan_(b))return a+b;if(a==0&&b==0){double na=1/a;return mx?(na>0?a:b):(na<0?a:b);}return mx?(a>b?a:b):(a<b?a:b);}
static void fcmp(Cpu*c,double a,double b){if(isnan_(a)||isnan_(b))nzcv(c,3);else if(a==b)nzcv(c,6);else if(a<b)nzcv(c,8);else nzcv(c,2);}
static double fimm8(int imm,int t){int s=imm>>7,e=(imm>>4)&7,f=imm&15;double m=1+f/16.0;int ex=(e&4)?e-7:e+1;double r=m;for(;ex>0;ex--)r*=2;for(;ex<0;ex++)r/=2;(void)t;return s?-r:r;}
static double ffrom(u64 bits,int t){if(t==0){float f;u32 x=bits;memcpy(&f,&x,4);return f;}if(t==1){double d;memcpy(&d,&bits,8);return d;}return h2f(bits);}
static u64 fbits(double d,int t){if(t==0){float f=d;u32 x;memcpy(&x,&f,4);return x;}if(t==1){u64 x;memcpy(&x,&d,8);return x;}return f2h((float)d);}
static double frecpe(double x){return 1/x;}static double frsqrte(double x){double r=x;if(x<=0)return x==0?1/x:0.0/0.0;double y=1;for(int i=0;i<40;i++)y=0.5*(y+r/y);return 1/y;}
// ---- vector element helpers (sz: 0 byte .. 3 doubleword)
static inline u64 ge(const Vr*v,int sz,int i){switch(sz){case 0:return v->b[i];case 1:return v->h[i];case 2:return v->s[i];default:return v->d[i];}}
static inline void se(Vr*v,int sz,int i,u64 x){switch(sz){case 0:v->b[i]=x;break;case 1:v->h[i]=x;break;case 2:v->s[i]=x;break;default:v->d[i]=x;}}
static inline double gf(const Vr*v,int sz,int i){return sz==3?v->g[i]:sz==2?v->f[i]:h2f(v->h[i]);}
static inline void sf_(Vr*v,int sz,int i,double d){if(sz==3)v->g[i]=d;else if(sz==2)v->f[i]=(float)d;else v->h[i]=f2h((float)d);}
static void vdone(Cpu*c,int r,Vr*t,int q){if(!q)t->d[1]=0;c->v[r]=*t;}
static u64 sat_s(i64 v,int bits,u32*qc){i64 mx=bits>=64?0x7FFFFFFFFFFFFFFFll:(1ll<<(bits-1))-1,mn=-mx-1;if(v>mx){*qc=1;return mx;}if(v<mn){*qc=1;return (u64)mn;}return (u64)v;}
static u64 sat_u(i64 v,int bits,u32*qc){u64 mx=msk(bits);if(v<0){*qc=1;return 0;}if((u64)v>mx){*qc=1;return mx;}return v;}
static void unk(Cpu*c,u32 i){if(arm_unknown)arm_unknown(c,i);}
static u64 addr_ldst(Cpu*c,int rn){return c->x[rn];}
// ---- Advanced SIMD and floating point
static void simd_ldst(Cpu*c,u32 i){int q=BIT(i,30),L=BIT(i,22),post=BIT(i,23),rm=B(i,20,16),op=B(i,15,12),sz=B(i,11,10),rn=B(i,9,5),rt=B(i,4,0);u64 a=addr_ldst(c,rn),a0=a;int esz=1<<sz,ne=(q?16:8)/esz;
    if(!BIT(i,24)){int rpt,sel;switch(op){case 0:rpt=1;sel=4;break;case 2:rpt=4;sel=1;break;case 4:rpt=1;sel=3;break;case 6:rpt=3;sel=1;break;case 7:rpt=1;sel=1;break;case 8:rpt=1;sel=2;break;case 10:rpt=2;sel=1;break;default:unk(c,i);return;}
        if(sz==3&&!q&&sel>1){} for(int r=0;r<rpt;r++)for(int e=0;e<ne;e++)for(int s=0;s<sel;s++){int t=(rt+r+s)&31;if(L){if(e==0&&s==0&&sel==1){}u64 v=ld(a,sz);se(&c->v[t],sz,e,v);}else st(a,sz,ge(&c->v[t],sz,e));a+=esz;}
        if(L)for(int r=0;r<rpt*sel;r++)if(!q)c->v[(rt+r)&31].d[1]=0;}
    else{int S=BIT(i,12),R=BIT(i,21),opc=B(i,15,13),sel=((opc&1)<<1|R)+1,scale=opc>>1,idx;
        if(scale==3){int e=sz;esz=1<<e;for(int s=0;s<sel;s++){int t=(rt+s)&31;u64 v=ld(a,e);Vr w;memset(&w,0,sizeof w);for(int k=0;k<(q?16:8)/esz;k++)se(&w,e,k,v);c->v[t]=w;a+=esz;}sz=e;}
        else{int e=scale;if(e==1&&(sz&1))return unk(c,i);if(e==2){if(sz&1){e=3;idx=q;}else idx=(q<<2)|(S<<1)|(sz>>1);}else if(e==1)idx=(q<<3)|(S<<2)|sz;else idx=(q<<3)|(S<<2)|sz;if(e==0)idx=(q<<3)|(S<<2)|sz;esz=1<<e;
            for(int s=0;s<sel;s++){int t=(rt+s)&31;if(L)se(&c->v[t],e,idx,ld(a,e));else st(a,e,ge(&c->v[t],e,idx));a+=esz;}}}
    if(post){if(rm==31)c->x[rn]=a;else c->x[rn]=a0+X(c,rm);}}
static void fp_dp(Cpu*c,u32 i);
static void simd(Cpu*c,u32 i);
// ---- the instruction loop
static void exec(Cpu*c,u32 i);
Cpu*arm_cur;
u64 arm_call(Cpu*c,u64 addr,int n,const u64*args){Cpu*keep_cur=arm_cur;arm_cur=c;u64 keep_lr=c->x[30],keep_pc=c->pc;for(int k=0;k<n&&k<8;k++)c->x[k]=args[k];c->x[30]=(u64)(uintptr_t)retcode;c->pc=addr;c->depth++;
    for(;;){u64 pc=c->pc;u32 ins=*(u32*)(uintptr_t)pc;if((ins&0xFFE0001F)==0xD4400000){int k=B(ins,20,5);if(k==ARM_RET_MAGIC&&pc==(u64)(uintptr_t)retcode)break;c->pc=pc+4;if(k<1024&&arm_hosts[k])arm_hosts[k](c);else unk(c,ins);c->steps++;continue;}c->pc=pc+4;exec(c,ins);c->steps++;}
    c->depth--;c->x[30]=keep_lr;c->pc=keep_pc;arm_cur=keep_cur;return c->x[0];}
static void exec(Cpu*c,u32 i){u32 op0=B(i,28,25);u64 pc=c->pc-4;
    if((op0&0xE)==0x8){// data processing, immediate
        int sf=BIT(i,31),rd=B(i,4,0),rn=B(i,9,5);switch(B(i,25,23)){
        case 0:case 1:{i64 imm=sxt((B(i,23,5)<<2)|B(i,30,29),21);if(BIT(i,31))SX(c,rd,(pc&~0xFFFull)+(imm<<12));else SX(c,rd,pc+imm);return;}
        case 2:{u64 imm=B(i,21,10);if(BIT(i,22))imm<<=12;int sub=BIT(i,30),S=BIT(i,29);u64 a=c->x[rn];if(!sf)a&=0xFFFFFFFF;u64 r=sub?addc(c,a,~imm,1,sf,S):addc(c,a,imm,0,sf,S);if(S)SX(c,rd,r);else c->x[rd]=r;return;}
        case 4:{u64 imm;if(!bitmask(BIT(i,22),B(i,15,10),B(i,21,16),sf,&imm))return unk(c,i);u64 a=X(c,rn),r;switch(B(i,30,29)){case 0:r=a&imm;break;case 1:r=a|imm;break;case 2:r=a^imm;break;default:r=a&imm;}if(!sf)r&=0xFFFFFFFF;if(B(i,30,29)==3){c->fn=sf?r>>63:r>>31&1;c->fz=r==0;c->fc=c->fv=0;SX(c,rd,r);}else c->x[rd]=r;return;}
        case 5:{int hw=B(i,22,21);u64 imm=(u64)B(i,20,5)<<(16*hw),r;switch(B(i,30,29)){case 0:r=~imm;break;case 2:r=imm;break;case 3:r=(X(c,rd)&~(0xFFFFull<<(16*hw)))|imm;break;default:return unk(c,i);}if(!sf)r&=0xFFFFFFFF;SX(c,rd,r);return;}
        case 6:{int opc=B(i,30,29),immr=B(i,21,16),imms=B(i,15,10),ds=sf?64:32;u64 src=X(c,rn)&msk(ds),dst=X(c,rd),r;
            if(imms>=immr){int w=imms-immr+1;u64 f=(src>>immr)&msk(w);if(opc==0){r=(u64)sxt(f,w);}else if(opc==1)r=(dst&~msk(w))|f;else r=f;}
            else{int w=imms+1,pos=ds-immr;u64 f=src&msk(w);if(opc==0)r=(u64)sxt(f,w)<<pos;else if(opc==1)r=(dst&~(msk(w)<<pos))|(f<<pos);else r=f<<pos;}SX(c,rd,r&msk(ds));return;}
        case 7:{int rm=B(i,20,16),lsb=B(i,15,10),ds=sf?64:32;u64 hi=X(c,rn)&msk(ds),lo=X(c,rm)&msk(ds),r=lsb?((lo>>lsb)|(hi<<(ds-lsb))):lo;SX(c,rd,r&msk(ds));return;}
        default:return unk(c,i);}}
    if((op0&0xE)==0xA){// branches, exceptions, system
        if(B(i,30,26)==5){i64 off=sxt(B(i,25,0),26)*4;if(BIT(i,31))c->x[30]=pc+4;c->pc=pc+off;return;}
        if(B(i,31,25)==0x2A){if(cond(c,B(i,3,0)))c->pc=pc+sxt(B(i,23,5),19)*4;return;}
        if(B(i,30,25)==0x1A){int sf=BIT(i,31);u64 v=X(c,B(i,4,0));if(!sf)v&=0xFFFFFFFF;if((v==0)!=BIT(i,24))c->pc=pc+sxt(B(i,23,5),19)*4;return;}
        if(B(i,30,25)==0x1B){int b=(BIT(i,31)<<5)|B(i,23,19);if(((X(c,B(i,4,0))>>b)&1)==BIT(i,24))c->pc=pc+sxt(B(i,18,5),14)*4;return;}
        if(B(i,31,25)==0x6B){int opc=B(i,24,21);u64 t=X(c,B(i,9,5));if(opc==0)c->pc=t;else if(opc==1){c->x[30]=pc+4;c->pc=t;}else if(opc==2)c->pc=t;else if(opc==8||opc==9){if(opc==9)c->x[30]=pc+4;c->pc=t;}else if((i&0xFFFFFBFF)==0xD65F0BFF)c->pc=c->x[30];else unk(c,i);return;}
        if(B(i,31,24)==0xD4){unk(c,i);return;}
        if(B(i,31,22)==0x354){// system
            if((i&0xFFFFF01F)==0xD503201F)return; // hints: NOP, YIELD, PAC, BTI
            if((i&0xFFFFF01F)==0xD503301F)return; // barriers, CLREX
            int L=BIT(i,21),sysreg=B(i,20,5),rt=B(i,4,0);if(B(i,20,19)<2){if((i&0xFFF8F01F)==0xD500401F)return;return unk(c,i);}
            if(L){u64 v;switch(sysreg){case 0xDE82:v=c->tpidr;break;case 0xDA10:v=((u64)c->fn<<31)|((u64)c->fz<<30)|((u64)c->fc<<29)|((u64)c->fv<<28);break;case 0xDA20:v=c->fpcr;break;case 0xDA21:v=c->fpsr;break;case 0xDF02:case 0xDF01:v=c->steps*16;break;case 0xDF00:v=62500000;break;case 0xC000:v=0x410FD083;break;case 0xD807:v=0x4;break;case 0xD801:v=0x8444C004;break;default:v=0;}SX(c,rt,v);}
            else{u64 v=X(c,rt);switch(sysreg){case 0xDE82:c->tpidr=v;break;case 0xDA10:nzcv(c,(v>>28)&15);break;case 0xDA20:c->fpcr=v;break;case 0xDA21:c->fpsr=v;break;}}return;}
        return unk(c,i);}
    if((op0&5)==4){// loads and stores
        int sz=B(i,31,30),V=BIT(i,26),rt=B(i,4,0),rn=B(i,9,5);
        if(B(i,29,24)==0x08||(B(i,29,24)==0x08&&V==0)){// exclusive and ordered
            int o2=BIT(i,23),L=BIT(i,22),o1=BIT(i,21),rs=B(i,20,16),rt2=B(i,14,10);u64 a=c->x[rn];
            if(o2&&o1){// CAS family
                int e=sz;u64 cmp=X(c,rs)&msk(8<<e),cur=ld(a,e);if(cur==cmp)st(a,e,X(c,rt));SX(c,rs,cur);return;}
            if(!o2&&o1&&BIT(i,31)==0&&0){}
            if(o2){if(L)SX(c,rt,ld(a,sz));else st(a,sz,X(c,rt));return;}
            if(o1){// pair
                int e=sz==3?3:2;if(L){SX(c,rt,ld(a,e));SX(c,rt2,ld(a+(1<<e),e));c->exaddr=a;c->exval=ld(a,e);c->exsize=e+8;}else{int ok=c->exaddr==a&&c->exsize==e+8&&ld(a,e)==c->exval;if(ok){st(a,e,X(c,rt));st(a+(1<<e),e,X(c,rt2));}SX(c,rs,!ok);c->exaddr=1;}return;}
            if(L){u64 v=ld(a,sz);SX(c,rt,v);c->exaddr=a;c->exval=v;c->exsize=sz;}else{int ok=c->exaddr==a&&c->exsize==sz&&ld(a,sz)==c->exval;if(ok)st(a,sz,X(c,rt));SX(c,rs,!ok);c->exaddr=1;}return;}
        if(B(i,29,27)==3&&B(i,25,24)==0){// literal
            u64 a=pc+sxt(B(i,23,5),19)*4;int opc=sz;if(V){int e=opc==0?2:opc==1?3:4;Vr w;memset(&w,0,sizeof w);if(e==4){w.d[0]=rd64(a);w.d[1]=rd64(a+8);}else if(e==3)w.d[0]=rd64(a);else w.s[0]=rd32(a);c->v[rt]=w;}else if(opc==0)SX(c,rt,rd32(a));else if(opc==1)SX(c,rt,rd64(a));else if(opc==2)SX(c,rt,(u64)sxt(rd32(a),32));return;}
        if(B(i,29,27)==5){// pair
            int opc=sz,L=BIT(i,22),mode=B(i,24,23),rt2=B(i,14,10);int e=V?(opc==0?2:opc==1?3:4):(opc&2?3:2);i64 off=sxt(B(i,21,15),7)<<e;u64 a=c->x[rn];if(mode!=1)a+=off;
            if(V){int bytes=1<<e;for(int k=0;k<2;k++){int r=k?rt2:rt;u64 ad=a+(u64)k*bytes;if(L){Vr w;memset(&w,0,sizeof w);if(e==4){w.d[0]=rd64(ad);w.d[1]=rd64(ad+8);}else if(e==3)w.d[0]=rd64(ad);else w.s[0]=rd32(ad);c->v[r]=w;}else{if(e==4){st(ad,3,c->v[r].d[0]);st(ad+8,3,c->v[r].d[1]);}else st(ad,e,c->v[r].d[0]);}}}
            else{int bytes=1<<e;if(L){u64 v1=ld(a,e),v2=ld(a+bytes,e);if(opc==1){v1=(u64)sxt(v1,32);v2=(u64)sxt(v2,32);}SX(c,rt,v1);SX(c,rt2,v2);}else{st(a,e,X(c,rt));st(a+bytes,e,X(c,rt2));}}
            if(mode==1)c->x[rn]=a+off;else if(mode==3)c->x[rn]=a;return;}
        if(B(i,29,27)==7){// single register
            int opc=B(i,23,22);u64 a;int wb=0;u64 wbv=0;
            if(BIT(i,24)){int sc=V&&(opc&2)?4:sz;a=c->x[rn]+((u64)B(i,21,10)<<sc);}
            else if(!BIT(i,21)){i64 imm=sxt(B(i,20,12),9);int m=B(i,11,10);if(m==1){a=c->x[rn];wb=1;wbv=a+imm;}else if(m==3){a=c->x[rn]+imm;wb=1;wbv=a;}else a=c->x[rn]+imm;}
            else if(B(i,11,10)==2){int sc=V&&(opc&2)?4:sz;a=c->x[rn]+extreg(X(c,B(i,20,16)),B(i,15,13),BIT(i,12)?sc:0);}
            else if(B(i,11,10)==0&&!V){// atomic memory operations
                int rs=B(i,20,16),o3=BIT(i,15),o=B(i,14,12);u64 ad=c->x[rn],old=ld(ad,sz),s=X(c,rs)&msk(8<<sz),nv;int bits=8<<sz;if(o3){if(o==0){st(ad,sz,s);SX(c,rt,old);return;}if(o==4){SX(c,rt,old);return;}return unk(c,i);}
                switch(o){case 0:nv=old+s;break;case 1:nv=old&~s;break;case 2:nv=old^s;break;case 3:nv=old|s;break;case 4:nv=sxt(old,bits)>sxt(s,bits)?old:s;break;case 5:nv=sxt(old,bits)<sxt(s,bits)?old:s;break;case 6:nv=old>s?old:s;break;default:nv=old<s?old:s;}st(ad,sz,nv);SX(c,rt,old);return;}
            else return unk(c,i);
            if(V){int e=(opc&2)?4:sz;if(opc&1){Vr w;memset(&w,0,sizeof w);if(e==4){w.d[0]=rd64(a);w.d[1]=rd64(a+8);}else w.d[0]=ld(a,e);c->v[rt]=w;}else{if(e==4){st(a,3,c->v[rt].d[0]);st(a+8,3,c->v[rt].d[1]);}else st(a,e,c->v[rt].d[0]);}}
            else{if(opc==0)st(a,sz,X(c,rt));else if(opc==1)SX(c,rt,ld(a,sz));else if(opc==2){if(sz==3){}else SX(c,rt,(u64)sxt(ld(a,sz),8<<sz));}else{if(sz>=2){if(sz==2)return unk(c,i);}else SX(c,rt,(u64)(u32)sxt(ld(a,sz),8<<sz));}}
            if(wb)c->x[rn]=wbv;return;}
        if(B(i,31,31)==0&&B(i,29,23)>=0x18&&B(i,29,23)<=0x1B&&V){simd_ldst(c,i);return;}
        return unk(c,i);}
    if((op0&7)==5){// data processing, register
        int sf=BIT(i,31),rd=B(i,4,0),rn=B(i,9,5),rm=B(i,20,16),ds=sf?64:32;
        if(!BIT(i,28)){if(!BIT(i,24)){// logical shifted register
                u64 b=shiftr(X(c,rm),B(i,23,22),B(i,15,10),sf);if(BIT(i,21))b=~b;u64 a=X(c,rn),r;int opc=B(i,30,29);r=opc==0||opc==3?a&b:opc==1?a|b:a^b;r&=msk(ds);if(opc==3){c->fn=r>>(ds-1)&1;c->fz=r==0;c->fc=c->fv=0;}SX(c,rd,r);return;}
            int sub=BIT(i,30),S=BIT(i,29);u64 a,b;if(!BIT(i,21)){a=X(c,rn);b=shiftr(X(c,rm),B(i,23,22),B(i,15,10),sf);}else{a=c->x[rn];b=extreg(X(c,rm),B(i,15,13),B(i,12,10));}if(!sf){a&=0xFFFFFFFF;b&=0xFFFFFFFF;}
            u64 r=sub?addc(c,a,~b,1,sf,S):addc(c,a,b,0,sf,S);if(BIT(i,21)&&!S)c->x[rd]=r;else SX(c,rd,r);return;}
        switch(B(i,24,21)){
        case 0:{int sub=BIT(i,30),S=BIT(i,29);u64 a=X(c,rn),b=X(c,rm);if(!sf){a&=0xFFFFFFFF;b&=0xFFFFFFFF;}SX(c,rd,addc(c,a,sub?~b:b,c->fc,sf,S));return;}
        case 2:{u64 a=X(c,rn),b=BIT(i,11)?(u64)rm:X(c,rm);if(!sf){a&=0xFFFFFFFF;b&=0xFFFFFFFF;}if(cond(c,B(i,15,12)))addc(c,a,BIT(i,30)?~b:b,BIT(i,30),sf,1);else nzcv(c,B(i,3,0));return;}
        case 4:{u64 r;if(cond(c,B(i,15,12)))r=X(c,rn);else{r=X(c,rm);int o=(BIT(i,30)<<1)|BIT(i,10);if(o==1)r++;else if(o==2)r=~r;else if(o==3)r=-r;}SX(c,rd,r&msk(ds));return;}
        case 6:if(BIT(i,30)){// one source
                u64 a=X(c,rn)&msk(ds),r;switch(B(i,15,10)){case 0:r=rbit(a,ds);break;case 1:{r=0;for(int k=0;k<ds;k+=16)r|=bswap((a>>k)&0xFFFF,2)<<k;break;}case 2:r=sf?((bswap(a&0xFFFFFFFF,4))|(bswap(a>>32,4)<<32)):bswap(a,4);break;case 3:r=bswap(a,8);break;case 4:r=clz64(a)-(64-ds);break;case 5:{u64 s=sf?a:(u64)sxt(a,32);u64 t=s^(s<<1);r=(clz64(sf?t:(t<<32)|0xFFFFFFFF))-0;if(!sf)r=clz64(((a^(a<<1))&0xFFFFFFFF)<<32|0x80000000)>31?31:clz64(((a^(a<<1))&0xFFFFFFFF)<<32);r=sf?(clz64(a^(a<<1)|1)):r;break;}default:if(B(i,15,10)>=8)return;return unk(c,i);}SX(c,rd,r&msk(ds));return;}
            else{u64 a=X(c,rn)&msk(ds),b=X(c,rm)&msk(ds),r;switch(B(i,15,10)){case 2:r=b?a/b:0;break;case 3:{i64 x=sxt(a,ds),y=sxt(b,ds);r=y==0?0:(y==-1?(u64)-x:(u64)(x/y));break;}case 8:r=shiftr(a,0,b&(ds-1),sf);break;case 9:r=shiftr(a,1,b&(ds-1),sf);break;case 10:r=shiftr(a,2,b&(ds-1),sf);break;case 11:r=shiftr(a,3,b&(ds-1),sf);break;default:if(B(i,15,12)==4){r=0;break;}return unk(c,i);}SX(c,rd,r&msk(ds));return;}
        default:if(BIT(i,24)){// three source
                int op31=B(i,23,21),o0=BIT(i,15),ra=B(i,14,10);u64 a=X(c,rn),b=X(c,rm),acc=X(c,ra),r;
                if(op31==0){r=o0?acc-a*b:acc+a*b;r&=msk(ds);}else if(op31==1){i64 p=(i64)(i32)a*(i64)(i32)b;r=o0?acc-p:acc+p;}else if(op31==5){u64 p=(u64)(u32)a*(u32)b;r=o0?acc-p:acc+p;}
                else if(op31==2||op31==6){u64 hi,lo;if(op31==6)mul128(a,b,&hi,&lo);else{u64 ua=(i64)a<0?-a:a,ub=(i64)b<0?-b:b;mul128(ua,ub,&hi,&lo);if(((i64)a<0)!=((i64)b<0)){hi=~hi;lo=~lo;if(++lo==0)hi++;}}r=hi;}else return unk(c,i);SX(c,rd,r);return;}
            return unk(c,i);}}
    if((op0&7)==7){if(B(i,28,24)==0x1E&&BIT(i,30)==0||B(i,28,24)==0x1F&&BIT(i,30)==0){fp_dp(c,i);return;}simd(c,i);return;}
    unk(c,i);}
// ---- scalar floating point
static void fp_dp(Cpu*c,u32 i){int t=B(i,23,22),rd=B(i,4,0),rn=B(i,9,5),rm=B(i,20,16);if(t==2)return unk(c,i);
    if(BIT(i,24)){double a=fget(c,rn,t),b=fget(c,rm,t),acc=fget(c,B(i,14,10),t),r;int o=(BIT(i,21)<<1)|BIT(i,15);if(t==0){float fa=a,fb=b,fc=acc;r=o==0?(double)fa*fb+fc:o==1?fc-(double)fa*fb:o==2?-(double)fc-(double)fa*fb:(double)fa*fb-fc;}else r=o==0?a*b+acc:o==1?acc-a*b:o==2?-acc-a*b:a*b-acc;fset(c,rd,t,r);return;}
    if(!BIT(i,21)){// fixed point conversion
        int sf=BIT(i,31),sc=64-B(i,15,10),rm2=B(i,20,19),opc=B(i,18,16);double p=1;for(int k=0;k<sc;k++)p*=2;if(rm2==0&&(opc&6)==2){u64 v=X(c,rn);double d=opc==2?(double)(sf?(i64)v:(i64)(i32)v):(double)(sf?v:(u32)v);if(opc==3&&sf&&(i64)v<0)d=(double)(v>>1)*2+(v&1);fset(c,rd,t,d/p);return;}if(rm2==3&&(opc&6)==0){SX(c,rd,fcvti(fget(c,rn,t)*p,3,sf,opc&1));return;}return unk(c,i);}
    int k=B(i,15,10);
    if(k==0){int sf=BIT(i,31),rmode=B(i,20,19),opc=B(i,18,16);
        if(opc==6||opc==7){// FMOV between general and FP registers
            if(rmode==1){if(opc==6)SX(c,rd,c->v[rn].d[1]);else c->v[rd].d[1]=X(c,rn);return;}if(opc==6){u64 v=t==1?c->v[rn].d[0]:t==0?c->v[rn].s[0]:c->v[rn].h[0];SX(c,rd,v);}else{Vr w;memset(&w,0,sizeof w);u64 v=X(c,rn);if(t==1)w.d[0]=v;else if(t==0)w.s[0]=v;else w.h[0]=v;c->v[rd]=w;}return;}
        if(opc==2||opc==3){u64 v=X(c,rn);double d;if(opc==2)d=sf?(double)(i64)v:(double)(i32)v;else{if(!sf)v&=0xFFFFFFFF;d=(i64)v<0?(double)(v>>1)*2+(double)(v&1):(double)(i64)v;}if(t==0&&opc==2&&sf){fset(c,rd,t,(float)(i64)v);return;}fset(c,rd,t,d);return;}
        int mode=opc>=4?4:rmode==0?0:rmode==1?1:rmode==2?2:3;if((opc&6)==4)mode=4;SX(c,rd,fcvti(fget(c,rn,t),mode,sf,opc&1));return;}
    if((k&3)==2){double a=fget(c,rn,t),b=fget(c,rm,t),r;switch(B(i,15,12)){case 0:r=a*b;break;case 1:r=a/b;break;case 2:r=a+b;break;case 3:r=a-b;break;case 4:r=fmaxmin(a,b,1,0);break;case 5:r=fmaxmin(a,b,0,0);break;case 6:r=fmaxmin(a,b,1,1);break;case 7:r=fmaxmin(a,b,0,1);break;case 8:r=-(a*b);break;default:return unk(c,i);}fset(c,rd,t,r);return;}
    if((k&3)==3){fset(c,rd,t,fget(c,cond(c,B(i,15,12))?rn:rm,t));return;}
    if((k&3)==1){if(cond(c,B(i,15,12)))fcmp(c,fget(c,rn,t),fget(c,rm,t));else nzcv(c,B(i,3,0));return;}
    if((k&7)==4){fset(c,rd,t,fimm8(B(i,20,13),t));return;}
    if((k&15)==8){double a=fget(c,rn,t),b=BIT(i,3)?0:fget(c,rm,t);fcmp(c,a,b);return;}
    if((k&31)==16){double a=fget(c,rn,t),r;int opc=B(i,20,15);switch(opc){case 0:c->v[rd].d[0]=t==1?c->v[rn].d[0]:t==0?c->v[rn].s[0]:c->v[rn].h[0];c->v[rd].d[1]=0;return;case 1:r=a<0||(a==0&&1/a<0)?-a:a;if(isnan_(a))r=a;{u64 b=fbits(a,t);b&=t==1?0x7FFFFFFFFFFFFFFFull:t==0?0x7FFFFFFF:0x7FFF;fset(c,rd,t,ffrom(b,t));}return;case 2:{u64 b=fbits(a,t);b^=t==1?0x8000000000000000ull:t==0?0x80000000:0x8000;Vr w;memset(&w,0,sizeof w);if(t==1)w.d[0]=b;else if(t==0)w.s[0]=b;else w.h[0]=b;c->v[rd]=w;}return;
        case 3:{double x=a;if(x<0){r=0.0/0.0;}else{double y=x>1?x:1;for(int k2=0;k2<200;k2++){double ny=0.5*(y+x/y);if(ny==y)break;y=ny;}r=x==0?x:y;}if(t==0){float f=(float)r;double fr=f;double lo=fr*fr;if(lo>x){float g=f;u32 bb;memcpy(&bb,&g,4);bb--;memcpy(&g,&bb,4);if((double)g*g>=x||x-(double)g*g<lo-x)f=g;}r=f;}fset(c,rd,t,r);return;}
        case 4:case 5:case 7:fset(c,rd,opc&3,a);return;
        case 8:case 9:case 10:case 11:case 12:fset(c,rd,t,fround(a,opc-8));return;case 14:case 15:fset(c,rd,t,fround(a,0));return;default:return unk(c,i);}}
    unk(c,i);}
// ---- Advanced SIMD
static double fop(int o,double a,double b){switch(o){case 0:return a+b;case 1:return a-b;case 2:return a*b;case 3:return a/b;case 4:return fmaxmin(a,b,1,0);case 5:return fmaxmin(a,b,0,0);case 6:return fmaxmin(a,b,1,1);case 7:return fmaxmin(a,b,0,1);case 8:{double d=a-b;return d<0?-d:d;}}return 0;}
static u64 expand_imm(int op,int cmode,u64 imm8){u64 r=0;switch(cmode>>1){case 0:r=imm8;r|=r<<32;break;case 1:r=imm8<<8;r|=r<<32;break;case 2:r=imm8<<16;r|=r<<32;break;case 3:r=imm8<<24;r|=r<<32;break;case 4:r=imm8;r|=r<<16;r|=r<<32;break;case 5:r=imm8<<8;r|=r<<16;r|=r<<32;break;case 6:if(cmode&1)r=(imm8<<16)|0xFFFF;else r=(imm8<<8)|0xFF;r|=r<<32;break;default:if(!(cmode&1)&&!op){r=imm8*0x0101010101010101ull;}else if(!(cmode&1)&&op){for(int k=0;k<8;k++)if(imm8>>k&1)r|=0xFFull<<(8*k);}else if(!op){u32 a=((imm8&0x80)<<24)|((imm8&0x40)?0x3E000000:0x40000000)|((imm8&0x3F)<<19);r=a|((u64)a<<32);}else{r=((imm8&0x80)<<56)|((imm8&0x40)?0x3FC0000000000000ull:0x4000000000000000ull)|((imm8&0x3F)<<48);}}return r;}
static void simd(Cpu*c,u32 i){int q=BIT(i,30),U=BIT(i,29),sz=B(i,23,22),rm=B(i,20,16),rn=B(i,9,5),rd=B(i,4,0);int scalar=BIT(i,28);Vr*a=&c->v[rn],*b=&c->v[rm],*d=&c->v[rd];Vr t;memset(&t,0,sizeof t);u32 qc=0;
    int bytes=scalar?0:(q?16:8);
    // copy: DUP, INS, UMOV, SMOV
    if(B(i,28,24)==0x0E&&!BIT(i,21)&&BIT(i,10)&&B(i,23,21)==0&&!BIT(i,15)&&0){}
    if((i&0x9FE08400)==0x0E000400){int imm5=B(i,20,16),imm4=B(i,14,11),op=BIT(i,29),e=0;while(e<4&&!(imm5>>e&1))e++;if(e>3)return unk(c,i);int idx=imm5>>(e+1),n=(q?16:8)>>e;
        if(op){int src=imm4>>e;t=*d;se(&t,e,idx,ge(a,e,src));c->v[rd]=t;return;}
        switch(imm4){case 0:{u64 v=ge(a,e,idx);for(int k=0;k<n;k++)se(&t,e,k,v);vdone(c,rd,&t,q);return;}case 1:{u64 v=X(c,rn);for(int k=0;k<n;k++)se(&t,e,k,v);vdone(c,rd,&t,q);return;}case 3:se(d,e,idx,X(c,rn));return;case 5:SX(c,rd,q?(u64)sxt(ge(a,e,idx),8<<e):(u64)(u32)sxt(ge(a,e,idx),8<<e));return;case 7:SX(c,rd,ge(a,e,idx));return;}return unk(c,i);}
    if((i&0xDFE08400)==0x5E000400){int imm5=B(i,20,16),e=0;while(e<4&&!(imm5>>e&1))e++;se(&t,e,0,ge(a,e,imm5>>(e+1)));c->v[rd]=t;return;}// scalar DUP
    // modified immediate
    if((i&0x9FF80400)==0x0F000400){int op=BIT(i,29),cmode=B(i,15,12);u64 imm8=(B(i,18,16)<<5)|B(i,9,5);u64 v=expand_imm(op,cmode,imm8);if(cmode==15&&op&&!q)return unk(c,i);
        if((cmode<8&&(cmode&1))||(cmode>=8&&cmode<12&&(cmode&1))){t=*d;if(op){t.d[0]&=~v;t.d[1]&=~v;}else{t.d[0]|=v;t.d[1]|=v;}vdone(c,rd,&t,q);return;}
        if(op&&cmode<14)v=~v;t.d[0]=v;t.d[1]=v;vdone(c,rd,&t,q);return;}
    // permutes, EXT, TBL
    if((i&0xBF208C00)==0x0E000800){int op=B(i,14,12),e=sz,n=(q?16:8)>>e,h=n/2;for(int k=0;k<n;k++){u64 v;switch(op&3){case 1:{int s=2*k+(op>>2);v=s<n?ge(a,e,s):ge(b,e,s-n);break;}case 2:{int p=k&~1;v=(k&1)?ge(b,e,p+(op>>2)):ge(a,e,p+(op>>2));break;}default:{int p=k/2+(op>>2)*h;v=(k&1)?ge(b,e,p):ge(a,e,p);}}se(&t,e,k,v);}vdone(c,rd,&t,q);return;}
    if((i&0xBFE08400)==0x2E000000){int pos=B(i,14,11),n=q?16:8;u8 cat[32];memcpy(cat,a->b,n);memcpy(cat+n,b->b,n);for(int k=0;k<n;k++)t.b[k]=cat[pos+k];vdone(c,rd,&t,q);return;}
    if((i&0xBFE08C00)==0x0E000000){int len=B(i,14,13)+1,tbx=BIT(i,12),n=q?16:8;for(int k=0;k<n;k++){int ix=b->b[k];if(ix<16*len)t.b[k]=c->v[(rn+ix/16)&31].b[ix%16];else t.b[k]=tbx?d->b[k]:0;}vdone(c,rd,&t,q);return;}
    int vec3=(B(i,28,24)&0x1E)==0x0E||B(i,28,24)==0x1E;
    // three same (vector and scalar)
    if((i&0x9F200400)==0x0E200400||(i&0xDF200400)==0x5E200400){int op=B(i,15,11),e=sz,n=scalar?1:bytes>>e;
        if(op>=0x18){int fs=(sz&1)?3:2,fn=scalar?1:bytes>>fs,hi=sz>>1;int o=-1;
            switch(op){case 0x18:o=hi?7:6;if(U)o=-2;break;case 0x1A:o=U?(hi?8:-3):(hi?1:0);break;case 0x1B:o=U?2:-4;break;case 0x1E:o=U?-5:(hi?5:4);break;case 0x1F:o=U?(hi?-6:3):(hi?-7:-8);break;case 0x19:o=hi?-9:-10;break;case 0x1C:o=U?(hi?-11:-12):(hi?-14:-13);break;case 0x1D:o=U?(hi?-16:-17):-15;break;}
            if(o==-2){for(int k=0;k<fn;k++){int s=2*k;double x=s<fn?gf(a,fs,s):gf(b,fs,s-fn),y=s+1<fn?gf(a,fs,s+1):gf(b,fs,s+1-fn);sf_(&t,fs,k,fmaxmin(x,y,!hi,1));}vdone(c,rd,&t,q);return;}
            if(o==-3||o==-5){for(int k=0;k<fn;k++){int s=2*k;double x=s<fn?gf(a,fs,s):gf(b,fs,s-fn),y=s+1<fn?gf(a,fs,s+1):gf(b,fs,s+1-fn);sf_(&t,fs,k,o==-3?x+y:fmaxmin(x,y,!hi,0));}vdone(c,rd,&t,q);return;}
            for(int k=0;k<fn;k++){double x=gf(a,fs,k),y=gf(b,fs,k);u64 m=msk(8<<fs);switch(o){case -9:case -10:{double acc=gf(d,fs,k);sf_(&t,fs,k,o==-10?acc+x*y:acc-x*y);break;}
                case -11:case -12:case -13:case -14:{int r=o==-12?x>=y:o==-11?x>y:o==-13?x==y:x>=y&&0;if(o==-14){double ax=x<0?-x:x,ay=y<0?-y:y;r=ax>=ay;}se(&t,fs,k,r?m:0);break;}case -16:{double ax=x<0?-x:x,ay=y<0?-y:y;se(&t,fs,k,ax>ay?m:0);break;}case -17:{double ax=x<0?-x:x,ay=y<0?-y:y;se(&t,fs,k,ax>=ay?m:0);break;}
                case -4:sf_(&t,fs,k,x*y);break;case -6:case -8:sf_(&t,fs,k,o==-8?2-x*y:(3-x*y)/2);break;case -7:sf_(&t,fs,k,(3-x*y)/2);break;case -15:sf_(&t,fs,k,x*y);break;default:if(o<0)return unk(c,i);sf_(&t,fs,k,fop(o,x,y));}}
            if(scalar)c->v[rd]=t;else vdone(c,rd,&t,q);return;}
        if(op==3&&!scalar){for(int k=0;k<2;k++){u64 x=a->d[k],y=b->d[k],z=d->d[k],r;switch((U<<2)|sz){case 0:r=x&y;break;case 1:r=x&~y;break;case 2:r=x|y;break;case 3:r=x|~y;break;case 4:r=x^y;break;case 5:r=(z&x)|(~z&y);break;case 6:r=(x&y)|(z&~y);break;default:r=(z&y)|(x&~y);}t.d[k]=r;}vdone(c,rd,&t,q);return;}
        int bits=8<<e;u64 m=msk(bits);
        if(op==0x17&&!U){for(int k=0;k<n;k++){int s=2*k;u64 x=s<n?ge(a,e,s):ge(b,e,s-n),y=s+1<n?ge(a,e,s+1):ge(b,e,s+1-n);se(&t,e,k,(x+y)&m);}vdone(c,rd,&t,q);return;}
        if((op==0x14||op==0x15)){for(int k=0;k<n;k++){int s=2*k;u64 x=s<n?ge(a,e,s):ge(b,e,s-n),y=s+1<n?ge(a,e,s+1):ge(b,e,s+1-n);int mx=op==0x14;u64 r=U?(mx?(x>y?x:y):(x<y?x:y)):(mx?(sxt(x,bits)>sxt(y,bits)?x:y):(sxt(x,bits)<sxt(y,bits)?x:y));se(&t,e,k,r);}vdone(c,rd,&t,q);return;}
        for(int k=0;k<n;k++){u64 x=ge(a,e,k),y=ge(b,e,k),r;i64 sx=sxt(x,bits),sy=sxt(y,bits);switch(op){
            case 0x10:r=U?x-y:x+y;break;case 0x06:r=(U?x>y:sx>sy)?m:0;break;case 0x07:r=(U?x>=y:sx>=sy)?m:0;break;case 0x11:r=U?(x==y?m:0):((x&y)?m:0);break;case 0x13:if(U)return unk(c,i);r=x*y;break;case 0x12:r=U?ge(d,e,k)-x*y:ge(d,e,k)+x*y;break;
            case 0x0C:r=U?(x>y?x:y):(sx>sy?x:y);break;case 0x0D:r=U?(x<y?x:y):(sx<sy?x:y);break;case 0x0E:r=U?(x>y?x-y:y-x):(u64)(sx>sy?sx-sy:sy-sx);break;case 0x0F:{u64 dd=U?(x>y?x-y:y-x):(u64)(sx>sy?sx-sy:sy-sx);r=ge(d,e,k)+dd;break;}
            case 0x00:r=U?((x+y)>>1):(u64)((sx+sy)>>1);break;case 0x02:r=U?((x+y+1)>>1):(u64)((sx+sy+1)>>1);break;case 0x04:r=U?((x-y)>>1):(u64)((sx-sy)>>1);break;
            case 0x01:r=U?sat_u((i64)(x+y),bits,&qc):sat_s(sx+sy,bits,&qc);if(U&&bits==64){r=x+y<x?~0ull:x+y;}break;case 0x05:r=U?(x>=y?x-y:(qc=1,0)):sat_s(sx-sy,bits,&qc);break;
            case 0x08:case 0x0A:{int s=(i8)(y&0xFF);if(s>=0)r=s>=bits?0:x<<s;else r=U?(-s>=bits?0:x>>-s):(u64)(-s>=bits?(sx<0?-1:0):sx>>-s);if(op==0x0A&&s<0){int ss=-s;if(ss<=bits){u64 rb=U?(ss==0?0:((x>>(ss-1))&1)):(u64)((sx>>(ss-1))&1);r+=rb;}}break;}
            case 0x16:{if(U){i64 p=sx*sy;r=sat_s((p*2+(1ll<<(bits-1)))>>bits,bits,&qc);}else{i64 p=sx*sy;r=sat_s((p*2)>>bits,bits,&qc);}break;}
            default:return unk(c,i);}se(&t,e,k,r&m);}
        if(scalar)c->v[rd]=t;else vdone(c,rd,&t,q);if(qc)c->fpsr|=1<<27;return;}
    // three different
    if((i&0x9F200C00)==0x0E200000){int op=B(i,15,12),e=sz,bits=8<<e,n=8>>e;const Vr*aa=a,*bb=b;int off=q?n:0;
        for(int k=0;k<n;k++){u64 x=ge(aa,e,k+off),y=ge(bb,e,k+off);i64 sx=sxt(x,bits),sy=sxt(y,bits);u64 acc=ge(d,e+1,k),r;
            switch(op){case 0:r=U?x+y:(u64)(sx+sy);break;case 2:r=U?x-y:(u64)(sx-sy);break;case 1:{u64 w=ge(a,e+1,k);r=U?w+y:w+(u64)sy;break;}case 3:{u64 w=ge(a,e+1,k);r=U?w-y:w-(u64)sy;break;}
            case 12:r=U?x*y:(u64)(sx*sy);break;case 8:r=acc+(U?x*y:(u64)(sx*sy));break;case 10:r=acc-(U?x*y:(u64)(sx*sy));break;case 5:r=acc+(U?(x>y?x-y:y-x):(u64)(sx>sy?sx-sy:sy-sx));break;case 7:r=U?(x>y?x-y:y-x):(u64)(sx>sy?sx-sy:sy-sx);break;
            case 4:case 6:{u64 w=ge(a,e+1,k),v=ge(b,e+1,k),s=op==4?w+v:w-v;if(U)s+=1ull<<(bits-1);se(&t,e,k+off,s>>bits);continue;}
            default:return unk(c,i);}se(&t,e+1,k,r);}
        if(op==4||op==6){if(q){t.d[0]=d->d[0];}vdone(c,rd,&t,1);if(!q)c->v[rd].d[1]=0;return;}c->v[rd]=t;return;}
    // two register misc (vector and scalar)
    if((i&0x9F3E0C00)==0x0E200800||(i&0xDF3E0C00)==0x5E200800){int op=B(i,16,12),e=sz,bits=8<<e,n=scalar?1:bytes>>e;u64 m=msk(bits);
        if(op>=0x0C&&(op>=0x16||op==0x0C||op==0x0D||op==0x0E||op==0x0F)&&!(op==0x12||op==0x13||op==0x14)){int fs=(sz&1)?3:2,hi=sz>>1,fn=scalar?1:bytes>>fs;
            if(op==0x16&&!U){if(sz&1){for(int k=0;k<2;k++)t.f[k+(q?2:0)]=(float)a->g[k];}else{for(int k=0;k<4;k++)t.h[k+(q?4:0)]=f2h(a->f[k]);}if(q)t.d[0]=d->d[0];c->v[rd]=t;if(!q)c->v[rd].d[1]=0;return;}
            if(op==0x17&&!U){if(sz&1){for(int k=0;k<2;k++)t.g[k]=a->f[k+(q?2:0)];}else{for(int k=0;k<4;k++)t.f[k]=h2f(a->h[k+(q?4:0)]);}c->v[rd]=t;return;}
            if(op==0x16&&U){for(int k=0;k<2;k++)t.f[k+(q?2:0)]=(float)a->g[k];if(q)t.d[0]=d->d[0];c->v[rd]=t;if(!q)c->v[rd].d[1]=0;return;}
            for(int k=0;k<fn;k++){double x=gf(a,fs,k);u64 fm=msk(8<<fs);switch(op){
                case 0x0F:if(!hi)return unk(c,i);if(U){u64 bb=fbits(x,fs);bb^=1ull<<((8<<fs)-1);se(&t,fs,k,bb);}else{u64 bb=fbits(x,fs);bb&=~(1ull<<((8<<fs)-1));se(&t,fs,k,bb);}break;
                case 0x1F:if(hi&&U){double r=x<0?0.0/0.0:x;if(x>0){double y=x>1?x:1;for(int z=0;z<200;z++){double ny=0.5*(y+x/y);if(ny==y)break;y=ny;}r=y;}sf_(&t,fs,k,r);}else return unk(c,i);break;
                case 0x1D:if(!hi){double v=U?(double)(fs==3?ge(a,3,k):(u32)ge(a,2,k)):(double)(fs==3?(i64)ge(a,3,k):(i32)ge(a,2,k));if(U&&fs==3&&(i64)ge(a,3,k)<0){u64 vv=ge(a,3,k);v=(double)(vv>>1)*2+(vv&1);}sf_(&t,fs,k,v);}else sf_(&t,fs,k,U?frsqrte(x):frecpe(x));break;
                case 0x1B:case 0x1A:case 0x18:case 0x19:case 0x1C:{int mode=op==0x1A?(hi?3:0):op==0x1B?(hi?3:2):op==0x18?(hi?1:0):op==0x19?(hi?3:2):4;if(op==0x1B)mode=hi?3:2;if(op==0x1A)mode=hi?1:0;if(op==0x1C)mode=hi?-1:4;
                    if(mode==-1){sf_(&t,fs,k,frecpe(x));break;}if(op==0x18||op==0x19){int rmode=op==0x18?(hi?1:0):(hi?3:2);sf_(&t,fs,k,fround(x,rmode));break;}se(&t,fs,k,fcvti(x,mode,fs==3,U));break;}
                case 0x0C:case 0x0D:case 0x0E:{if(!hi)return unk(c,i);int r=op==0x0C?(U?x>=0:x>0):op==0x0D?(U?x<=0:x==0):x<0;se(&t,fs,k,r?fm:0);break;}
                default:return unk(c,i);}}
            if(scalar)c->v[rd]=t;else vdone(c,rd,&t,q);return;}
        if(op==0x12||op==0x14){int half=8>>e;for(int k=0;k<half;k++){u64 v=ge(a,e+1,k);if(op==0x14||(op==0x12&&U)){i64 sv=sxt(v,16<<e);u32 dummy;v=U?(op==0x12?sat_s(sv,bits,&qc):sat_u((i64)v<0&&0?0:(i64)v,bits,&qc)):sat_s(sv,bits,&qc);if(op==0x14&&U)v=ge(a,e+1,k)>m?(qc=1,m):ge(a,e+1,k);(void)dummy;}se(&t,e,k+(q?half:0),v&m);}if(q)t.d[0]=d->d[0];c->v[rd]=t;if(!q)c->v[rd].d[1]=0;return;}
        if(op==0x13&&U){for(int k=0;k<(8>>e);k++)se(&t,e+1,k,ge(a,e,k+(q?(8>>e):0))<<bits);c->v[rd]=t;return;}
        if(op==0x02||op==0x06){int half=n/2;for(int k=0;k<half;k++){u64 x=ge(a,e,2*k),y=ge(a,e,2*k+1);u64 s=U?x+y:(u64)(sxt(x,bits)+sxt(y,bits));if(op==0x06)s+=ge(d,e+1,k);se(&t,e+1,k,s);}vdone(c,rd,&t,q);return;}
        for(int k=0;k<n;k++){u64 x=ge(a,e,k),r;i64 sx=sxt(x,bits);switch(op){
            case 0x00:{int g=U?(4>>e):(8>>e);if(!U&&e==3)return unk(c,i);int grp=(U?4:8)>>e;if(!grp)return unk(c,i);int base=k/grp*grp;r=ge(a,e,base+grp-1-(k-base));(void)g;break;}
            case 0x01:{if(U)return unk(c,i);int grp=2>>e;if(!grp)return unk(c,i);int base=k/grp*grp;r=ge(a,e,base+grp-1-(k-base));break;}
            case 0x05:if(U){r=sz==0?(~x&0xFF):rbit(x,8);if(sz==1)r=rbit(x,8);else r=~x;}else{r=0;for(u64 z=x;z;z&=z-1)r++;}break;
            case 0x04:if(U){r=clz64(x<<(64-bits)|((1ull<<(64-bits))-1))>bits?bits:clz64(x)-(64-bits);if(!x)r=bits;}else{u64 s=(u64)(sx^(sx>>1));r=0;for(int z=bits-2;z>=0&&!((s>>z)&1);z--)r++;}break;
            case 0x08:r=(U?sx>=0:sx>0)?m:0;break;case 0x09:r=(U?sx<=0:sx==0)?m:0;break;case 0x0A:r=sx<0?m:0;break;case 0x0B:r=U?(u64)-sx:(u64)(sx<0?-sx:sx);break;
            case 0x07:if(U){r=sx==(i64)(1ull<<(bits-1))?(qc=1,m>>1):(u64)-sx;}else{r=sx<0?(sx==-(1ll<<(bits-1))?(qc=1,m>>1):(u64)-sx):x;}break;
            default:return unk(c,i);}se(&t,e,k,r&m);}
        if(scalar)c->v[rd]=t;else vdone(c,rd,&t,q);if(qc)c->fpsr|=1<<27;return;}
    // across lanes
    if((i&0x9F3E0C00)==0x0E300800){int op=B(i,16,12),e=sz,bits=8<<e,n=bytes>>e;
        if(op==0x0C||op==0x0F){int fs=(sz&1)?3:2,hi=sz>>1,fn=bytes>>fs;double r=gf(a,fs,0);for(int k=1;k<fn;k++)r=fmaxmin(r,gf(a,fs,k),!hi,op==0x0C);sf_(&t,fs,0,r);c->v[rd]=t;return;}
        u64 r=ge(a,e,0);i64 s=U?(i64)r:sxt(r,bits);for(int k=1;k<n;k++){u64 x=ge(a,e,k);i64 sx=sxt(x,bits);switch(op){case 0x1B:r+=x;break;case 0x03:s+=U?(i64)x:sx;break;case 0x0A:if(U){if(x>r)r=x;}else if(sx>sxt(r,bits))r=x;break;case 0x1A:if(U){if(x<r)r=x;}else if(sx<sxt(r,bits))r=x;break;default:return unk(c,i);}}
        if(op==0x03)se(&t,e+1,0,(u64)s);else se(&t,e,0,r&msk(bits));c->v[rd]=t;return;}
    // scalar pairwise
    if((i&0xDF3E0C00)==0x5E300800){int op=B(i,16,12);if(op==0x1B&&!U&&sz==3){t.d[0]=a->d[0]+a->d[1];c->v[rd]=t;return;}int fs=U?((sz&1)?3:2):3,hi=sz>>1;if(!U&&op!=0x1B)fs=(sz&1)?3:1;double x=gf(a,fs,0),y=gf(a,fs,1),r;switch(op){case 0x0D:r=x+y;break;case 0x0C:r=fmaxmin(x,y,!hi,1);break;case 0x0F:r=fmaxmin(x,y,!hi,0);break;default:return unk(c,i);}sf_(&t,fs,0,r);c->v[rd]=t;return;}
    // shift by immediate (vector and scalar)
    if(((i&0x9F800400)==0x0F000400||(i&0xDF800400)==0x5F000400)&&B(i,22,19)){int immh=B(i,22,19),immb=B(i,18,16),op=B(i,15,11),e=3;while(e>=0&&!(immh>>e&1))e--;int bits=8<<e,n=scalar?1:bytes>>e,sh=((immh<<3)|immb)-bits,rsh=2*bits-((immh<<3)|immb);u64 m=msk(bits);
        if(op==0x14){int half=8>>e;for(int k=0;k<half;k++){u64 x=ge(a,e,k+(q?half:0));se(&t,e+1,k,(U?x:(u64)sxt(x,bits))<<sh);}c->v[rd]=t;return;}
        if(op>=0x10&&op<=0x13){int de=e,db=8<<de,half=8>>de,rs=rsh;if(de>2)return unk(c,i);for(int k=0;k<half;k++){u64 x=ge(a,de+1,k);i64 sx=sxt(x,2*db);u64 rnd=1ull<<(rs-1);u64 r;int rd_=op&1;
            if(!U){if(op==0x10)r=x>>rs;else if(op==0x11)r=(x+rnd)>>rs;else if(op==0x12)r=sat_s(sx>>rs,db,&qc);else r=sat_s((sx+(i64)rnd)>>rs,db,&qc);}
            else{if(op==0x10||op==0x11)r=sat_u((rd_?(sx+(i64)rnd):sx)>>rs,db,&qc);else{u64 v=(rd_?x+rnd:x)>>rs;r=v>msk(db)?(qc=1,msk(db)):v;}}se(&t,de,k+(q?half:0),r&msk(db));}if(q)t.d[0]=d->d[0];c->v[rd]=t;if(!q)c->v[rd].d[1]=0;return;}
        if(op==0x1C||op==0x1F){int fs=e;double p=1;int fb=rsh;for(int k=0;k<fb;k++)p*=2;int fn=scalar?1:bytes>>fs;for(int k=0;k<fn;k++){if(op==0x1C){u64 x=ge(a,fs,k);double v=U?(double)x:(double)sxt(x,8<<fs);sf_(&t,fs,k,v/p);}else se(&t,fs,k,fcvti(gf(a,fs,k)*p,3,fs==3,U));}if(scalar)c->v[rd]=t;else vdone(c,rd,&t,q);return;}
        for(int k=0;k<n;k++){u64 x=ge(a,e,k),r;i64 sx=sxt(x,bits);switch(op){
            case 0x00:r=U?(rsh>=bits?0:x>>rsh):(u64)(rsh>=bits?(sx<0?-1:0):sx>>rsh);break;case 0x02:r=ge(d,e,k)+(U?(rsh>=bits?0:x>>rsh):(u64)(rsh>=bits?(sx<0?-1:0):sx>>rsh));break;
            case 0x04:r=U?((rsh>=bits?0:x>>rsh)+((x>>(rsh-1))&1)):(u64)((rsh>=bits?(sx<0?-1:0):sx>>rsh)+((sx>>(rsh-1))&1));break;case 0x06:r=ge(d,e,k)+(U?((rsh>=bits?0:x>>rsh)+((x>>(rsh-1))&1)):(u64)((rsh>=bits?(sx<0?-1:0):sx>>rsh)+((sx>>(rsh-1))&1)));break;
            case 0x0A:if(U){u64 mm=m<<sh&m;r=(ge(d,e,k)&~mm)|(x<<sh);}else r=x<<sh;break;case 0x08:if(!U)return unk(c,i);{u64 mm=rsh>=bits?0:(m>>rsh);r=(ge(d,e,k)&~mm)|(rsh>=bits?0:x>>rsh);}break;
            case 0x0E:r=U?sat_u(sh<64&&(x>>(bits-sh))?-1:(i64)(x<<sh),bits,&qc):sat_s(sx*(1ll<<sh),bits,&qc);if(U&&sh&&(x>>(bits-sh)))r=m,qc=1;break;
            default:return unk(c,i);}se(&t,e,k,r&m);}
        if(scalar)c->v[rd]=t;else vdone(c,rd,&t,q);return;}
    // vector or scalar x indexed element
    if((i&0x9F000400)==0x0F000000||(i&0xDF000400)==0x5F000000){int op=B(i,15,12),L=BIT(i,21),M=BIT(i,20),H=BIT(i,11),e=sz;int fp=op==1||op==5||op==9;
        if(fp&&!U){int fs=(sz&1)?3:2,idx=fs==3?H:(H<<1)|L,rmm=(M<<4)|B(i,19,16),fn=scalar?1:bytes>>fs;double y=gf(&c->v[rmm],fs,idx);for(int k=0;k<fn;k++){double x=gf(a,fs,k),r=op==9?x*y:op==1?gf(d,fs,k)+x*y:gf(d,fs,k)-x*y;sf_(&t,fs,k,r);}if(scalar)c->v[rd]=t;else vdone(c,rd,&t,q);return;}
        if(op==9&&U){int fs=(sz&1)?3:2,idx=fs==3?H:(H<<1)|L,rmm=(M<<4)|B(i,19,16),fn=scalar?1:bytes>>fs;double y=gf(&c->v[rmm],fs,idx);for(int k=0;k<fn;k++)sf_(&t,fs,k,gf(a,fs,k)*y*2);vdone(c,rd,&t,q);return;}
        int idx=e==1?(H<<2)|(L<<1)|M:(H<<1)|L,rmm=e==1?B(i,19,16):(M<<4)|B(i,19,16),bits=8<<e,n=bytes>>e;u64 y=ge(&c->v[rmm],e,idx);i64 sy=sxt(y,bits);
        if(op==8||op==0||op==4){if(op==8&&U)return unk(c,i);if((op==0||op==4)&&!U)return unk(c,i);for(int k=0;k<n;k++){u64 x=ge(a,e,k),r=x*y;if(op==0)r=ge(d,e,k)+r;else if(op==4)r=ge(d,e,k)-r;se(&t,e,k,r&msk(bits));}vdone(c,rd,&t,q);return;}
        if(op==10||op==2||op==6){int half=8>>e,off=q?half:0;for(int k=0;k<half;k++){u64 x=ge(a,e,k+off);u64 p=U?x*y:(u64)(sxt(x,bits)*sy);u64 acc=ge(d,e+1,k);se(&t,e+1,k,op==10?p:op==2?acc+p:acc-p);}c->v[rd]=t;return;}
        if(op==12||op==13){for(int k=0;k<n;k++){i64 x=sxt(ge(a,e,k),bits),p=x*sy*2;if(op==13)p+=1ll<<(bits-1);se(&t,e,k,sat_s(p>>bits,bits,&qc)&msk(bits));}vdone(c,rd,&t,q);return;}
        return unk(c,i);}
    // scalar FP <-> FP compares etc. not handled above
    (void)vec3;unk(c,i);}
