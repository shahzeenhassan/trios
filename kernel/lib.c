// Freestanding C library, heap, formatting, maths and DEFLATE.
#include "kernel.h"
void *memcpy(void *d,const void *s,size_t n){void*r=d;size_t q=n/sizeof(up);asm volatile(W("rep movsl","rep movsq"):"+D"(d),"+S"(s),"+c"(q)::"memory");n%=sizeof(up);asm volatile("rep movsb":"+D"(d),"+S"(s),"+c"(n)::"memory");return r;}
void *memset(void *d,int c,size_t n){void*r=d;size_t q=n/sizeof(up);asm volatile(W("rep stosl","rep stosq"):"+D"(d),"+c"(q):"a"((up)((u8)c*0x0101010101010101ull)):"memory");n%=sizeof(up);asm volatile("rep stosb":"+D"(d),"+c"(n):"a"(c):"memory");return r;}
void *memmove(void *d,const void *s,size_t n){
    if((u64)d-(u64)s>=n||(u64)d==(u64)s) return memcpy(d,s,n);
    void *r=d; u8*a=(u8*)d+n-1; const u8*b=(const u8*)s+n-1;
    asm volatile("std; rep movsb; cld":"+D"(a),"+S"(b),"+c"(n)::"memory"); return r; }
int memcmp(const void*a,const void*b,size_t n){const u8*x=a,*y=b;for(;n--;x++,y++)if(*x!=*y)return *x-*y;return 0;}
size_t strlen(const char*s){const char*p=s;while(*p)p++;return p-s;}
int strcmp(const char*a,const char*b){while(*a&&*a==*b)a++,b++;return (u8)*a-(u8)*b;}
int strncmp(const char*a,const char*b,size_t n){for(;n;n--,a++,b++){if(*a!=*b)return (u8)*a-(u8)*b;if(!*a)break;}return 0;}
static int lc(int c){return c>='A'&&c<='Z'?c+32:c;}
int strnicmp(const char*a,const char*b,size_t n){for(;n;n--,a++,b++){int d=lc((u8)*a)-lc((u8)*b);if(d)return d;if(!*a)break;}return 0;}
int stricmp(const char*a,const char*b){return strnicmp(a,b,(size_t)-1);}
char *strchr(const char*s,int c){for(;;s++){if(*s==(char)c)return(char*)s;if(!*s)return 0;}}
char *strrchr(const char*s,int c){char*r=0;for(;;s++){if(*s==(char)c)r=(char*)s;if(!*s)return r;}}
char *strstr(const char*h,const char*n){size_t l=strlen(n);for(;;h++){if(!strncmp(h,n,l))return(char*)h;if(!*h)return 0;}}
void strlcpy(char*d,const char*s,size_t n){size_t i=0;if(!n)return;for(;i+1<n&&s[i];i++)d[i]=s[i];d[i]=0;}
char *kstrdup(const char*s){size_t n=strlen(s)+1;return memcpy(kmalloc(n),s,n);}

// ---- heap: address-ordered blocks, first fit from a roving hint; every block remembers its owner task
typedef struct Blk { u64 size; u32 owner; u32 used; struct Blk *prev; } __attribute__((aligned(16))) Blk;
static Blk *hbase,*hint; static u64 hend, hused;
#define NEXT(b) ((Blk*)((u8*)(b)+sizeof(Blk)+(b)->size))
void heap_init(u64 s,u64 e){hbase=hint=(Blk*)((s+15)&~15ull);hend=e&~15ull;hbase->size=hend-(u64)hbase-sizeof(Blk);hbase->used=0;hbase->prev=0;}
u64 heap_used(void){return hused;} u64 heap_size(void){return hend-(up)hbase;} void heap_disown(void*p){((Blk*)p-1)->owner=0;}
void *kmalloc(size_t n){
    n=(MAX(n,16)+15)&~15ull;
    for(int pass=0;pass<2;pass++)
        for(Blk*b=pass?hbase:hint;(u64)b<hend;b=NEXT(b)) if(!b->used&&b->size>=n){
            if(b->size>=n+sizeof(Blk)+64){
                Blk*c=(Blk*)((u8*)b+sizeof(Blk)+n); c->size=b->size-n-sizeof(Blk); c->used=0; c->prev=b; b->size=n;
                if((u64)NEXT(c)<hend)NEXT(c)->prev=c; }
            b->used=1; b->owner=cur&&cur->app?(cur->grp?cur->grp:cur->id):0; hint=b; hused+=b->size; return b+1; }
    if(cur&&cur->app) app_die("The system ran out of memory.");
    klog("kernel out of memory\n"); for(;;) asm("cli;hlt");
}
void *kzalloc(size_t n){return memset(kmalloc(n),0,n);}
static void fuse(Blk*b){Blk*n=NEXT(b); if(hint==n)hint=b; b->size+=n->size+sizeof(Blk); if((u64)NEXT(b)<hend)NEXT(b)->prev=b;}
static Blk *release(Blk*b){ b->used=0; hused-=b->size;
    if((u64)NEXT(b)<hend&&!NEXT(b)->used)fuse(b);
    if(b->prev&&!b->prev->used){b=b->prev;fuse(b);}
    if(b<hint)hint=b; return b; }
void kfree(void*p){if(p)release((Blk*)p-1);}
void *krealloc(void*p,size_t n){if(!p)return kmalloc(n);Blk*b=(Blk*)p-1;if(b->size>=n)return p;void*q=kmalloc(n);memcpy(q,p,b->size);((Blk*)q-1)->owner=b->owner;kfree(p);return q;}
void heap_free_owner(int id){for(Blk*b=hbase;(u64)b<hend;b=NEXT(b))if(b->used&&b->owner==(u32)id)b=release(b);}

// ---- unicode
int utf8_dec(const char**sp){const u8*s=(const u8*)*sp;int c=*s++;
    if(c>=0xF0&&(s[0]&0xC0)==0x80&&(s[1]&0xC0)==0x80&&(s[2]&0xC0)==0x80){c=(c&7)<<18|(s[0]&63)<<12|(s[1]&63)<<6|(s[2]&63);s+=3;}
    else if(c>=0xE0&&(s[0]&0xC0)==0x80&&(s[1]&0xC0)==0x80){c=(c&15)<<12|(s[0]&63)<<6|(s[1]&63);s+=2;}
    else if(c>=0xC0&&(s[0]&0xC0)==0x80){c=(c&31)<<6|(s[0]&63);s++;}
    *sp=(const char*)s;return c;}
int utf8_enc(u32 c,char*o){if(c<0x80){o[0]=c;return 1;}if(c<0x800){o[0]=0xC0|c>>6;o[1]=0x80|(c&63);return 2;}
    if(c<0x10000){o[0]=0xE0|c>>12;o[1]=0x80|(c>>6&63);o[2]=0x80|(c&63);return 3;}
    o[0]=0xF0|c>>18;o[1]=0x80|(c>>12&63);o[2]=0x80|(c>>6&63);o[3]=0x80|(c&63);return 4;}
char *w2u(const u16*w){int n=0;while(w[n])n++;char*o=kmalloc(n*3+1),*p=o;
    for(int i=0;i<n;i++){u32 c=w[i];if(c>=0xD800&&c<0xDC00&&i+1<n){c=0x10000+((c-0xD800)<<10)+(w[++i]-0xDC00);}p+=utf8_enc(c,p);}*p=0;return o;}
int u2w(const char*s,u16*o,int cap){int n=0;while(*s){int c=utf8_dec(&s);if(c>0xFFFF){if(n+2<cap&&o){o[n]=0xD800+((c-0x10000)>>10);o[n+1]=0xDC00+((c-0x10000)&0x3FF);}n+=2;}else{if(n+1<cap&&o)o[n]=c;n++;}}
    if(o&&cap)o[MIN(n,cap-1)]=0;return n;}

// ---- printf. One engine for the kernel, Windows varargs and System V varargs.
#if B32
u64 va_int(VA*v){u32 x=*(u32*)v->p;v->p+=4;return x;} static u64 va_64(VA*v){u64 x=*(u64*)v->p;v->p+=8;return x;}
double va_dbl(VA*v){double x=*(double*)v->p;v->p+=8;return x;}
#else
#define va_64 va_int
u64 va_int(VA*v){ if(v->win){u64 x=*(u64*)v->p;v->p+=8;return x;}
    if(v->sv->gp<48){u64 x=*(u64*)(v->sv->save+v->sv->gp);v->sv->gp+=8;return x;}
    u64 x=*(u64*)v->sv->ov;v->sv->ov+=8;return x;}
double va_dbl(VA*v){ if(v->win){double x=*(double*)v->p;v->p+=8;return x;}
    if(v->sv->fp<176){double x=*(double*)(v->sv->save+v->sv->fp);v->sv->fp+=16;return x;}
    double x=*(double*)v->sv->ov;v->sv->ov+=8;return x;}
#endif
typedef struct{char*o;size_t cap,n;}Out;
static void put(Out*o,char c){if(o->n+1<o->cap)o->o[o->n]=c;o->n++;}
static long double p10(int e){long double r=1,b=10;int n=e<0?-e:e;for(;n;n>>=1,b*=b)if(n&1)r*=b;return e<0?1/r:r;}
static int fixed(char*b,long double x,int prec){ // x >= 0
    int extra=0; if(prec>18){extra=prec-18;prec=18;}
    long double r=x*p10(prec); char t[400]; int n=0;
    if(r<9e18L){ u64 v=(u64)r; long double f=r-v; if(f>0.5L||(f==0.5L&&(v&1)))v++; do t[n++]='0'+v%10;while((v/=10)); }
    else { int e=0; while(r>=1e18L&&e<340){r/=10;e++;} u64 v=(u64)(r+0.5L); for(int i=0;i<e;i++)t[n++]='0'; do t[n++]='0'+v%10;while((v/=10)); }
    while(n<=prec)t[n++]='0';
    int k=0; while(n>prec)b[k++]=t[--n]; if(prec||extra){b[k++]='.';while(n)b[k++]=t[--n];while(extra--&&k<440)b[k++]='0';} b[k]=0; return k; }
static int expo(char*b,long double x,int prec,int*pe){int e=0;if(x>0){while(x>=1e16L){x/=1e16L;e+=16;}while(x>=10){x/=10;e++;}while(x<1e-16L){x*=1e16L;e-=16;}while(x<1){x*=10;e--;}}
    int k=fixed(b,x,prec); if(b[0]=='1'&&b[1]=='0'){e++;k=fixed(b,x/10,prec);} *pe=e; return k;}
static int addexp(char*b,int k,int e,char E){b[k++]=E;b[k++]=e<0?'-':'+';if(e<0)e=-e;if(e>=100)b[k++]='0'+e/100;b[k++]='0'+e/10%10;b[k++]='0'+e%10;b[k]=0;return k;}
static void trim0(char*b){if(!strchr(b,'.'))return;int k=strlen(b);while(b[k-1]=='0')k--;if(b[k-1]=='.')k--;b[k]=0;}
static void fmt_g(char*b,long double x,int prec,char E,int alt){int e;if(!prec)prec=1;expo(b,x,prec-1,&e);
    if(e<-4||e>=prec){if(!alt)trim0(b);addexp(b,strlen(b),e,E);}else{fixed(b,x,prec-1-e);if(!alt)trim0(b);}}
int vfmt(char*out,size_t cap,const char*f,VA*va){
    Out o={out,cap,0}; char b[460];
    for(;*f;f++){ if(*f!='%'){put(&o,*f);continue;}
        const char*start=f++; int left=0,zero=0,plus=0,space=0,alt=0,w=0,prec=-1,L=0,H=0;
        for(;;f++){if(*f=='-')left=1;else if(*f=='0')zero=1;else if(*f=='+')plus=1;else if(*f==' ')space=1;else if(*f=='#')alt=1;else if(*f!='\'')break;}
        if(*f=='*'){w=(int)va_int(va);if(w<0){left=1;w=-w;}f++;}else while(*f>='0'&&*f<='9')w=w*10+*f++-'0';
        if(*f=='.'){f++;prec=0;if(*f=='*'){prec=(int)va_int(va);f++;}else while(*f>='0'&&*f<='9')prec=prec*10+*f++-'0';}
        for(;;f++){ if(*f=='l')L++; else if(*f=='h')H++; else if(*f=='z'||*f=='t')L=W(1,2); else if(*f=='j'||*f=='q')L=2; else if(*f=='L')L=2;
            else if(*f=='I'){ if(f[1]=='6'&&f[2]=='4'){L=2;f+=2;} else if(f[1]=='3'&&f[2]=='2'){f+=2;} else L=W(1,2); } else if(*f!='w')break; }
        const char*s=b,*pre=""; int n; char c=*f; b[0]=0;
        switch(c){
        case 'd':case 'i':case 'u':case 'x':case 'X':case 'o':case 'p':{
            int wide=(c=='p'&&!B32)||L>=2||(L==1&&!va->win&&!B32); u64 v=wide?va_64(va):va_int(va); int neg=0;
            if(c=='d'||c=='i'){i64 q=wide?(i64)v:(i32)v;if(H==1)q=(i16)q;if(H>1)q=(i8)q;neg=q<0;v=neg?-(u64)q:(u64)q;pre=neg?"-":plus?"+":space?" ":"";}
            else{if(!wide)v=(u32)v;if(H==1)v=(u16)v;if(H>1)v=(u8)v;}
            int base=c=='x'||c=='X'||c=='p'?16:c=='o'?8:10; const char*dg=c=='X'?"0123456789ABCDEF":"0123456789abcdef";
            if(c=='p'){if(va->win){prec=W(8,16);dg="0123456789ABCDEF";}else pre="0x";}
            if(alt&&base==16&&v&&c!='p')pre=c=='X'?"0X":"0x"; if(alt&&base==8)pre="0";
            char t[80];n=0;while(v){t[n++]=dg[v%base];v/=base;}
            if(prec<0&&!n)t[n++]='0'; if(prec>=0)zero=0; prec=MIN(prec,70); while(n<prec)t[n++]='0';
            for(int i=0;i<n;i++)b[i]=t[n-1-i]; break;}
        case 'f':case 'F':case 'e':case 'E':case 'g':case 'G':{
            double v=va_dbl(va); union{double d;u64 u;}q={v}; if(q.u>>63){pre="-";v=-v;}else pre=plus?"+":space?" ":"";
            if(prec<0)prec=6; prec=MIN(prec,60);
            if(v!=v){strlcpy(b,"nan",9);zero=0;}else if((q.u<<1)==0xFFE0000000000000ull){strlcpy(b,"inf",9);zero=0;}
            else if(c=='f'||c=='F')fixed(b,v,prec); else if(c=='e'||c=='E'){int e;int k=expo(b,v,prec,&e);addexp(b,k,e,c);} else fmt_g(b,v,prec,c=='G'?'E':'e',alt);
            n=strlen(b);break;}
        case 'c':{int ch=(int)va_int(va);n=L||va->win==2?utf8_enc(ch&0xFFFF,b):(b[0]=ch,1);zero=0;break;}
        case 's':case 'S':{ u64 v=va_int(va); s=v?(va->user?uchk(v):(void*)v):"(null)"; zero=0; char*tmp=0;
            if(v&&!H&&(L==1||(c=='S')!=(va->win==2))&&va->win)s=tmp=w2u((const u16*)s);
            for(n=0;(prec<0||n<prec)&&s[n];)n++;
            if(!left)for(int i=n;i<w;i++)put(&o,' '); for(int i=0;i<n;i++)put(&o,s[i]); if(left)for(int i=n;i<w;i++)put(&o,' ');
            kfree(tmp); continue;}
        case 'n':va_int(va);continue;
        case '%':put(&o,'%');continue;
        default: if(!c)f--; for(;start<=f;start++)put(&o,*start); continue; }
        int pl=strlen(pre),pad=w-n-pl;
        if(!left&&!zero)while(pad-->0)put(&o,' '); while(*pre)put(&o,*pre++); if(!left&&zero)while(pad-->0)put(&o,'0');
        for(int i=0;i<n;i++)put(&o,s[i]); if(left)while(pad-->0)put(&o,' ');
    }
    if(cap)out[MIN(o.n,cap-1)]=0; return o.n; }
int ksnprintf(char*b,size_t n,const char*f,...){va_list ap;va_start(ap,f);VA v=KVA(ap);int r=vfmt(b,n,f,&v);va_end(ap);return r;}
void klog(const char*f,...){char b[600];va_list ap;va_start(ap,f);VA v=KVA(ap);vfmt(b,sizeof b,f,&v);va_end(ap);
    for(char*p=b;*p;p++){for(int i=0;i<10000&&!(inb(0x3FD)&0x20);i++);outb(0x3F8,*p);}}
i64 kstrtol(const char*s,char**end,int base){const char*s0=s;while(*s==' '||(*s>=9&&*s<=13))s++;int neg=0;if(*s=='-'||*s=='+')neg=*s++=='-';
    if((base==0||base==16)&&s[0]=='0'&&(s[1]|32)=='x'){s+=2;base=16;}else if(base==0)base=*s=='0'?8:10;
    u64 v=0;int any=0;for(;;s++){int c=lc(*s),d=c>='0'&&c<='9'?c-'0':c>='a'&&c<='z'?c-'a'+10:99;if(d>=base)break;v=v*base+d;any=1;}
    if(end)*end=(char*)(any?s:s0);return neg?-v:v;}
double kstrtod(const char*s,char**end){const char*s0=s;while(*s==' '||(*s>=9&&*s<=13))s++;int neg=0;if(*s=='-'||*s=='+')neg=*s++=='-';
    long double v=0;int any=0,e=0;for(;*s>='0'&&*s<='9';s++,any=1)v=v*10+(*s-'0');
    if(*s=='.'){s++;for(;*s>='0'&&*s<='9';s++,any=1){v=v*10+(*s-'0');e--;}}
    if(any&&(*s|32)=='e'){char*q;const char*t=s+1;if((*t>='0'&&*t<='9')||((*t=='-'||*t=='+')&&t[1]>='0'&&t[1]<='9')){e+=kstrtol(t,&q,10);s=q;}}
    if(e)v=e<0?v/p10(-e):v*p10(e);if(end)*end=(char*)(any?s:s0);return neg?-v:v;}
void dtoa_short(double v,char*o,int isf){ // Java's Double.toString / Float.toString
    if(v!=v){strlcpy(o,"NaN",9);return;} if(v<0||1/v<0){*o++='-';v=-v;} if(v>1.7976931348623157e308){strlcpy(o,"Infinity",9);return;} if(v==0){strlcpy(o,"0.0",9);return;}
    char b[64];int e=0,p;for(p=0;p<17;p++){int k=expo(b,v,p,&e);addexp(b,k,e,'e');double r=kstrtod(b,0);if(isf?(float)r==(float)v:r==v)break;}
    if(v>=1e-3&&v<1e7){fixed(o,v,MAX(p-e,1));}
    else{int k=expo(b,v,MAX(p,1),&e);b[k]=0;ksnprintf(o,40,"%sE%d",b,e);}}

// ---- maths on the x87 unit
double ksqrt(double x){asm("sqrtsd %0,%0":"+x"(x));return x;}
double ksin(double x){long double r=x;asm("fsin":"+t"(r));return r;}
double kcos(double x){long double r=x;asm("fcos":"+t"(r));return r;}
double ktan(double x){return ksin(x)/kcos(x);}
double katan2(double y,double x){long double r;asm("fpatan":"=t"(r):"0"((long double)x),"u"((long double)y):"st(1)");return r;}
static long double log2l_(long double x){long double r;asm("fyl2x":"=t"(r):"0"(x),"u"(1.0L):"st(1)");return r;}
static long double exp2l_(long double x){if(x>16384)return 1e4932L*10;if(x<-16440)return 0;long double r;asm("fld %%st; frndint; fsub %%st,%%st(1); fxch; f2xm1; fld1; faddp; fscale; fstp %%st(1)":"=t"(r):"0"(x):"st(7)");return r;}
double klogn(double x){return log2l_(x)*0.693147180559945309417232121458L;}
double kexp(double x){return exp2l_(x*1.44269504088896340735992468100L);}
double kfloor(double x){if(!(x>-9e15&&x<9e15))return x;double t=(double)(i64)x;return t>x?t-1:t;}
double kceil(double x){return -kfloor(-x);}
double kfmod(double x,double y){long double r=x;if(y==0)return 0.0/0.0;asm("1: fprem; fnstsw %%ax; testb $4,%%ah; jnz 1b":"+t"(r):"u"((long double)y):"ax","cc");return r;}
double kpow(double x,double y){
    if(y==0||x==1)return 1; if(kfloor(y)==y&&y<65&&y>-65){int n=y<0?-y:y;long double r=1,b=x;for(;n;n>>=1,b*=b)if(n&1)r*=b;return y<0?1/r:r;}
    if(x==0)return y>0?0:1/x; if(x<0){if(kfloor(y)!=y)return 0.0/0.0;double r=exp2l_(y*log2l_(-x));return kfmod(y,2)?-r:r;}
    return exp2l_(y*log2l_(x));}

// ---- DEFLATE
typedef struct{const u8*in;size_t n,p;u32 bits;int nb;int err;}Bits;
static int bit(Bits*b,int n){while(b->nb<n){if(b->p>=b->n){b->err=1;b->bits|=0;b->nb+=8;}else{b->bits|=(u32)b->in[b->p++]<<b->nb;b->nb+=8;}}int v=b->bits&((1u<<n)-1);b->bits>>=n;b->nb-=n;return v;}
typedef struct{u16 cnt[16],sym[288];}Huff;
static void mk(Huff*h,const u8*len,int n){u16 o[16];memset(h->cnt,0,32);for(int i=0;i<n;i++)h->cnt[len[i]]++;h->cnt[0]=0;o[1]=0;for(int i=1;i<15;i++)o[i+1]=o[i]+h->cnt[i];for(int i=0;i<n;i++)if(len[i])h->sym[o[len[i]]++]=i;}
static int sym(Bits*b,Huff*h){int c=0,f=0,i=0;for(int l=1;l<16;l++){c|=bit(b,1);int n=h->cnt[l];if(c-n<f)return h->sym[i+c-f];i+=n;f=(f+n)<<1;c<<=1;}b->err=1;return 0;}
// inflate_raw2 also reports the input bytes used; returns 0, -1 (bad data), -2 (output full) or -3 (input ended too soon)
int inflate_raw2(const u8*in,size_t n,u8*out,size_t cap,size_t*outn,size_t*used){
    static const u16 lb[]={3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258},db[]={1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577};
    static const u8 le[]={0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0},de[]={0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13},ord[]={16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15};
    Bits b={in,n,0,0,0,0};size_t o=0;int last;Huff L,Ds;
    do{last=bit(&b,1);int t=bit(&b,2);
        if(t==0){if(b.err)return -3;b.bits=0;b.nb=0;if(b.p+4>n)return -3;u32 l=in[b.p]|in[b.p+1]<<8;b.p+=4;if(o+l>cap)return -2;if(b.p+l>n)return -3;memcpy(out+o,in+b.p,l);o+=l;b.p+=l;continue;}
        if(t==3)return -1; u8 len[320];
        if(t==1){for(int i=0;i<288;i++)len[i]=i<144?8:i<256?9:i<280?7:8;mk(&L,len,288);memset(len,5,30);mk(&Ds,len,30);}
        else{int nl=bit(&b,5)+257,nd=bit(&b,5)+1,nc=bit(&b,4)+4;memset(len,0,19);for(int i=0;i<nc;i++)len[ord[i]]=bit(&b,3);mk(&L,len,19);
            for(int i=0;i<nl+nd;){int s=sym(&b,&L);if(b.err)return b.p>=n?-3:-1;if(s<16)len[i++]=s;else{int v=0,r;if(s==16){if(!i)return -1;v=len[i-1];r=3+bit(&b,2);}else r=s==17?3+bit(&b,3):11+bit(&b,7);if(i+r>nl+nd)return -1;while(r--)len[i++]=v;}}
            Huff t2;mk(&t2,len,nl);mk(&Ds,len+nl,nd);L=t2;}
        for(;;){int s=sym(&b,&L);if(b.err)return b.p>=n?-3:-1;if(s<256){if(o>=cap)return -2;out[o++]=s;}else if(s==256)break;else{s-=257;if(s>28)return -1;int l=lb[s]+bit(&b,le[s]);s=sym(&b,&Ds);if(b.err)return b.p>=n?-3:-1;if(s>29)return -1;u32 d=db[s]+bit(&b,de[s]);if(b.err)return -3;if(d>o)return -1;if(o+l>cap)return -2;for(;l--;o++)out[o]=out[o-d];}}
    }while(!last&&!b.err);
    if(outn)*outn=o;if(used)*used=b.p-b.nb/8;return b.err?(b.p>=n?-3:-1):0;}
int inflate_raw(const u8*in,size_t n,u8*out,size_t cap,size_t*outn){int r=inflate_raw2(in,n,out,cap,outn,0);return r?-1:0;}
int inflate_zlib(const u8*in,size_t n,u8*out,size_t cap,size_t*outn){return n<2||(in[0]&15)!=8?-1:inflate_raw(in+2,n-2,out,cap,outn);}
