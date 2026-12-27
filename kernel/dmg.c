// .dmg files: UDIF container (raw, zero, ADC, zlib, bzip2), HFS+ catalogue, and a small folder window.
#include "kernel.h"
static u16 b16(const u8*p){return p[0]<<8|p[1];} static u32 b32(const u8*p){return (u32)b16(p)<<16|b16(p+2);} static u64 b64(const u8*p){return (u64)b32(p)<<32|b32(p+4);}
static int un_adc(const u8*in,size_t n,u8*out,size_t cap){size_t i=0,o=0;while(i<n&&o<cap){int c=in[i];if(c&0x80){u32 l=(c&0x7F)+1;if(i+1+l>n||o+l>cap)return -1;memcpy(out+o,in+i+1,l);o+=l;i+=l+1;}
        else{u32 l,d;if(c&0x40){if(i+3>n)return -1;l=(c&0x3F)+4;d=in[i+1]<<8|in[i+2];i+=3;}else{if(i+2>n)return -1;l=((c&0x3F)>>2)+3;d=(c&3)<<8|in[i+1];i+=2;}d++;if(d>o||o+l>cap)return -1;for(;l--;o++)out[o]=out[o-d];}}return 0;}
typedef struct{const u8*p;size_t n,i;u32 b;int k,err;}BB;
static u32 bb(BB*b,int n){u32 v=0;while(n--){if(!b->k){if(b->i>=b->n){b->err=1;return 0;}b->b=b->p[b->i++];b->k=8;}v=v<<1|(b->b>>--b->k&1);}return v;}
static int un_bz2(const u8*in,size_t n,u8*out,size_t cap){BB b={in,n,0,0,0,0};size_t o=0;if(n<14||memcmp(in,"BZh",3))return -1;u32 max=(in[3]-'0')*100000;b.i=4;u32*tt=kmalloc(max*4+4);u8*sel=kmalloc(18010);
    struct{int lim[22],base[22],minl;u16 perm[258];}*T=kmalloc(sizeof*T*6);int rc=-1;
    for(;;){u32 h=bb(&b,24),l=bb(&b,24);bb(&b,32);if(b.err)break;if(h==0x177245&&l==0x385090){rc=0;break;}if(h!=0x314159||l!=0x265359)break;bb(&b,1);u32 orig=bb(&b,24);
        u8 map[256];int nu=0;u32 g=bb(&b,16);for(int i=0;i<16;i++)if(g>>(15-i)&1){u32 m=bb(&b,16);for(int j=0;j<16;j++)if(m>>(15-j)&1)map[nu++]=i*16+j;}if(!nu)break;
        int al=nu+2,ng=bb(&b,3),ns=bb(&b,15);if(ng<2||ng>6||ns<1||ns>18002)break;u8 mt[6]={0,1,2,3,4,5};int bad=0;for(int i=0;i<ns&&!bad;i++){int j=0;while(bb(&b,1))if(++j>=ng){bad=1;break;}if(bad)break;u8 v=mt[j];for(;j;j--)mt[j]=mt[j-1];mt[0]=sel[i]=v;}if(bad)break;
        for(int t=0;t<ng&&!bad;t++){u8 len[258];int c=bb(&b,5);for(int i=0;i<al;i++){while(bb(&b,1)){c+=bb(&b,1)?-1:1;if(c<1||c>20||b.err){bad=1;break;}}if(bad||c<1||c>20){bad=1;break;}len[i]=c;}if(bad)break;int p=0,code=0;T[t].minl=1;for(int L=1;L<=20;L++){T[t].base[L]=p-code;int cnt=0;for(int i=0;i<al;i++)if(len[i]==L){T[t].perm[p++]=i;cnt++;}code+=cnt;T[t].lim[L]=code-1;if(!cnt)T[t].lim[L]=code-1;code<<=1;}T[t].lim[21]=0x7FFFFFFF;}
        if(bad)break;for(int i=0;i<nu;i++);u8 mtf[256];memcpy(mtf,map,nu);u32 cnt[256];memset(cnt,0,1024);u32 nb=0;int gi=0,left=0,t=0;u32 run=0,rb=1;
        for(;;){if(!left){if(gi>=ns){bad=1;break;}t=sel[gi++];left=50;}left--;int L=0,code=0;do{code=code<<1|bb(&b,1);L++;}while(L<21&&(L>20?0:code>T[t].lim[L]));if(L>20||b.err||code+T[t].base[L]<0||code+T[t].base[L]>=al){bad=1;break;}int s=T[t].perm[code+T[t].base[L]];
            if(s<2){run+=rb<<s;rb<<=1;if(run>max){bad=1;break;}continue;}if(run){if(nb+run>max){bad=1;break;}cnt[mtf[0]]+=run;while(run--)tt[nb++]=mtf[0];run=0;rb=1;}if(s==al-1)break;if(nb>=max){bad=1;break;}int j=s-1;u8 v=mtf[j];memmove(mtf+1,mtf,j);mtf[0]=v;cnt[v]++;tt[nb++]=v;}
        if(bad||orig>=nb)break;u32 s=0,cf[256];for(int i=0;i<256;i++){cf[i]=s;s+=cnt[i];}for(u32 i=0;i<nb;i++)tt[cf[tt[i]&255]++]|=i<<8;u32 p=tt[orig]>>8;int rep=0,last=-1;for(u32 i=0;i<nb;i++){u32 e=tt[p];int ch=e&255;p=e>>8;if(rep==4){if(o+ch>cap){bad=1;break;}memset(out+o,last,ch);o+=ch;rep=0;last=-1;continue;}if(ch==last)rep++;else rep=1,last=ch;if(o>=cap){bad=1;break;}out[o++]=ch;}if(bad)break;}
    kfree(tt);kfree(sel);kfree(T);return rc;}
static int b64v(int c){return c>='A'&&c<='Z'?c-'A':c>='a'&&c<='z'?c-'a'+26:c>='0'&&c<='9'?c-'0'+52:c=='+'?62:c=='/'?63:-1;}
static u8*unpack(const u8*d,u64 n,u64*out){
    if(n<512||memcmp(d+n-512,"koly",4)){*out=n;return (u8*)d;}
    const u8*k=d+n-512;u64 df=b64(k+0x18),xo=b64(k+0xD8),xl=b64(k+0xE0),sc=b64(k+0x1EC);if(xo+xl>n||xo+xl<xo||sc>(1ull<<22))app_die("This disk image is damaged or larger than 2 GB.");
    u8*img=kmalloc(sc*512+512);memset(img,0,sc*512);char*x=kmalloc(xl+1);memcpy(x,d+xo,xl);x[xl]=0;char*p=strstr(x,"<key>blkx</key>");if(!p)app_die("This disk image has no block table (it may be encrypted).");char*end=strstr(p,"</array>");
    while(p&&(p=strstr(p,"<data>"))&&(!end||p<end)){p+=6;u8*m=kmalloc(xl);size_t mn=0;u32 acc=0;int nb=0;for(;*p&&*p!='<';p++){int v=b64v(*p);if(v<0)continue;acc=acc<<6|v;nb+=6;if(nb>=8){nb-=8;m[mn++]=acc>>nb;}}
        if(mn>=204&&!memcmp(m,"mish",4)){u64 s0=b64(m+8);u32 c=b32(m+200);for(u32 i=0;i<c&&204+(i+1)*40ull<=mn;i++){const u8*e=m+204+i*40;u32 t=b32(e);u64 s=s0+b64(e+8),l=b64(e+16),co=df+b64(e+24),cl=b64(e+32);if(t==0xFFFFFFFF)break;if(t==0x7FFFFFFE||t==0||t==2)continue;if(s+l>sc||s+l<s||co+cl>n||co+cl<co)app_die("This disk image is damaged.");u8*o=img+s*512;int r=0;
            if(t==1)memcpy(o,d+co,MIN(cl,l*512));else if(t==0x80000004)r=un_adc(d+co,cl,o,l*512);else if(t==0x80000005)r=inflate_zlib(d+co,cl,o,l*512,0);else if(t==0x80000006)r=un_bz2(d+co,cl,o,l*512);else app_die("This disk image uses %s compression, which TriOS cannot read yet.",t==0x80000007?"LZFSE":t==0x80000008?"LZMA":"an unknown");
            if(r)app_die("This disk image is damaged (a block failed to unpack).");}}kfree(m);}
    kfree(x);*out=sc*512;return img;}
// ---- HFS+
typedef struct{u32 id,parent;int dir;const u8*fork;char name[96];}Node;
typedef struct{u8*img;u64 n;const u8*vol;u32 bs;Node*nd;int cnt;char label[96];}Vol;
static u8*fork_read(Vol*v,const u8*f,u64*sz){u64 l=b64(f),o=0;if(l>v->n)app_die("This disk image is damaged.");u8*r=kmalloc(l+1);for(int i=0;i<8&&o<l;i++){u64 s=(u64)b32(f+16+i*8)*v->bs,c=(u64)b32(f+20+i*8)*v->bs;c=MIN(c,l-o);if((u64)(v->vol-v->img)+s+c>v->n)app_die("This disk image is damaged.");memcpy(r+o,v->vol+s,c);o+=c;}if(o<l)app_die("A file in this disk image is too fragmented for TriOS.");r[l]=0;*sz=l;return r;}
static void mount(Vol*v,u8*img,u64 n){v->img=img;v->n=n;u64 off=~0ull;for(u64 o=0;o+1536<n&&o<(8u<<20);o+=512){u8*h=img+o+1024;if((!memcmp(h,"H+\0\4",4)||!memcmp(h,"HX\0\5",4))){off=o;break;}}
    if(off==~0ull){for(u64 o=0;o+64<n&&o<(8u<<20);o+=512)if(!memcmp(img+o+32,"NXSB",4))app_die("This disk image uses Apple's APFS file system. TriOS reads HFS+ images only.");app_die("No Mac file system was found in this disk image.");}
    v->vol=img+off;const u8*h=v->vol+1024;v->bs=b32(h+40);if(v->bs<512||v->bs>65536||(v->bs&(v->bs-1)))app_die("This disk image is damaged.");u64 cn;u8*c=fork_read(v,h+272,&cn);if(cn<512)app_die("This disk image is damaged.");u32 ns=b16(c+32),leaf=b32(c+24);if(ns<512||cn/ns==0)app_die("This disk image is damaged.");
    int cap=256;v->nd=kmalloc(cap*sizeof(Node));strlcpy(v->label,"Disk image",96);for(u32 guard=0;leaf&&(u64)(leaf+1)*ns<=cn&&guard<cn/ns;guard++){u8*nd=c+(u64)leaf*ns;int nr=b16(nd+10);if(nr>(int)(ns-14)/2)break;
        for(int i=0;i<nr;i++){u32 o=b16(nd+ns-2-2*i);if(o+8>ns)continue;u8*k=nd+o;u32 kl=b16(k),pa=b32(k+2);int nl=b16(k+6);u8*r=k+2+kl+(kl&1);if(r+12>nd+ns||nl>255||k+8+nl*2>nd+ns)continue;int t=b16(r);if(t!=1&&t!=2)continue;if(t==2&&r+168>nd+ns)continue;if(v->cnt==cap){cap*=2;v->nd=krealloc(v->nd,cap*sizeof(Node));}
            Node*q=&v->nd[v->cnt++];q->id=b32(r+8);q->parent=pa;q->dir=t==1;q->fork=t==2?r+88:0;u16 w[257];for(int j=0;j<nl;j++)w[j]=b16(k+8+j*2);w[nl]=0;char*u=w2u(w);strlcpy(q->name,u,96);kfree(u);if(t==1&&q->id==2)strlcpy(v->label,q->name,96);}
        leaf=b32(nd);}}
static Node*child(Vol*v,u32 pa,const char*nm){for(int i=0;i<v->cnt;i++)if(v->nd[i].parent==pa&&v->nd[i].id!=2&&(!nm||!stricmp(v->nd[i].name,nm)))return &v->nd[i];return 0;}
static int ends(const char*s,const char*e){size_t a=strlen(s),b=strlen(e);return a>=b&&!stricmp(s+a-b,e);}
static int macho(const u8*d,u64 n){return n>64&&(*(u32*)d==0xFEEDFACF||b32(d)==0xCAFEBABE||*(u32*)d==0xFEEDFACE);}
typedef struct{u8*d;u64 n;char name[48];}Job;
static void run_job(void*a){Job j=*(Job*)a;kfree(a);u8*d=kmalloc(j.n);memcpy(d,j.d,j.n);kfree(j.d);run_macho(d,j.n,j.name,j.name);}
static void start(Vol*v,Node*x,const char*nm){u64 n;u8*d=fork_read(v,x->fork,&n);if(!macho(d,n)){kfree(d);msgbox(nm,"This file is not a Mac program.",0);return;}Task*c=cur;cur=&tasks[0];Job*j=kmalloc(sizeof*j);j->d=kmalloc(n);cur=c;memcpy(j->d,d,n);j->n=n;kfree(d);strlcpy(j->name,nm,48);char*e=strrchr(j->name,'.');if(e&&!stricmp(e,".app"))*e=0;task_new(j->name,run_job,j,1);}
static void start_app(Vol*v,Node*app){Node*ct=child(v,app->id,"Contents");char ex[96]="";if(ct){Node*pl=child(v,ct->id,"Info.plist");if(pl&&pl->fork){u64 n;u8*d=fork_read(v,pl->fork,&n);char*p=strstr((char*)d,"<key>CFBundleExecutable</key>");if(p&&(p=strstr(p,"<string>"))){p+=8;char*e=strchr(p,'<');if(e)strlcpy(ex,p,MIN((size_t)(e-p)+1,sizeof ex));}kfree(d);}
        Node*mo=child(v,ct->id,"MacOS");if(mo){Node*x=ex[0]?child(v,mo->id,ex):0;if(!x)x=child(v,mo->id,0);if(x&&x->fork){start(v,x,app->name);return;}}}msgbox(app->name,"This app bundle has no program inside it.",0);}
extern void icon_draw(Surf*,int,int,int,const char*,u32,int);
void open_dmg(void*a){File*f=a;Vol v={0};u64 n;u8*img=unpack(f->data,f->size,&n);mount(&v,img,n);
    Win*w=win_create(v.label,520,320,0x9AA3AF);u32 dir=2;int sel=-1;u64 t0=0;
    for(;;){Node*it[64];int k=0;for(int i=0;i<v.cnt&&k<64;i++){Node*q=&v.nd[i];if(q->parent==dir&&q->id!=2&&q->name[0]!='.'&&q->name[0]&&strncmp(q->name,"HFS+ Private",12))it[k++]=q;}
        g_fill(&w->s,0,0,w->w,w->h,0xF4F5F2);g_fill(&w->s,0,0,w->w,28,0xE2E6E9);char b[160];ksnprintf(b,160,dir==2?"%d item%s in %s":"%d item%s   (Backspace: up)",k,k==1?"":"s",v.label);g_text(&w->s,12,5,b,0x46525F,F_UI);
        for(int i=0;i<k;i++)icon_draw(&w->s,14+i%5*100,40+i/5*94,it[i]->dir?(ends(it[i]->name,".app")?5:6):4,it[i]->name,i==sel?0xFFFFFF:0x1B2430,i==sel);if(!k)g_text(&w->s,24,60,"This folder is empty.",0x46525F,F_UI);win_dirty(w);
        Event e;win_wait(w,&e,~0ull);if(e.type==EV_CLOSE)return;if(e.type==EV_KEY&&e.ch=='\b'&&dir!=2)for(int i=0;i<v.cnt;i++)if(v.nd[i].dir&&v.nd[i].id==dir){dir=v.nd[i].parent;sel=-1;break;}
        int go=-1;if(e.type==EV_KEY&&e.ch=='\r')go=sel;if(e.type==EV_DOWN){int h=e.x>=14&&e.y>=40?(e.y-40)/94*5+(e.x-14)/100:-1;if(h>=k||e.x>=514)h=-1;if(h>=0&&h==sel&&ticks-t0<600)go=h;sel=h;t0=ticks;}
        if(go>=0){t0=0;Node*x=it[go];if(x->dir&&ends(x->name,".app"))start_app(&v,x);else if(x->dir){dir=x->id;sel=-1;}else{u64 m;u8*d=fork_read(&v,x->fork,&m);if(macho(d,m))start(&v,x,x->name);else{char*t=kmalloc(1000);strlcpy(t,(char*)d,1000);msgbox(x->name,t,0);kfree(t);}kfree(d);}}}}
