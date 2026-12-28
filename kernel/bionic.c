// TriOS's own versions of the functions of Android's system libraries (libc, libm, libdl, liblog) for emulated ARM64 code.
// Emulated code calls them through thunks (arm64.c); arguments arrive in its registers, as the ARM64 calling convention puts them.
#include "solib.h"
#define F(n) static void h_##n(Cpu*c)
#define P(k) ((void*)(uintptr_t)c->x[k])
#define S_(k) ((const char*)(uintptr_t)c->x[k])
#define I(k) (c->x[k])
#define R(val) (c->x[0]=(u64)(val))
#define RP(val) (c->x[0]=(u64)(uintptr_t)(val))
#define FA(k) (c->v[k].f[0])
#define DA(k) (c->v[k].g[0])
#define RF(val) do{float _f=(val);memset(&c->v[0],0,16);c->v[0].f[0]=_f;}while(0)
#define RD(val) do{double _d=(val);memset(&c->v[0],0,16);c->v[0].g[0]=_d;}while(0)
void(*bionic_log)(int prio,const char*tag,const char*msg);
static int err_no;static u64 stack_guard=0x5AFE0C0FFEE0D00Dull;
// ---- memory: 16-byte aligned blocks with a header holding the real block and the size
static void*gmalloc(u64 n,u64 al){if(al<16)al=16;u8*raw=kmalloc(n+al+16);if(!raw)return 0;uintptr_t p=((uintptr_t)raw+16+al-1)&~(uintptr_t)(al-1);((void**)p)[-1]=raw;((u64*)p)[-2]=n;return (void*)p;}
static void gfree(void*p){if(p)kfree(((void**)p)[-1]);}
static u64 gsize(void*p){return p?((u64*)p)[-2]:0;}
static void*grealloc(void*p,u64 n){if(!p)return gmalloc(n,16);if(!n){gfree(p);return 0;}void*q=gmalloc(n,16);if(!q)return 0;u64 o=gsize(p);memcpy(q,p,o<n?o:n);gfree(p);return q;}
F(malloc){RP(gmalloc(I(0),16));}F(free){gfree(P(0));}F(calloc){u64 n=I(0)*I(1);void*p=gmalloc(n,16);if(p)memset(p,0,n);RP(p);}F(realloc){RP(grealloc(P(0),I(1)));}
F(memalign){RP(gmalloc(I(1),I(0)));}F(aligned_alloc){RP(gmalloc(I(1),I(0)));}F(posix_memalign){void*p=gmalloc(I(2),I(1));if(!p){R(12);return;}*(void**)P(0)=p;R(0);}F(malloc_usable_size){R(gsize(P(0)));}F(valloc){RP(gmalloc(I(0),4096));}
// ---- strings and memory
F(memcpy){memmove(P(0),P(1),I(2));RP(P(0));}F(memmove){memmove(P(0),P(1),I(2));RP(P(0));}F(memset){memset(P(0),(int)I(1),I(2));RP(P(0));}F(memcmp){R((i64)memcmp(P(0),P(1),I(2)));}
F(memchr){const u8*p=P(0);u8 ch=I(1);for(u64 k=0;k<I(2);k++)if(p[k]==ch){RP(p+k);return;}R(0);}F(memrchr){const u8*p=P(0);u8 ch=I(1);for(u64 k=I(2);k>0;k--)if(p[k-1]==ch){RP(p+k-1);return;}R(0);}
F(strlen){R(strlen(S_(0)));}F(strnlen){const char*s=S_(0);u64 n=0;while(n<I(1)&&s[n])n++;R(n);}F(strcmp){R((i64)strcmp(S_(0),S_(1)));}F(strncmp){R((i64)strncmp(S_(0),S_(1),I(2)));}
F(strcasecmp){R((i64)stricmp(S_(0),S_(1)));}F(strncasecmp){R((i64)strnicmp(S_(0),S_(1),I(2)));}
F(strcpy){char*d=P(0);const char*s=S_(1);while((*d++=*s++));RP(P(0));}F(strncpy){char*d=P(0);const char*s=S_(1);u64 n=I(2),k=0;for(;k<n&&s[k];k++)d[k]=s[k];for(;k<n;k++)d[k]=0;RP(d);}
F(stpcpy){char*d=P(0);const char*s=S_(1);while((*d=*s++))d++;RP(d);}F(strcat){char*d=P(0);d+=strlen(d);const char*s=S_(1);while((*d++=*s++));RP(P(0));}F(strncat){char*d=P(0);d+=strlen(d);const char*s=S_(1);u64 n=I(2);while(n--&&*s)*d++=*s++;*d=0;RP(P(0));}
static u64 lcpy(char*d,const char*s,u64 n){u64 l=strlen(s);if(n){u64 k=l<n-1?l:n-1;memmove(d,s,k);d[k]=0;}return l;}
F(strlcpy){R(lcpy(P(0),S_(1),I(2)));}F(strlcat){char*d=P(0);u64 n=I(2),l=0;while(l<n&&d[l])l++;if(l==n){R(n+strlen(S_(1)));return;}R(l+lcpy(d+l,S_(1),n-l));}
F(strchr){const char*s=S_(0);char ch=I(1);for(;;s++){if(*s==ch){RP(s);return;}if(!*s){R(0);return;}}}F(strrchr){const char*s=S_(0),*r=0;char ch=I(1);for(;;s++){if(*s==ch)r=s;if(!*s)break;}RP(r);}
F(strstr){RP(strstr(S_(0),S_(1)));}F(strdup){u64 n=strlen(S_(0))+1;char*p=gmalloc(n,16);memcpy(p,S_(0),n);RP(p);}F(strndup){const char*s=S_(0);u64 n=0;while(n<I(1)&&s[n])n++;char*p=gmalloc(n+1,16);memcpy(p,s,n);p[n]=0;RP(p);}
F(strspn){const char*s=S_(0),*a=S_(1);u64 n=0;while(s[n]&&strchr(a,s[n]))n++;R(n);}F(strcspn){const char*s=S_(0),*a=S_(1);u64 n=0;while(s[n]&&!strchr(a,s[n]))n++;R(n);}
F(strpbrk){const char*s=S_(0),*a=S_(1);for(;*s;s++)if(strchr(a,*s)){RP(s);return;}R(0);}
static char*tok_save;static char*tok(char*s,const char*d,char**sv){if(!s)s=*sv;if(!s)return 0;while(*s&&strchr(d,*s))s++;if(!*s){*sv=0;return 0;}char*e=s;while(*e&&!strchr(d,*e))e++;if(*e){*e=0;*sv=e+1;}else *sv=0;return s;}
F(strtok){RP(tok(P(0),S_(1),&tok_save));}F(strtok_r){RP(tok(P(0),S_(1),(char**)P(2)));}
static char errbuf[64];F(strerror){ksnprintf(errbuf,64,"error %d",(int)I(0));RP(errbuf);}
// ---- characters
static int lower(int ch){return ch>='A'&&ch<='Z'?ch+32:ch;}static int upper(int ch){return ch>='a'&&ch<='z'?ch-32:ch;}
F(tolower){R(lower((int)I(0)));}F(toupper){R(upper((int)I(0)));}F(isalpha){int ch=lower((int)I(0));R(ch>='a'&&ch<='z');}F(isdigit){R(I(0)-'0'<10);}F(isalnum){int ch=lower((int)I(0));R((ch>='a'&&ch<='z')||(I(0)-'0'<10));}
F(isspace){int ch=(int)I(0);R(ch==' '||(ch>=9&&ch<=13));}F(isupper){R(I(0)-'A'<26);}F(islower){R(I(0)-'a'<26);}F(isxdigit){int ch=lower((int)I(0));R((ch>='a'&&ch<='f')||(I(0)-'0'<10));}F(isprint){R(I(0)-32<95);}F(ispunct){int ch=(int)I(0);R(ch>32&&ch<127&&!((lower(ch)>='a'&&lower(ch)<='z')||(ch>='0'&&ch<='9')));}F(iscntrl){R(I(0)<32||I(0)==127);}F(isgraph){R(I(0)-33<94);}
// ---- numbers
static i64 tol(const char*s,char**end,int base,int*neg_){const char*p=s;while(*p==' '||(*p>=9&&*p<=13))p++;int neg=0;if(*p=='-'||*p=='+')neg=*p++=='-';if((base==0||base==16)&&p[0]=='0'&&(p[1]|32)=='x'&&((p[2]>='0'&&p[2]<='9')||((p[2]|32)>='a'&&(p[2]|32)<='f'))){p+=2;base=16;}else if(base==0)base=*p=='0'?8:10;u64 v=0;const char*st=p;for(;;p++){int d=*p>='0'&&*p<='9'?*p-'0':(*p|32)>='a'&&(*p|32)<='z'?(*p|32)-'a'+10:99;if(d>=base)break;v=v*base+d;}if(p==st)p=s;if(end)*end=(char*)p;*neg_=neg;return (i64)v;}
F(strtol){int n;i64 v=tol(S_(0),P(1),(int)I(2),&n);R(n?-v:v);}F(strtoll){int n;i64 v=tol(S_(0),P(1),(int)I(2),&n);R(n?-v:v);}F(strtoul){int n;i64 v=tol(S_(0),P(1),(int)I(2),&n);R(n?-v:v);}F(strtoull){int n;i64 v=tol(S_(0),P(1),(int)I(2),&n);R(n?-v:v);}
F(atoi){int n;i64 v=tol(S_(0),0,10,&n);R((i64)(i32)(n?-v:v));}F(atol){int n;i64 v=tol(S_(0),0,10,&n);R(n?-v:v);}
static double tod(const char*s,char**end){const char*p=s;while(*p==' '||(*p>=9&&*p<=13))p++;int neg=0;const char*q=p;if(*q=='-'||*q=='+')neg=*q++=='-';if(!strnicmp(q,"inf",3)){if(end)*end=(char*)q+(strnicmp(q,"infinity",8)?3:8);return neg?-1.0/0.0:1.0/0.0;}if(!strnicmp(q,"nan",3)){if(end)*end=(char*)q+3;return 0.0/0.0;}
    double v=0;int any=0;while(*q>='0'&&*q<='9'){v=v*10+(*q++-'0');any=1;}if(*q=='.'){q++;double f=0.1;while(*q>='0'&&*q<='9'){v+=(*q++-'0')*f;f/=10;any=1;}}if(!any){if(end)*end=(char*)s;return 0;}
    if((*q|32)=='e'){const char*e=q+1;int en=0,ex=0;if(*e=='-'||*e=='+')en=*e++=='-';if(*e>='0'&&*e<='9'){while(*e>='0'&&*e<='9')ex=ex*10+(*e++-'0');double m=1,b=10;int k=ex;while(k){if(k&1)m*=b;b*=b;k>>=1;}v=en?v/m:v*m;q=e;}}
    // the exact text gives the correctly rounded value through the kernel's own parser when it is short
    if(q-p<60){char t[64];memcpy(t,p,q-p);t[q-p]=0;v=kstrtod(t,0);if(neg&&v>0)v=-v;neg=0;}if(end)*end=(char*)q;return neg?-v:v;}
F(strtod){RD(tod(S_(0),P(1)));}F(strtof){RF((float)tod(S_(0),P(1)));}F(strtold){RD(tod(S_(0),P(1)));}F(atof){RD(tod(S_(0),0));}
F(abs){i32 v=(i32)I(0);R((i64)(v<0?-v:v));}F(labs){i64 v=(i64)I(0);R(v<0?-v:v);}
static u64 rng=1;F(rand){rng=rng*6364136223846793005ull+1442695040888963407ull;R((rng>>33)&0x7FFFFFFF);}F(srand){rng=I(0);}F(random){rng=rng*6364136223846793005ull+1442695040888963407ull;R((rng>>33)&0x7FFFFFFF);}F(srandom){rng=I(0);}F(lrand48){rng=rng*6364136223846793005ull+1;R((rng>>33)&0x7FFFFFFF);}F(drand48){rng=rng*6364136223846793005ull+1;RD((double)(rng>>11)/9007199254740992.0);}F(arc4random){rng=rng*6364136223846793005ull+1442695040888963407ull;R((u32)(rng>>32));}
F(arc4random_uniform){u32 n=I(0);rng=rng*6364136223846793005ull+1442695040888963407ull;R(n?(u32)(rng>>32)%n:0);}
// qsort and bsearch call back into emulated code
F(qsort){u8*b=P(0);u64 n=I(1),w=I(2),cmp=I(3);u8*t=gmalloc(w,16);for(u64 i=1;i<n;i++){memcpy(t,b+i*w,w);u64 j=i;while(j>0){u64 a[2]={(u64)(uintptr_t)(b+(j-1)*w),(u64)(uintptr_t)t};Cpu k=*c;if((i32)arm_call(&k,cmp,2,a)<=0)break;memcpy(b+j*w,b+(j-1)*w,w);j--;}memcpy(b+j*w,t,w);}gfree(t);}
F(bsearch){u8*key=P(0),*b=P(1);u64 n=I(2),w=I(3),cmp=I(4);u64 lo=0,hi=n;while(lo<hi){u64 m=(lo+hi)/2;u64 a[2]={(u64)(uintptr_t)key,(u64)(uintptr_t)(b+m*w)};Cpu k=*c;i32 r=(i32)arm_call(&k,cmp,2,a);if(!r){RP(b+m*w);return;}if(r<0)hi=m;else lo=m+1;}R(0);}
// ---- maths
F(sin){RD(ksin(DA(0)));}F(cos){RD(kcos(DA(0)));}F(tan){RD(ktan(DA(0)));}F(sqrt){RD(ksqrt(DA(0)));}F(pow){RD(kpow(DA(0),DA(1)));}F(exp){RD(kexp(DA(0)));}F(log){RD(klogn(DA(0)));}F(log10){RD(klogn(DA(0))/2.302585092994046);}F(log2){RD(klogn(DA(0))/0.6931471805599453);}
F(floor){RD(kfloor(DA(0)));}F(ceil){RD(kceil(DA(0)));}F(fabs){double d=DA(0);RD(d<0?-d:d);}F(fmod){RD(kfmod(DA(0),DA(1)));}F(atan2){RD(katan2(DA(0),DA(1)));}F(atan){RD(katan2(DA(0),1));}
F(asin){double x=DA(0);RD(katan2(x,ksqrt(1-x*x)));}F(acos){double x=DA(0);RD(katan2(ksqrt(1-x*x),x));}F(sinh){double e=kexp(DA(0));RD((e-1/e)/2);}F(cosh){double e=kexp(DA(0));RD((e+1/e)/2);}F(tanh){double e=kexp(2*DA(0));RD((e-1)/(e+1));}
F(round){double d=DA(0);RD(d<0?-kfloor(-d+0.5):kfloor(d+0.5));}F(trunc){double d=DA(0);RD(d<0?kceil(d):kfloor(d));}F(hypot){double a=DA(0),b=DA(1);RD(ksqrt(a*a+b*b));}F(cbrt){double x=DA(0);double r=x<0?-kpow(-x,1.0/3):kpow(x,1.0/3);RD(r);}F(exp2){RD(kpow(2,DA(0)));}F(expm1){RD(kexp(DA(0))-1);}F(log1p){RD(klogn(1+DA(0)));}
F(lround){double d=DA(0);R((i64)(d<0?-kfloor(-d+0.5):kfloor(d+0.5)));}F(fmin){double a=DA(0),b=DA(1);RD(a!=a?b:b!=b?a:a<b?a:b);}F(fmax){double a=DA(0),b=DA(1);RD(a!=a?b:b!=b?a:a>b?a:b);}
F(ldexp){double d=DA(0);int e=(int)I(0);while(e>0){d*=2;e--;}while(e<0){d/=2;e++;}RD(d);}F(frexp){double d=DA(0);int e=0;if(d!=0&&d==d&&d-d==0){while(d>=1||d<=-1){d/=2;e++;}while(d<0.5&&d>-0.5){d*=2;e--;}}*(i32*)P(0)=e;RD(d);}
F(modf){double d=DA(0),ip=d<0?kceil(d):kfloor(d);*(double*)P(0)=ip;RD(d-ip);}
F(sinf){RF(ksin(FA(0)));}F(cosf){RF(kcos(FA(0)));}F(tanf){RF(ktan(FA(0)));}F(sqrtf){RF(ksqrt(FA(0)));}F(powf){RF(kpow(FA(0),FA(1)));}F(expf){RF(kexp(FA(0)));}F(logf){RF(klogn(FA(0)));}F(log10f){RF(klogn(FA(0))/2.302585092994046);}F(log2f){RF(klogn(FA(0))/0.6931471805599453);}
F(floorf){RF(kfloor(FA(0)));}F(ceilf){RF(kceil(FA(0)));}F(fabsf){float d=FA(0);RF(d<0?-d:d);}F(fmodf){RF(kfmod(FA(0),FA(1)));}F(atan2f){RF(katan2(FA(0),FA(1)));}F(atanf){RF(katan2(FA(0),1));}
F(asinf){double x=FA(0);RF(katan2(x,ksqrt(1-x*x)));}F(acosf){double x=FA(0);RF(katan2(ksqrt(1-x*x),x));}F(roundf){double d=FA(0);RF(d<0?-kfloor(-d+0.5):kfloor(d+0.5));}F(truncf){double d=FA(0);RF(d<0?kceil(d):kfloor(d));}F(hypotf){double a=FA(0),b=FA(1);RF(ksqrt(a*a+b*b));}
F(fminf){float a=FA(0),b=FA(1);RF(a!=a?b:b!=b?a:a<b?a:b);}F(fmaxf){float a=FA(0),b=FA(1);RF(a!=a?b:b!=b?a:a>b?a:b);}F(lroundf){double d=FA(0);R((i64)(d<0?-kfloor(-d+0.5):kfloor(d+0.5)));}F(sinhf){double e=kexp(FA(0));RF((e-1/e)/2);}F(coshf){double e=kexp(FA(0));RF((e+1/e)/2);}F(tanhf){double e=kexp(2*FA(0));RF((e-1)/(e+1));}F(exp2f){RF(kpow(2,FA(0)));}F(cbrtf){double x=FA(0);RF(x<0?-kpow(-x,1.0/3):kpow(x,1.0/3));}
F(ldexpf){double d=FA(0);int e=(int)I(0);while(e>0){d*=2;e--;}while(e<0){d/=2;e++;}RF(d);}F(sincosf){float x=FA(0);*(float*)P(0)=ksin(x);*(float*)P(1)=kcos(x);}F(sincos){double x=DA(0);*(double*)P(0)=ksin(x);*(double*)P(1)=kcos(x);}
// ---- printf family: arguments come from registers and the stack, or from an ARM64 va_list
typedef struct{Cpu*c;int ni,nf;u64 sp;u8*va;}Va;
static u64 va_i(Va*a){if(a->va){i32*go=(i32*)(a->va+24);if(*go<0){i32 o=*go;*go+=8;if(*go<=0)return *(u64*)(uintptr_t)(*(u64*)(a->va+8)+o);}u64*st=(u64*)a->va;u64 v=*(u64*)(uintptr_t)*st;*st+=8;return v;}if(a->ni<8)return a->c->x[a->ni++];u64 v=*(u64*)(uintptr_t)a->sp;a->sp+=8;return v;}
static double va_d(Va*a){if(a->va){i32*vo=(i32*)(a->va+28);if(*vo<0){i32 o=*vo;*vo+=16;if(*vo<=0)return *(double*)(uintptr_t)(*(u64*)(a->va+16)+o);}u64*st=(u64*)a->va;double v=*(double*)(uintptr_t)*st;*st+=8;return v;}if(a->nf<8)return a->c->v[a->nf++].g[0];double v=*(double*)(uintptr_t)a->sp;a->sp+=8;return v;}
typedef struct{char*o;u64 cap,n;}Out;static void oput(Out*o,const char*s,u64 n){for(u64 k=0;k<n;k++){if(o->n+1<o->cap)o->o[o->n]=s[k];o->n++;}}
static u64 gfmt(char*out,u64 cap,const char*f,Va*a){Out o={out,cap,0};char t[512];
    for(;*f;f++){if(*f!='%'){oput(&o,f,1);continue;}const char*st=f++;char spec[64];int k=0;spec[k++]='%';
        while(*f&&strchr("-+ #0'",*f)){if(*f!='\'')spec[k++]=*f;f++;}
        if(*f=='*'){k+=ksnprintf(spec+k,12,"%d",(int)(i32)va_i(a));f++;}else while(*f>='0'&&*f<='9')spec[k++]=*f++;
        if(*f=='.'){spec[k++]=*f++;if(*f=='*'){int p=(int)(i32)va_i(a);k+=ksnprintf(spec+k,12,"%d",p<0?0:p);f++;}else while(*f>='0'&&*f<='9')spec[k++]=*f++;}
        int L=0,H=0;for(;;f++){if(*f=='l')L++;else if(*f=='h')H++;else if(*f=='z'||*f=='t'||*f=='j'||*f=='q')L=2;else if(*f=='L')L=2;else break;}
        char cv=*f;if(!cv)break;int n=0;(void)st;
        switch(cv){case 'd':case 'i':case 'u':case 'x':case 'X':case 'o':{u64 v=va_i(a);if(!L)v=(cv=='d'||cv=='i')?(u64)(i64)(i32)v:(u32)v;if(H==1)v=(cv=='d'||cv=='i')?(u64)(i64)(i16)v:(u16)v;if(H>=2)v=(cv=='d'||cv=='i')?(u64)(i64)(i8)v:(u8)v;spec[k++]='l';spec[k++]='l';spec[k++]=cv;spec[k]=0;n=ksnprintf(t,512,spec,(long long)v);break;}
        case 'f':case 'F':case 'e':case 'E':case 'g':case 'G':case 'a':case 'A':{double d=va_d(a);spec[k++]=cv=='a'?'e':cv=='A'?'E':cv;spec[k]=0;n=ksnprintf(t,512,spec,d);break;}
        case 'c':{spec[k++]='c';spec[k]=0;n=ksnprintf(t,512,spec,(int)va_i(a));break;}
        case 's':{const char*s=(const char*)(uintptr_t)va_i(a);if(!s)s="(null)";spec[k++]='s';spec[k]=0;u64 l=strlen(s);if(l>400&&k==2){oput(&o,s,l);continue;}n=ksnprintf(t,512,spec,s);break;}
        case 'p':{u64 v=va_i(a);n=ksnprintf(t,512,"0x%llx",(long long)v);break;}
        case 'n':{void*p=(void*)(uintptr_t)va_i(a);if(p)*(i32*)p=(i32)o.n;continue;}
        case '%':t[0]='%';n=1;break;default:t[0]='%';t[1]=cv;n=2;}
        if(n>511)n=511;oput(&o,t,n);}
    if(cap){out[o.n<cap?o.n:cap-1]=0;}return o.n;}
static Va vregs(Cpu*c,int named_i,int named_f){Va a={c,named_i,named_f,c->x[31],0};return a;}
static Va vlist(Cpu*c,u64 va){Va a={c,8,8,0,(u8*)(uintptr_t)va};return a;}
// text written to stdout and stderr goes to the kernel log, a line at a time
static char lineb[2][1024];static int linen[2];static void(*out_sink)(int fd,const char*s,u64 n);
static void wr(int fd,const char*s,u64 n){if(out_sink){out_sink(fd,s,n);return;}int k=fd==2;for(u64 i=0;i<n;i++){char ch=s[i];if(ch=='\n'||linen[k]>=1000){lineb[k][linen[k]]=0;klog("[native] %s\n",lineb[k]);linen[k]=0;if(ch=='\n')continue;}lineb[k][linen[k]++]=ch;}}
void bionic_sink(void(*f)(int,const char*,u64)){out_sink=f;}
static u64 fmt_alloc(const char*f,Va a,char**res){Va b=a;u8 vs[32];if(a.va){memcpy(vs,a.va,32);}char small[256];u64 n=gfmt(small,256,f,&a);char*o=gmalloc(n+1,16);if(n<256)memcpy(o,small,n+1);else{if(b.va)memcpy(b.va,vs,32);gfmt(o,n+1,f,&b);}*res=o;return n;}
typedef struct Gf_ Gf_;static void*gf(u64 f);static void gput(void*g,const void*s,u64 n);static void gflush(void*g);static u64 FILE_IN,FILE_OUT,FILE_ERR;static u8 sF[3*152];
static int fdof(u64 f){if(f==FILE_ERR)return 2;if(f==FILE_OUT)return 1;if(f==FILE_IN)return 0;return -1;}
F(printf){char*s;u64 n=fmt_alloc(S_(0),vregs(c,1,0),&s);wr(1,s,n);gfree(s);R(n);}F(vprintf){char*s;u64 n=fmt_alloc(S_(0),vlist(c,I(1)),&s);wr(1,s,n);gfree(s);R(n);}
F(fprintf){char*s;u64 n=fmt_alloc(S_(1),vregs(c,2,0),&s);int fd=fdof(I(0));void*g=gf(I(0));if(g)gput(g,s,n);else if(fd>0)wr(fd,s,n);gfree(s);R(n);}F(vfprintf){char*s;u64 n=fmt_alloc(S_(1),vlist(c,I(2)),&s);int fd=fdof(I(0));void*g=gf(I(0));if(g)gput(g,s,n);else if(fd>0)wr(fd,s,n);gfree(s);R(n);}
F(sprintf){Va a=vregs(c,2,0);R(gfmt(P(0),~0ull>>1,S_(1),&a));}F(snprintf){Va a=vregs(c,3,0);R(gfmt(P(0),I(1),S_(2),&a));}F(vsprintf){Va a=vlist(c,I(2));R(gfmt(P(0),~0ull>>1,S_(1),&a));}F(vsnprintf){Va a=vlist(c,I(3));R(gfmt(P(0),I(1),S_(2),&a));}
F(asprintf){char*s;u64 n=fmt_alloc(S_(1),vregs(c,2,0),&s);*(char**)P(0)=s;R(n);}F(vasprintf){char*s;u64 n=fmt_alloc(S_(1),vlist(c,I(2)),&s);*(char**)P(0)=s;R(n);}
F(puts){const char*s=S_(0);wr(1,s,strlen(s));wr(1,"\n",1);R(1);}F(putchar){char ch=I(0);wr(1,&ch,1);R(I(0)&255);}F(fputs){int fd=fdof(I(1));void*g=gf(I(1));if(g)gput(g,S_(0),strlen(S_(0)));else if(fd>0)wr(fd,S_(0),strlen(S_(0)));R(1);}F(fputc){char ch=I(0);int fd=fdof(I(1));void*g=gf(I(1));if(g)gput(g,&ch,1);else if(fd>0)wr(fd,&ch,1);R(I(0)&255);}
F(fwrite){int fd=fdof(I(3));void*g=gf(I(3));if(g)gput(g,P(0),I(1)*I(2));else if(fd>0)wr(fd,P(0),I(1)*I(2));R(I(2));}F(fflush){void*g=gf(I(0));if(g)gflush(g);R(0);}F(write){int fd=(int)I(0);if(fd==1||fd==2)wr(fd,P(1),I(2));R(I(2));}
// ---- Android's log
static const char*prio_s="??VDIWEF";
static void logline(int pr,const char*tag,const char*m){if(bionic_log){bionic_log(pr,tag,m);return;}klog("[native %c/%s] %s\n",pr>=0&&pr<8?prio_s[pr]:'?',tag?tag:"",m);}
F(__android_log_print){char*s;fmt_alloc(S_(2),vregs(c,3,0),&s);logline((int)I(0),S_(1),s);gfree(s);R(1);}F(__android_log_vprint){char*s;fmt_alloc(S_(2),vlist(c,I(3)),&s);logline((int)I(0),S_(1),s);gfree(s);R(1);}F(__android_log_write){logline((int)I(0),S_(1),S_(2));R(1);}
F(__android_log_assert){char*s;fmt_alloc(S_(2)?S_(2):"assertion failed",vregs(c,3,0),&s);logline(7,S_(1),s);app_die("The app's native code stopped: %s",s);}
F(__android_log_buf_print){char*s;fmt_alloc(S_(3),vregs(c,4,0),&s);logline((int)I(1),S_(2),s);gfree(s);R(1);}F(__android_log_is_loggable){R(1);}
// ---- process, errors and C runtime support
F(__errno){RP(&err_no);}F(__stack_chk_fail){app_die("The app's native code damaged its own memory (stack check failed).");}F(abort){app_die("The app's native code stopped itself (abort).");}
F(exit){app_die("The app's native code ended the program (exit %d).",(int)I(0));}F(__assert2){app_die("The app's native code failed a check: %s (%s:%d, %s)",S_(3),S_(0),(int)I(1),S_(2));}
F(__cxa_atexit){R(0);}F(__cxa_finalize){}F(atexit){R(0);}F(__register_atfork){R(0);}F(android_set_abort_message){klog("[native] abort message: %s\n",S_(0));}
F(getenv){R(0);}F(setenv){R(0);}F(getpid){R(1000);}F(gettid){R(1000);}F(getuid){R(10100);}F(geteuid){R(10100);}F(getppid){R(1);}
F(sysconf){i64 n=(i64)I(0);R(n==39||n==0x27?4096:n==96||n==97?1:n==0x60?1:n==2?100:0x7FFF);}F(getpagesize){R(4096);}
F(__system_property_get){const char*k=S_(0);char*o=P(1);const char*v="";if(!strcmp(k,"ro.build.version.sdk"))v="30";else if(!strcmp(k,"ro.product.model"))v="TriOS";else if(!strcmp(k,"ro.product.cpu.abi"))v="arm64-v8a";else if(!strcmp(k,"ro.build.version.release"))v="11";strlcpy(o,v,92);R(strlen(v));}
F(getauxval){R(I(0)==6?4096:0);}F(prctl){R(0);}F(mprotect){R(0);}F(madvise){R(0);}F(sched_yield){R(0);}
F(mmap){u64 n=(I(1)+4095)&~4095ull;void*p=gmalloc(n,4096);if(!p){R(~0ull);return;}memset(p,0,n);RP(p);}F(munmap){R(0);}
// ---- time
F(time){u64 t=ticks/1000+1767225600ull;if(P(0))*(u64*)P(0)=t;R(t);}F(gettimeofday){u64*tv=P(0);if(tv){tv[0]=ticks/1000+1767225600ull;tv[1]=(ticks%1000)*1000;}R(0);}
F(clock_gettime){u64*ts=P(1);u64 ms=ticks;if(I(0)==0){ts[0]=ms/1000+1767225600ull;}else ts[0]=ms/1000;ts[1]=(ms%1000)*1000000;R(0);}F(clock){R(ticks*1000);}
F(usleep){sleep_ms(I(0)/1000);R(0);}F(nanosleep){u64*ts=P(0);sleep_ms(ts[0]*1000+ts[1]/1000000);R(0);}F(sleep){sleep_ms(I(0)*1000);R(0);}
// ---- threads (one thread for now: locks always succeed)
F(ok0){R(0);}F(pthread_self){R(1);}F(pthread_equal){R(I(0)==I(1));}
F(pthread_once){i32*o=P(0);if(!*o){*o=1;Cpu k=*c;arm_call(&k,I(1),0,0);}R(0);}
static u64 keyvals[128];static u64 keydtor[128];static int nkeys;F(pthread_key_create){if(nkeys>=128){R(11);return;}*(u32*)P(0)=nkeys;keydtor[nkeys++]=I(1);R(0);}F(pthread_getspecific){u64 k=I(0);R(k<128?keyvals[k]:0);}F(pthread_setspecific){u64 k=I(0);if(k<128)keyvals[k]=I(1);R(0);}
F(pthread_create){R(11);}
// ---- dynamic loading
static char dlerr[200];static int dlerr_set;
F(dlopen){const char*n=S_(0);if(!n){RP(so_list);return;}const char*b=strrchr(n,'/');b=b?b+1:n;for(So*s=so_list;s;s=s->next)if(!strcmp(s->name,b)){RP(s);return;}static char libc_h;if(!strncmp(b,"libc.",5)||!strncmp(b,"libm.",5)||!strncmp(b,"libdl.",6)||!strncmp(b,"liblog.",7)||!strncmp(b,"libandroid.",11)||!strncmp(b,"libGLES",7)||!strncmp(b,"libEGL",6)||!strncmp(b,"libOpenSLES",11)||!strncmp(b,"libz.",5)){RP(&libc_h);return;}ksnprintf(dlerr,200,"dlopen failed: library \"%s\" not found",n);dlerr_set=1;R(0);}
F(dlsym){const char*n=S_(1);u64 h=I(0),a=0;int found=0;for(So*s=so_list;s;s=s->next)if((u64)(uintptr_t)s==h){a=so_sym(s,n);found=1;}if(!a)a=so_find(n,0);(void)found;if(!a){ksnprintf(dlerr,200,"undefined symbol: %s",n);dlerr_set=1;}R(a);}
F(dlclose){R(0);}F(dlerror){if(!dlerr_set){R(0);return;}dlerr_set=0;RP(dlerr);}
F(dladdr){u64 a=I(0);u64*info=P(1);for(So*s=so_list;s;s=s->next)if(a>=(u64)(uintptr_t)s->base&&a<(u64)(uintptr_t)s->base+s->size+0x100000){info[0]=(u64)(uintptr_t)s->name;info[1]=(u64)(uintptr_t)s->base;info[2]=0;info[3]=0;R(1);return;}R(0);}
// dl_iterate_phdr: C++ exception unwinding finds the code's tables through it
F(dl_iterate_phdr){u64 cb=I(0),data=I(1);for(So*s=so_list;s;s=s->next){u64 info[8];memset(info,0,sizeof info);info[0]=(u64)(uintptr_t)s->base;info[1]=(u64)(uintptr_t)s->name;info[2]=s->phdr;*(u16*)&info[3]=s->phnum;u64 a[3]={(u64)(uintptr_t)info,sizeof info,data};Cpu k=*c;if(arm_call(&k,cb,3,a)){R(k.x[0]);return;}}R(0);}
// ---- TLS: the thread pointer holds Android's slots; each library's thread-local data follows at its own offset
F(tlsdesc){c->x[0]=*(u64*)(uintptr_t)(c->x[0]+8);}static int tlsdesc_id;u64 so_tlsdesc_resolver(void){return arm_thunk(tlsdesc_id);}
F(__emutls_get_address){u64*ctl=P(0);u64 size=ctl[0],al=ctl[1];u64*slot=&ctl[2];if(!*slot){void*p=gmalloc(size,al?al:16);if(ctl[3])memcpy(p,(void*)(uintptr_t)ctl[3],size);else memset(p,0,size);*slot=(u64)(uintptr_t)p;}R(*slot);}
static Cpu*main_cpu;
static void tls_fill(u8*tp){*(u64*)(tp+40)=stack_guard;for(So*s=so_list;s;s=s->next)if(s->tls_size&&s->tls_off+s->tls_size<=65536-64){memcpy(tp+s->tls_off,s->base+s->tls_init,s->tls_filesz);}}
Cpu*so_cpu(void){if(!main_cpu){Cpu*c=kzalloc(sizeof(Cpu));u8*stk=kmalloc(1<<20);c->x[31]=((u64)(uintptr_t)stk+(1<<20)-64)&~15ull;u8*tp=kzalloc(65536);c->tpidr=(u64)(uintptr_t)tp;tls_fill(tp);main_cpu=c;}return main_cpu;}
void so_tls_update(void){if(main_cpu)tls_fill((u8*)(uintptr_t)main_cpu->tpidr);}
// ---- C++ runtime basics
F(_Znwm){void*p=gmalloc(I(0)?I(0):1,16);if(!p)app_die("The app's native code ran out of memory.");RP(p);}F(_ZdlPv){gfree(P(0));}F(__cxa_pure_virtual){app_die("The app's native code called a pure virtual function.");}
F(_ZnwmSt11align_val_t){RP(gmalloc(I(0)?I(0):1,I(1)));}
// ---- setjmp/longjmp: the registers a function must keep, the stack pointer and the return address
F(setjmp){u64*b=P(0);for(int k=0;k<12;k++)b[k]=c->x[19+k];b[12]=c->x[31];for(int k=0;k<8;k++)b[13+k]=c->v[8+k].d[0];R(0);}
F(longjmp){u64*b=P(0);u64 v=I(1);for(int k=0;k<12;k++)c->x[19+k]=b[k];c->x[31]=b[12];for(int k=0;k<8;k++){c->v[8+k].d[0]=b[13+k];c->v[8+k].d[1]=0;}R(v?v:1);}
// ---- files: kept in memory while open; read from and written back to the store TriOS gives (bionic_store)
int(*bionic_fread_)(const char*path,u8**d,u64*n);int(*bionic_fwrite_)(const char*path,const u8*d,u64 n);int(*bionic_fdel_)(const char*path);
typedef struct{u32 magic;u8*d;u64 n,cap,pos;int w,eof,err,dirty;char path[200];}Gf;
static void*gf(u64 f){Gf*g=(Gf*)(uintptr_t)f;return f&&g->magic==0x46494C45?g:0;}
F(fopen){const char*p=S_(0),*m=S_(1);u8*d=0;u64 n=0;int have=bionic_fread_&&bionic_fread_(p,&d,&n);int w=strchr(m,'w')||strchr(m,'a')||strchr(m,'+');if(!have&&!strchr(m,'w')&&!strchr(m,'a')){err_no=2;R(0);return;}Gf*g=gmalloc(sizeof(Gf),16);memset(g,0,sizeof*g);g->magic=0x46494C45;g->w=w;lcpy(g->path,p,200);
    if(have&&!strchr(m,'w')){g->cap=n+64;g->d=gmalloc(g->cap,16);memcpy(g->d,d,n);g->n=n;}else{g->cap=64;g->d=gmalloc(64,16);g->dirty=1;}if(have)kfree(d);if(strchr(m,'a'))g->pos=g->n;RP(g);}
static void gflush(void*gv){Gf*g=gv;if(g->dirty&&g->w&&bionic_fwrite_)bionic_fwrite_(g->path,g->d,g->n);g->dirty=0;}
F(fclose){Gf*g=gf(I(0));if(!g){R(0);return;}gflush(g);gfree(g->d);g->magic=0;gfree(g);R(0);}
F(fread){Gf*g=gf(I(3));if(!g){R(0);return;}u64 sz=I(1),want=sz*I(2),left=g->n>g->pos?g->n-g->pos:0;if(!sz){R(0);return;}u64 k=want<left?want:left;k-=k%sz;memcpy(P(0),g->d+g->pos,k);g->pos+=k;if(k<want)g->eof=1;R(k/sz);}
static void gput(void*gv,const void*s,u64 n){Gf*g=gv;if(g->pos+n>g->cap){u64 c2=(g->pos+n)*2;u8*d=gmalloc(c2,16);memcpy(d,g->d,g->n);gfree(g->d);g->d=d;g->cap=c2;}memcpy(g->d+g->pos,s,n);g->pos+=n;if(g->pos>g->n)g->n=g->pos;g->dirty=1;}
F(fseek){Gf*g=gf(I(0));if(!g){R(-1);return;}i64 o=(i64)I(1);int wh=(int)I(2);i64 b=wh==1?(i64)g->pos:wh==2?(i64)g->n:0;if(b+o<0){R(-1);return;}g->pos=b+o;g->eof=0;R(0);}
F(ftell){Gf*g=gf(I(0));R(g?(i64)g->pos:-1);}F(rewind){Gf*g=gf(I(0));if(g){g->pos=0;g->eof=0;}}F(feof){Gf*g=gf(I(0));R(g?g->eof:0);}F(ferror){Gf*g=gf(I(0));R(g?g->err:0);}F(clearerr){Gf*g=gf(I(0));if(g)g->eof=g->err=0;}F(fileno){R(gf(I(0))?3:fdof(I(0)));}
F(fgetc){Gf*g=gf(I(0));if(!g||g->pos>=g->n){if(g)g->eof=1;R(-1);return;}R(g->d[g->pos++]);}F(ungetc){Gf*g=gf(I(1));if(g&&g->pos){g->pos--;R(I(0));}else R(-1);}
F(fgets){Gf*g=gf(I(2));char*o=P(0);int n=(int)I(1),k=0;if(!g||g->pos>=g->n){if(g)g->eof=1;R(0);return;}while(k<n-1&&g->pos<g->n){char ch=g->d[g->pos++];o[k++]=ch;if(ch=='\n')break;}o[k]=0;RP(o);}
F(remove){R(bionic_fdel_&&bionic_fdel_(S_(0))?0:-1);}F(access){u8*d;u64 n;if(bionic_fread_&&bionic_fread_(S_(0),&d,&n)){kfree(d);R(0);}else{err_no=2;R(-1);}}F(mkdir){R(0);}F(getcwd){char*o=P(0);lcpy(o,"/",I(1));RP(o);}
F(stat){u8*d;u64 n;if(!bionic_fread_||!bionic_fread_(S_(0),&d,&n)){err_no=2;R(-1);return;}kfree(d);u8*st=P(1);memset(st,0,128);*(u32*)(st+16)=0100644;*(i64*)(st+48)=n;R(0);}
F(fstat){Gf*g=gf(I(0));u8*st=P(1);memset(st,0,128);*(u32*)(st+16)=g?0100644:020666;*(i64*)(st+48)=g?g->n:0;R(0);}
F(opendir){err_no=2;R(0);}F(closedir){R(0);}F(readdir){R(0);}
// ---- the table emulated code links against
#define E(n) {#n,h_##n}
static const struct{const char*n;Host f;}fns[]={E(malloc),E(free),E(calloc),E(realloc),E(memalign),E(aligned_alloc),E(posix_memalign),E(malloc_usable_size),E(valloc),
 E(memcpy),E(memmove),E(memset),E(memcmp),E(memchr),E(memrchr),E(strlen),E(strnlen),E(strcmp),E(strncmp),E(strcasecmp),E(strncasecmp),E(strcpy),E(strncpy),E(stpcpy),E(strcat),E(strncat),E(strlcpy),E(strlcat),E(strchr),E(strrchr),E(strstr),E(strdup),E(strndup),E(strspn),E(strcspn),E(strpbrk),E(strtok),E(strtok_r),E(strerror),
 {"__memcpy_chk",h_memcpy},{"__memmove_chk",h_memmove},{"__memset_chk",h_memset},{"__strlen_chk",h_strlen},{"__strcpy_chk",h_strcpy},{"__strcat_chk",h_strcat},{"__strncpy_chk2",h_strncpy},{"__strchr_chk",h_strchr},{"__strrchr_chk",h_strrchr},{"bzero",0},
 E(tolower),E(toupper),E(isalpha),E(isdigit),E(isalnum),E(isspace),E(isupper),E(islower),E(isxdigit),E(isprint),E(ispunct),E(iscntrl),E(isgraph),
 E(strtol),E(strtoll),E(strtoul),E(strtoull),E(atoi),E(atol),{"atoll",h_atol},E(strtod),E(strtof),E(strtold),E(atof),E(abs),E(labs),{"llabs",h_labs},E(rand),E(srand),E(random),E(srandom),E(lrand48),E(drand48),E(arc4random),E(arc4random_uniform),E(qsort),E(bsearch),
 E(sin),E(cos),E(tan),E(sqrt),E(pow),E(exp),E(log),E(log10),E(log2),E(floor),E(ceil),E(fabs),E(fmod),E(atan2),E(atan),E(asin),E(acos),E(sinh),E(cosh),E(tanh),E(round),E(trunc),E(hypot),E(cbrt),E(exp2),E(expm1),E(log1p),E(lround),{"llround",h_lround},E(fmin),E(fmax),E(ldexp),{"scalbn",h_ldexp},E(frexp),E(modf),
 E(sinf),E(cosf),E(tanf),E(sqrtf),E(powf),E(expf),E(logf),E(log10f),E(log2f),E(floorf),E(ceilf),E(fabsf),E(fmodf),E(atan2f),E(atanf),E(asinf),E(acosf),E(roundf),E(truncf),E(hypotf),E(fminf),E(fmaxf),E(lroundf),E(sinhf),E(coshf),E(tanhf),E(exp2f),E(cbrtf),E(ldexpf),{"scalbnf",h_ldexpf},E(sincosf),E(sincos),
 E(printf),E(vprintf),E(fprintf),E(vfprintf),E(sprintf),E(snprintf),E(vsprintf),E(vsnprintf),E(asprintf),E(vasprintf),E(puts),E(putchar),E(fputs),E(fputc),{"putc",h_fputc},E(fwrite),E(fflush),E(write),
 {"__vsnprintf_chk",0},{"__sprintf_chk",0},{"__snprintf_chk",0},
 E(__android_log_print),E(__android_log_vprint),E(__android_log_write),E(__android_log_assert),E(__android_log_buf_print),E(__android_log_is_loggable),
 E(__errno),E(__stack_chk_fail),E(abort),E(exit),{"_exit",h_exit},E(__assert2),E(__cxa_atexit),E(__cxa_finalize),E(atexit),E(__register_atfork),E(android_set_abort_message),E(getenv),E(setenv),E(getpid),E(gettid),E(getuid),E(geteuid),E(getppid),E(sysconf),E(getpagesize),E(__system_property_get),E(getauxval),E(prctl),E(mprotect),E(madvise),E(sched_yield),E(mmap),E(munmap),
 E(time),E(gettimeofday),E(clock_gettime),E(clock),E(usleep),E(nanosleep),E(sleep),
 {"pthread_mutex_init",h_ok0},{"pthread_mutex_lock",h_ok0},{"pthread_mutex_unlock",h_ok0},{"pthread_mutex_trylock",h_ok0},{"pthread_mutex_destroy",h_ok0},{"pthread_mutexattr_init",h_ok0},{"pthread_mutexattr_settype",h_ok0},{"pthread_mutexattr_destroy",h_ok0},
 {"pthread_cond_init",h_ok0},{"pthread_cond_wait",h_ok0},{"pthread_cond_timedwait",h_ok0},{"pthread_cond_signal",h_ok0},{"pthread_cond_broadcast",h_ok0},{"pthread_cond_destroy",h_ok0},{"pthread_rwlock_rdlock",h_ok0},{"pthread_rwlock_wrlock",h_ok0},{"pthread_rwlock_unlock",h_ok0},{"pthread_rwlock_init",h_ok0},{"pthread_rwlock_destroy",h_ok0},
 {"pthread_attr_init",h_ok0},{"pthread_attr_destroy",h_ok0},{"pthread_attr_setstacksize",h_ok0},{"pthread_attr_setdetachstate",h_ok0},{"pthread_detach",h_ok0},{"pthread_join",h_ok0},{"pthread_setname_np",h_ok0},{"pthread_sigmask",h_ok0},{"sigaction",h_ok0},{"signal",h_ok0},{"sigemptyset",h_ok0},{"sigaddset",h_ok0},{"raise",h_abort},
 E(pthread_self),E(pthread_equal),E(pthread_once),E(pthread_key_create),E(pthread_getspecific),E(pthread_setspecific),{"pthread_key_delete",h_ok0},E(pthread_create),
 E(dlopen),E(dlsym),E(dlclose),E(dlerror),E(dladdr),E(dl_iterate_phdr),E(__emutls_get_address),
 E(_Znwm),{"_Znam",h__Znwm},{"_ZnwmRKSt9nothrow_t",h__Znwm},{"_ZnamRKSt9nothrow_t",h__Znwm},E(_ZdlPv),{"_ZdaPv",h__ZdlPv},{"_ZdlPvm",h__ZdlPv},{"_ZdaPvm",h__ZdlPv},{"_ZdlPvRKSt9nothrow_t",h__ZdlPv},{"_ZdaPvRKSt9nothrow_t",h__ZdlPv},E(_ZnwmSt11align_val_t),{"_ZnamSt11align_val_t",h__ZnwmSt11align_val_t},{"_ZdlPvSt11align_val_t",h__ZdlPv},{"_ZdaPvSt11align_val_t",h__ZdlPv},E(__cxa_pure_virtual),{"__cxa_deleted_virtual",h___cxa_pure_virtual},
 E(setjmp),{"_setjmp",h_setjmp},{"sigsetjmp",h_setjmp},E(longjmp),{"_longjmp",h_longjmp},{"siglongjmp",h_longjmp},
 E(fopen),{"fopen64",h_fopen},E(fclose),E(fread),E(fseek),{"fseeko",h_fseek},{"fseeko64",h_fseek},E(ftell),{"ftello",h_ftell},{"ftello64",h_ftell},E(rewind),E(feof),E(ferror),E(clearerr),E(fileno),E(fgetc),{"getc",h_fgetc},E(ungetc),E(fgets),E(remove),{"unlink",h_remove},E(access),E(mkdir),E(getcwd),E(stat),{"lstat",h_stat},{"stat64",h_stat},E(fstat),{"fstat64",h_fstat},E(opendir),E(closedir),E(readdir)};
F(bzero){memset(P(0),0,I(1));}
F(__vsnprintf_chk){Va a=vlist(c,I(5));R(gfmt(P(0),I(1),S_(4),&a));}F(__sprintf_chk){Va a=vregs(c,4,0);R(gfmt(P(0),~0ull>>1,S_(3),&a));}F(__snprintf_chk){Va a=vregs(c,5,0);R(gfmt(P(0),I(1),S_(4),&a));}

static HostSym*tab;
void bionic_init(void){if(tab)return;int n=LEN(fns);tab=kzalloc(sizeof(HostSym)*(n+256));int k=0;for(int i=0;i<n;i++){Host f=fns[i].f;if(!f){const char*m=fns[i].n;f=!strcmp(m,"bzero")?h_bzero:!strcmp(m,"__vsnprintf_chk")?h___vsnprintf_chk:!strcmp(m,"__sprintf_chk")?h___sprintf_chk:h___snprintf_chk;}int id=arm_host_add(f);tab[k].name=fns[i].n;tab[k].addr=arm_thunk(id);k++;}
    FILE_IN=(u64)(uintptr_t)sF;FILE_OUT=FILE_IN+152;FILE_ERR=FILE_IN+304;static u64 pin,pout,perr;pin=FILE_IN;pout=FILE_OUT;perr=FILE_ERR;
    tab[k].name="__sF";tab[k++].addr=FILE_IN;tab[k].name="stdin";tab[k++].addr=(u64)(uintptr_t)&pin;tab[k].name="stdout";tab[k++].addr=(u64)(uintptr_t)&pout;tab[k].name="stderr";tab[k++].addr=(u64)(uintptr_t)&perr;tab[k].name="__stack_chk_guard";tab[k++].addr=(u64)(uintptr_t)&stack_guard;
    tlsdesc_id=arm_host_add(h_tlsdesc);so_hostsyms=tab;so_nhost=k;}
void bionic_add(const char*name,Host f){for(int i=0;i<so_nhost;i++)if(!strcmp(tab[i].name,name)){tab[i].addr=arm_thunk(arm_host_add(f));return;}tab[so_nhost].name=name;tab[so_nhost].addr=arm_thunk(arm_host_add(f));so_nhost++;}
