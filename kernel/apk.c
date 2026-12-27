// .apk container: ZIP, binary XML, resource table, start-up.
#include "vm.h"
static u16 r16(const u8*p){return p[0]|p[1]<<8;} static u32 r32(const u8*p){return r16(p)|(u32)r16(p+2)<<16;}
u8*zip_get(const char*nm,u64*out){const u8*z=VM->zip;u64 n=VM->zn;if(n<22)return 0;u64 e=n-22;while(e>0&&r32(z+e)!=0x06054b50&&n-e<66000)e--;if(r32(z+e)!=0x06054b50)return 0;u32 c=r16(z+e+10);u64 p=r32(z+e+16);u32 l=strlen(nm);
    for(u32 i=0;i<c&&p+46<=n&&r32(z+p)==0x02014b50;i++){u32 nl=r16(z+p+28);if(p+46+nl>n)return 0;if(nl==l&&!memcmp(z+p+46,nm,l)){u32 m=r16(z+p+10),cs=r32(z+p+20),us=r32(z+p+24);u64 h=r32(z+p+42);if(h+30>n)return 0;h+=30+r16(z+h+26)+r16(z+h+28);if(h+cs>n||us>(256u<<20))return 0;u8*o=kmalloc(us+8);
            if(m==0){if(us>cs)return 0;memcpy(o,z+h,us);}else if(m!=8||inflate_raw(z+h,cs,o,us,0)){kfree(o);return 0;}*out=us;return o;}p+=46+nl+r16(z+p+30)+r16(z+p+32);}
    return 0;}
// string pools are shared by XML and the resource table
static char**pool(const u8*c,u64 max,u32*ns){u32 n=r32(c+8),fl=r32(c+16),so=r32(c+20),sz=r32(c+4);*ns=0;if(sz>max||n>sz/4||28+n*4ull>sz)return 0;char**r=kzalloc((n+1)*8);for(u32 i=0;i<n;i++){u64 o=(u64)so+r32(c+28+i*4);r[i]="";if(o+2>=sz)continue;const u8*s=c+o;
        if(fl&0x100){s+=*s&0x80?2:1;u32 l=*s++;if(l&0x80)l=(l&127)<<8|*s++;if(s+l>c+sz)continue;char*q=kmalloc(l+1);memcpy(q,s,l);q[l]=0;r[i]=q;}else{u32 l=r16(s);s+=2;if(l&0x8000){l=(l&0x7FFF)<<16|r16(s);s+=2;}if(s+l*2ull>c+sz)continue;u16*w=kmalloc(l*2+2);memcpy(w,s,l*2);w[l]=0;r[i]=w2u(w);kfree(w);}}*ns=n;return r;}
int xml_open(Xml*x,u8*d,u64 n){memset(x,0,sizeof*x);x->d=d;x->n=n;if(n<36||r16(d)!=3)return 0;x->p=8;return 1;}
static const char*xs(Xml*x,u32 i){return i<x->ns?x->sp[i]:"";}
int xml_next(Xml*x){while(x->p+16<=x->n){u8*c=x->d+x->p;u32 t=r16(c),sz=r32(c+4);if(sz<8||x->p+sz>x->n)return 0;x->p+=sz;if(t==1&&!x->sp)x->sp=pool(c,sz,&x->ns);if(t==0x103)return 2;
        if(t==0x102){x->name=xs(x,r32(c+20));u32 as=r16(c+24),az=r16(c+26),k=r16(c+28);x->na=0;for(u32 i=0;i<k&&x->na<64&&16+as+(i+1)*az<=sz&&az>=20;i++){u8*a=c+16+as+i*az;Attr*o=&x->at[x->na++];o->name=xs(x,r32(a+4));o->type=a[15];o->data=r32(a+16);o->str=o->type==3?xs(x,o->data):r32(a+8)!=~0u?xs(x,r32(a+8)):0;}return 1;}}return 0;}
static char**rsp;static u32 rns;
const char*res_str(u32 i){return i<rns?rsp[i]:"";}
int res_get(u32 id,Res*o){const u8*d=VM->arsc;u64 n=VM->arscn;for(int hop=0;hop<8;hop++){int best=-1;for(u64 p=12;d&&p+8<=n;){const u8*c=d+p;u32 t=r16(c),sz=r32(c+4);if(sz<8||p+sz>n)break;if(t==0x200&&r32(c+8)==id>>24){for(u64 q=r16(c+2);q+20<=sz;){const u8*k=c+q;u32 kt=r16(k),ks=r32(k+4);if(ks<8||q+ks>sz)break;
                    if(kt==0x201&&k[8]==(id>>16&255)){u32 cnt=r32(k+12),es=r32(k+16),e=id&0xFFFF,off=~0u,hs=r16(k+2);if(k[9]&1){for(u32 i=0;i<cnt&&hs+i*4+4<=ks;i++)if(r16(k+hs+i*4)==e)off=r16(k+hs+i*4+2)*4;}else if(k[9]&2){if(e<cnt&&r16(k+hs+e*2)!=0xFFFF)off=r16(k+hs+e*2)*4;}else if(e<cnt&&hs+e*4+4<=ks)off=r32(k+hs+e*4);
                        if(off!=~0u&&(u64)es+off+16<=ks){const u8*en=k+es+off;u32 cs=r32(k+20);int sc=1;for(u32 i=4;i<cs&&i<64;i++)if(k[20+i]&&i!=14&&i!=15&&i!=24&&i!=25)sc=0;if(!sc&&k[20+8])sc=-1;/* other language */if(sc>best||best<0){if(r16(en+2)&8){o->type=r16(en+2)>>8;o->data=r32(en+4);best=MAX(sc,0);}else if(!(r16(en+2)&1)){o->type=en[11];o->data=r32(en+12);best=MAX(sc,0);}}}}q+=ks;}}p+=sz;}
        if(best<0)return 0;if(o->type!=1)return 1;id=o->data;}return 0;}
const char*res_string(u32 id){Res r;return res_get(id,&r)&&r.type==3?res_str(r.data):0;}
static int has_native(void){const u8*z=VM->zip;u64 n=VM->zn;if(n<22)return 0;u64 e=n-22;while(e>0&&r32(z+e)!=0x06054b50&&n-e<66000)e--;if(r32(z+e)!=0x06054b50)return 0;u32 c=r16(z+e+10);u64 p=r32(z+e+16);for(u32 i=0;i<c&&p+46<=n&&r32(z+p)==0x02014b50;i++){u32 l=r16(z+p+28);if(p+46+l>n)return 0;if(l>7&&!memcmp(z+p+46,"lib/",4)&&!memcmp(z+p+46+l-3,".so",3))return 1;p+=46+l+r16(z+p+30)+r16(z+p+32);}return 0;}
Cls*launcher(void){u64 n;u8*d=zip_get("AndroidManifest.xml",&n);Xml x;if(!d||!xml_open(&x,d,n))app_die("This .apk has no readable AndroidManifest.xml.");char act[200]="",pkg[128]="",first[200]="";int depth=0,ad=0,ismain=0,k;
    while((k=xml_next(&x))){if(k==2){if(depth==ad)ad=0;depth--;continue;}depth++;const char*nm=0,*tg=0;for(int i=0;i<x.na;i++){if(!strcmp(x.at[i].name,"name"))nm=x.at[i].str;if(!strcmp(x.at[i].name,"targetActivity"))tg=x.at[i].str;if(!strcmp(x.name,"manifest")&&!strcmp(x.at[i].name,"package"))strlcpy(pkg,x.at[i].str?x.at[i].str:"",128);
            if(!strcmp(x.name,"application")&&!strcmp(x.at[i].name,"label")){const char*l=x.at[i].type==1?res_string(x.at[i].data):x.at[i].str;if(l&&*l)strlcpy(cur->name,l,48);}}
        if((!strcmp(x.name,"activity")||!strcmp(x.name,"activity-alias"))&&nm){ad=depth;strlcpy(act,tg?tg:nm,200);if(!first[0])strlcpy(first,act,200);}if(ad&&!ismain&&nm&&!strcmp(x.name,"action")&&!strcmp(nm,"android.intent.action.MAIN")){ismain=1;strlcpy(first,act,200);}}
    if(!first[0])app_die("This .apk has no screen to open.");VM->pkg=kstrdup(pkg);char f[400];ksnprintf(f,400,"L%s%s%s;",first[0]=='.'||!strchr(first,'.')?pkg:"",first[0]!='.'&&!strchr(first,'.')?".":"",first);for(char*p=f;*p;p++)if(*p=='.')*p='/';return cls_get(f);}
void run_apk(void*a){File*f=a;cur->os=kzalloc(sizeof(Vm));cur->os_kind=3;Vm*v=VM;v->zip=f->data;v->zn=f->size;v->vs=kmalloc(8*200000);v->limit=8<<20;v->budget=5000;
    char nm[32]="classes.dex";for(int i=2;;i++){u64 n;u8*d=zip_get(nm,&n);if(!d)break;if(!dex_load(d,n))app_die("The program code in this .apk is damaged.");ksnprintf(nm,32,"classes%d.dex",i);}if(!v->dexes)app_die("This .apk contains no program code.");
    v->arsc=zip_get("resources.arsc",&v->arscn);if(v->arsc){u64 p=r16(v->arsc+2);if(p+28<v->arscn&&r16(v->arsc+p)==1)rsp=pool(v->arsc+p,v->arscn-p,&rns);}
    char***keep=kmalloc(16);keep[0]=rsp;Cls*c=launcher();if(c->builtin)app_die("The start screen class is missing from this .apk.");if(has_native()&&!msgbox(cur->name,"Part of this app is written for a phone's ARM processor, which TriOS cannot run. Most games are like this and will not work.\n\nTry to open it anyway?",4))return;Obj*o=obj_new(c);v->acts[v->na++]=o;ui_main(o);}
