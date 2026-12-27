// Dalvik bytecode: class linking, garbage collector, interpreter.
#include "vm.h"
static u16 r16(const u8*p){return p[0]|p[1]<<8;} static u32 r32(const u8*p){return r16(p)|(u32)r16(p+2)<<16;}
static u32 ul(const u8**p){u32 v=0;for(int s=0;s<35;s+=7){u8 b=*(*p)++;v|=(u32)(b&127)<<s;if(!(b&128))break;}return v;}
static i32 sl(const u8**p){i32 v=0;int s=0;u8 b;do{b=*(*p)++;v|=(u32)(b&127)<<s;s+=7;}while((b&128)&&s<35);if(s<32&&(b&64))v|=-(1<<s);return v;}
static const char*dstr(Dex*x,u32 i){if(i>=x->ns)return "";const u8*p=x->d+x->sid[i];ul(&p);return (const char*)p;}
static const char*dtype(Dex*x,u32 i){return i<x->nt?dstr(x,x->tid[i]):"";}
// ---- garbage collector: conservative mark and sweep
#define HDR sizeof(Obj)
static u64*set;static u64 setm;
static Obj*lookup(u64 a){if(a&15||a<0x100000||a>>32)return 0;for(u64 h=(a>>4)*0x9E3779B1u&setm;set[h];h=(h+1)&setm)if(set[h]==a)return (Obj*)a;return 0;}
static Obj**mstk;static u64 msp,mcap;
static void mark1(u64 a){Obj*o=lookup(a);if(!o)o=lookup(a-HDR);if(!o||o->mark)return;o->mark=1;if(o->kind>=3)return;if(o->kind==1&&o->esz<8&&!(o->pad))return;if(msp==mcap){mcap*=2;mstk=krealloc(mstk,mcap*8);}mstk[msp++]=o;}
static u64 osize(Obj*o){return o->kind==1?(u64)o->n*o->esz:o->kind==4?o->n*2ull:o->kind==0?o->n*8ull:o->n;}
static void scan(const void*p,u64 n){for(const up*q=p,*e=q+n/sizeof(up);q<e;q++)mark1(*q);while(msp){Obj*o=mstk[--msp];for(const up*q=(up*)o->f,*e=q+osize(o)/sizeof(up);q<e;q++)mark1(*q);}}
__attribute__((noinline)) static void gc(void){Vm*v=VM;__builtin_unwind_init();u64 cap=1024;while(cap<v->nobj*2+16)cap*=2;setm=cap-1;set=kzalloc(cap*8);for(Obj*o=v->objs;o;o=o->next){o->mark=0;u64 h=((u64)o>>4)*0x9E3779B1u&setm;while(set[h])h=(h+1)&setm;set[h]=(u64)o;}
    mcap=1024;msp=0;mstk=kmalloc(mcap*8);up sp;asm volatile(W("mov %%esp,%0","mov %%rsp,%0"):"=r"(sp));scan((void*)sp,(u64)cur->kstack+512*1024-sp);scan(v->vs,v->sp*8);scan(v,sizeof*v);for(int i=0;i<1024;i++)for(Cls*c=v->hash[i];c;c=c->next){if(c->st)scan(c->st,c->nst*8);scan(&c->mirror,sizeof(up));}for(Dex*x=v->dexes;x;x=x->next)scan(x->strs,x->ns*sizeof(up));
    u64 live=0,k=0;for(Obj**p=&v->objs;*p;){Obj*o=*p;if(o->mark){live+=osize(o)+64;k++;p=&o->next;}else{*p=o->next;kfree(o);}}kfree(set);kfree(mstk);v->bytes=live;v->nobj=k;v->limit=live*2+(8<<20);}
Obj*gc_new(u64 n,int kind,Cls*c){Vm*v=VM;if(n>(256u<<20))app_die("The app asked for too much memory.");Obj*o=kzalloc(HDR+n);o->next=v->objs;v->objs=o;o->kind=kind;o->cls=c;o->n=n;v->bytes+=n+64;v->nobj++;return o;}
void*raw_new(u64 n,int sc){return gc_new(n,sc?2:3,0)->f;}
Obj*obj_new(Cls*c){cls_init(c);Obj*o=gc_new(c->nslots*8,0,c);o->n=c->nslots;return o;}
static int esize(char t){return t=='Z'||t=='B'?1:t=='S'||t=='C'?2:t=='I'||t=='F'?4:8;}
Obj*arr_new(Cls*c,u32 n){int e=esize(c->desc[1]);Obj*o=gc_new((u64)n*e,1,c);o->n=n;o->esz=e;o->pad=c->desc[1]=='L'||c->desc[1]=='[';return o;}
Obj*str_u16(const u16*s,int n){Obj*o=gc_new(n*2ull,4,cls_get("Ljava/lang/String;"));o->n=n;if(s)memcpy(o->f,s,n*2);return o;}
Obj*str_new(const char*s){if(!s)return 0;int n=u2w(s,0,0);u16*w=kmalloc(n*2+2);u2w(s,w,n+1);Obj*o=str_u16(w,n);kfree(w);return o;}
char*cstr(Obj*o){if(!o)return "null";char*b=raw_new(o->n*3+1,0),*p=b;u16*w=UTF(o);for(u32 i=0;i<o->n;i++){u32 c=w[i];if(c>=0xD800&&c<0xDC00&&i+1<o->n)c=0x10000+((c-0xD800)<<10)+(w[++i]-0xDC00);p+=utf8_enc(c,p);}*p=0;return b;}
// ---- classes
static u32 hs(const char*s){u32 h=5381;while(*s)h=h*33^(u8)*s++;return h&1023;}
Cls*cls_get(const char*d){u32 h=hs(d);for(Cls*c=VM->hash[h];c;c=c->next)if(!strcmp(c->desc,d))return c;Cls*c=kzalloc(sizeof*c);c->desc=kstrdup(d);c->next=VM->hash[h];VM->hash[h]=c;c->builtin=1;c->state=2;c->nslots=1;
    if(*d=='['){c->elem=cls_get(d+1);c->super=cls_get("Ljava/lang/Object;");return c;}if(*d!='L'){return c;}
    char b[200];strlcpy(b,d+1,200);int l=strlen(b);if(l)b[l-1]=0;for(int i=0;bhier[i][0];i++)if(!strcmp(bhier[i][0],b)){char q[200];if(bhier[i][1]){ksnprintf(q,200,"L%s;",bhier[i][1]);c->super=cls_get(q);}if(bhier[i][2]){char t[300];strlcpy(t,bhier[i][2],300);char*p=t;c->ifc=kzalloc(64);while(p&&*p&&c->nifc<8){char*e=strchr(p,',');if(e)*e=0;ksnprintf(q,200,"L%s;",p);c->ifc[c->nifc++]=cls_get(q);p=e?e+1:0;}}return c;}
    if(strcmp(d,"Ljava/lang/Object;"))c->super=cls_get("Ljava/lang/Object;");c->builtin=2;return c;}
static const char*protosig(Dex*x,u32 pi,const char**sh){char b[1024];int n=1;b[0]='(';b[1]=0;if(pi>=x->np)return "()V";const u32*p=x->pid+pi*3;if(sh)*sh=dstr(x,p[0]);if(p[2]){const u8*t=x->d+p[2];u32 k=r32(t);for(u32 i=0;i<k;i++)n+=ksnprintf(b+n,1024-n,"%s",dtype(x,r16(t+4+i*2)));}n+=ksnprintf(b+n,1024-n,")%s",dtype(x,p[1]));return kstrdup(b);}
static u64 encval(Dex*x,const u8**p){u8 h=*(*p)++;int t=h&31,a=h>>5;u64 v=0;if(t==0x1F)return a;if(t==0x1E)return 0;if(t==0x1C){u32 n=ul(p);while(n--)encval(x,p);return 0;}for(int i=0;i<=a;i++)v|=(u64)*(*p)++<<(8*i);int bits=8*(a+1);
    if(t==0||t==2||t==4||t==6)v=(u64)((i64)(v<<(64-bits))>>(64-bits));if(t==0||t==2||t==4)v=(u32)v;if(t==0x10)v=(u32)(v<<(32-bits));if(t==0x11)v=v<<(64-bits);if(t==0x17){if(!x->strs[v])x->strs[v]=str_new(dstr(x,v));return (u64)x->strs[v];}return v;}
static void link_(Cls*c){if(c->state)return;c->state=1;Dex*x=c->dex;u32 sup=r32(c->def+8);if(sup!=~0u){c->super=cls_get(dtype(x,sup));link_(c->super);}if(r32(c->def+12)){const u8*t=x->d+r32(c->def+12);c->nifc=r32(t);c->ifc=kzalloc(c->nifc*8+8);for(int i=0;i<c->nifc;i++){c->ifc[i]=cls_get(dtype(x,r16(t+4+i*2)));link_(c->ifc[i]);}}
    c->nslots=c->super?c->super->nslots:1;u32 off=r32(c->def+24);if(!off)return;const u8*p=x->d+off;u32 sf=ul(&p),inf=ul(&p),dm=ul(&p),vm=ul(&p);c->nf=sf+inf;c->fl=kzalloc((c->nf+1)*sizeof(Fld));c->st=kzalloc(sf*8+8);c->nst=sf;u32 id=0;
    for(u32 i=0;i<sf+inf;i++){if(i==sf)id=0;id+=ul(&p);ul(&p);const u8*f=x->fid+id*8;c->fl[i]=(Fld){dstr(x,r32(f+4)),dtype(x,r16(f+2)),c,i<sf?(int)i:c->nslots++,i<sf};}
    c->nm=dm+vm;c->me=kzalloc((c->nm+1)*sizeof(Meth));id=0;for(u32 i=0;i<dm+vm;i++){if(i==dm)id=0;id+=ul(&p);u32 ac=ul(&p),co=ul(&p);const u8*m=x->mid+id*8;Meth*q=&c->me[i];q->cls=c;q->name=dstr(x,r32(m+4));q->sig=protosig(x,r16(m+2),&q->shorty);q->acc=ac;q->code=co?x->d+co:0;q->dex=x;}
    u32 sv=r32(c->def+28);if(sv){const u8*q=x->d+sv;u32 n=ul(&q);for(u32 i=0;i<n&&i<sf;i++)c->st[i]=encval(x,&q);}}
void cls_init(Cls*c){link_(c);if(c->state!=1)return;c->state=2;if(c->super)cls_init(c->super);for(int i=0;i<c->nm;i++)if(!strcmp(c->me[i].name,"<clinit>")){run_meth(&c->me[i],0,0);break;}}
int subclass(Cls*c,Cls*p){for(;c;c=c->super){link_(c);if(c==p)return 1;for(int i=0;i<c->nifc;i++)if(subclass(c->ifc[i],p))return 1;if(c->elem&&p->elem)return c->elem==p->elem||(c->elem->desc[0]!='I'&&subclass(c->elem,p->elem));}return p->desc[0]=='L'&&!strcmp(p->desc,"Ljava/lang/Object;");}
int dex_load(const u8*d,u64 n){if(n<112||memcmp(d,"dex\n",4))return 0;Dex*x=kzalloc(sizeof*x);x->d=d;x->n=n;x->ns=r32(d+56);x->nt=r32(d+64);x->np=r32(d+72);x->nfl=r32(d+80);x->nm=r32(d+88);x->nc=r32(d+96);u32 o[6];for(int i=0;i<6;i++)o[i]=r32(d+60+i*8);
    if(o[0]+x->ns*4ull>n||o[1]+x->nt*4ull>n||o[2]+x->np*12ull>n||o[3]+x->nfl*8ull>n||o[4]+x->nm*8ull>n||o[5]+x->nc*32ull>n)return 0;x->sid=(u32*)(d+o[0]);x->tid=(u32*)(d+o[1]);x->pid=(u32*)(d+o[2]);x->fid=d+o[3];x->mid=d+o[4];x->cid=d+o[5];x->strs=kzalloc(x->ns*8+8);x->types=kzalloc(x->nt*8+8);x->flds=kzalloc(x->nfl*8+8);x->mrefs=kzalloc((x->nm+1)*sizeof(MRef));x->next=VM->dexes;VM->dexes=x;
    for(u32 i=0;i<x->nc;i++){const u8*c=x->cid+i*32;const char*ds=dtype(x,r32(c));u32 h=hs(ds);int dup=0;for(Cls*q=VM->hash[h];q;q=q->next)if(!strcmp(q->desc,ds))dup=1;if(dup)continue;Cls*k=kzalloc(sizeof*k);k->desc=ds;k->dex=x;k->def=c;k->next=VM->hash[h];VM->hash[h]=k;}return 1;}
// ---- methods
static u64 nat_missing(u64*a,Meth*m){(void)a;char b[200];strlcpy(b,m->cls->desc+1,200);for(char*p=b;*p;p++){if(*p=='/')*p='.';if(*p==';')*p=0;}app_die("This app needs an Android function that TriOS does not have yet:\n\n%s.%s",b,m->name);}
static u64 nat_ignore(u64*a,Meth*m){(void)a;(void)m;return 0;}
static const Nat*nat_find(Cls*c,const char*nm,const char*sig){for(;c;c=c->super){if(c->builtin){const char*d=c->desc+1;int l=strlen(d)-1;for(const Nat*n=natives;n->cls;n++)if(!strcmp(n->name,nm)&&(c->desc[0]=='['?!strcmp(n->cls,"java/lang/Object"):(int)strlen(n->cls)==l&&!memcmp(n->cls,d,l))&&(!n->sig||!strncmp(n->sig,sig+1,strlen(n->sig))))return n;for(int i=0;i<c->nifc;i++){const Nat*n=nat_find(c->ifc[i],nm,sig);if(n)return n;}}}return 0;}
static Meth*find_user(Cls*c,const char*nm,const char*sig){for(Cls*k=c;k;k=k->super){link_(k);for(int i=0;i<k->nm;i++)if(!strcmp(k->me[i].name,nm)&&(!sig||!strcmp(k->me[i].sig,sig))&&!(k->me[i].acc&0x400))return &k->me[i];}
    for(Cls*k=c;k;k=k->super)for(int i=0;i<k->nifc;i++){Meth*m=k->ifc[i]->builtin?0:find_user(k->ifc[i],nm,sig);if(m)return m;}return 0;}
static Meth*nat_meth(Cls*c,const char*nm,const char*sig,const char*sh){ // cached wrappers live in the builtin class
    for(Meth*q=c->nat;q;q=q->next)if(!strcmp(q->name,nm)&&!strcmp(q->sig,sig))return q;const Nat*n=nat_find(c,nm,sig);if(!n)return 0;Meth*m=kzalloc(sizeof*m);m->cls=c;m->name=nm;m->sig=sig;m->shorty=sh;m->fn=n->fn;m->next=c->nat;c->nat=m;return m;}
Meth*find_virt(Cls*c,const char*nm,const char*sig){Meth*m=find_user(c,nm,sig);return m?m:nat_meth(c,nm,sig,0);}
Meth*user_virt(Obj*o,const char*nm,const char*sig){return o&&o->cls&&!o->cls->builtin?find_user(o->cls,nm,sig):0;}
static Meth*missing(Cls*c,const char*nm,const char*sig,const char*sh){Meth*m=kzalloc(sizeof*m);m->cls=c;m->name=nm;m->sig=sig;m->shorty=sh;m->fn=!strncmp(c->desc,"Landroid/",9)&&sig[strlen(sig)-1]=='V'&&(!strncmp(nm,"set",3)||!strncmp(nm,"add",3)||!strncmp(nm,"on",2)||!strncmp(nm,"request",7)||!strcmp(nm,"<init>"))?nat_ignore:nat_missing;if(m->fn==nat_ignore)klog("[%s] ignored: %s.%s\n",cur->name,c->desc,nm);return m;}
u64 call_virt(Obj*o,const char*nm,const char*sig,int n,u64 a,u64 b){Meth*m=o?find_virt(o->cls,nm,sig):0;if(!m)return 0;u64 v[]={(u64)o,a,b};return run_meth(m,v,n+1);}
static Obj*mkexc(const char*c,const char*msg){Obj*o=obj_new(cls_get(c));u64*d=raw_new(16,1);d[0]=(u64)str_new(msg);o->f[0]=(u64)d;return o;}
void jthrow(const char*c,const char*f,...){char b[300];va_list ap;va_start(ap,f);VA v=KVA(ap);vfmt(b,300,f,&v);va_end(ap);VM->exc=mkexc(c,b);}
void check_exc(void){Obj*e=VM->exc;if(!e)return;VM->exc=0;char b[120];strlcpy(b,e->cls->desc+1,120);for(char*p=b;*p;p++){if(*p=='/')*p='.';if(*p==';')*p=0;}u64*d=(u64*)e->f[0];app_die("The app crashed with an error it did not handle:\n\n%s\n%s",b,d&&d[0]?cstr((Obj*)d[0]):"");}
#define NPE(w) do{jthrow("Ljava/lang/NullPointerException;","%s",w);goto thrown;}while(0)
static Cls*rtype(Dex*x,u32 i){if(!x->types[i])x->types[i]=cls_get(dtype(x,i));return x->types[i];}
static Fld*rfld(Dex*x,u32 i,int stat){if(x->flds[i])return x->flds[i];const u8*f=x->fid+i*8;Cls*c=rtype(x,r16(f));const char*nm=dstr(x,r32(f+4));Cls*q[64];int n=0;q[n++]=c;for(int h=0;h<n;h++){Cls*k=q[h];link_(k);for(int j=0;j<k->nf;j++)if(!strcmp(k->fl[j].name,nm)){if(stat)cls_init(k);return x->flds[i]=&k->fl[j];}if(k->super&&n<63)q[n++]=k->super;for(int j=0;j<k->nifc&&n<63;j++)q[n++]=k->ifc[j];}
    // constants and fields of built-in classes
    static const struct{const char*c,*n;u32 v;}bf[]={{"android/graphics/Color","RED",0xFFFF0000},{"android/graphics/Color","GREEN",0xFF00FF00},{"android/graphics/Color","BLUE",0xFF0000FF},{"android/graphics/Color","WHITE",~0u},{"android/graphics/Color","BLACK",0xFF000000},{"android/graphics/Color","GRAY",0xFF888888},{"android/graphics/Color","YELLOW",0xFFFFFF00},{"android/graphics/Paint$Style","FILL",1},{"android/graphics/Paint$Style","STROKE",2},{"android/graphics/Paint$Style","FILL_AND_STROKE",1},{"android/graphics/Paint$Align","LEFT",1},{"android/graphics/Paint$Align","CENTER",2},{"android/graphics/Paint$Align","RIGHT",3},{"android/os/Build$VERSION","SDK_INT",28}};
    Fld*r=kzalloc(sizeof*r);r->name=nm;r->type=dtype(x,r16(f+2));r->cls=c;r->stat=1;Cls*h=c;h->st=krealloc(h->st,(h->nst+1)*8);r->slot=h->nst;h->st[h->nst++]=0;int ok=0;for(int k=0;k<LEN(bf);k++)if(!strcmp(bf[k].n,nm)&&!strncmp(bf[k].c,c->desc+1,strlen(bf[k].c))){ok=1;if(r->type[0]=='L'){Obj*o=obj_new(cls_get(r->type));o->f[0]=bf[k].v;h->st[r->slot]=(u64)o;}else h->st[r->slot]=bf[k].v;}
    if(!strcmp(nm,"TYPE")){static const char*pt[][2]={{"Integer","I"},{"Long","J"},{"Double","D"},{"Float","F"},{"Boolean","Z"},{"Byte","B"},{"Short","S"},{"Character","C"}};for(int k=0;k<8;k++)if(strstr(c->desc,pt[k][0])){Cls*p=cls_get(pt[k][1]);if(!p->mirror){p->mirror=obj_new(cls_get("Ljava/lang/Class;"));p->mirror->f[0]=(u64)p;}h->st[r->slot]=(u64)p->mirror;ok=1;}}
    if(!strcmp(nm,"out")||!strcmp(nm,"err")){ok=1;h->st[r->slot]=(u64)obj_new(cls_get("Ljava/io/PrintStream;"));}static const char*lp[]={"width","height","weight","gravity","leftMargin","topMargin","rightMargin","bottomMargin"};if(!stat)for(int k=0;k<8;k++)if(!strcmp(nm,lp[k])){r->stat=2;r->slot=k;ok=1;}static const char*rc[]={"left","top","right","bottom"};if(!stat&&strstr(c->desc,"/Rect"))for(int k=0;k<4;k++)if(!strcmp(nm,rc[k])){r->stat=2;r->slot=k;ok=1;}
    if(!ok)app_die("This app needs an Android value that TriOS does not have yet:\n\n%s %s",c->desc,nm);return x->flds[i]=r;}
static u64*fptr(Obj*o,Fld*f){if(f->stat==2){if(!o->f[0])o->f[0]=(u64)raw_new(64,0);return (u64*)o->f[0]+f->slot;}return &o->f[f->slot];}
static Meth*mres(Dex*x,u32 i,int kind,Cls*me,Obj*self){ // 0 virtual, 1 super, 2 direct, 3 static, 4 interface
    MRef*r=&x->mrefs[i];const u8*q=x->mid+i*8;if((kind==0||kind==4)&&r->vc==self->cls&&r->vm)return r->vm;if((kind==2||kind==3)&&r->m)return r->m;Cls*c=rtype(x,r16(q));const char*nm=dstr(x,r32(q+4)),*sh;if(!r->sig)r->sig=protosig(x,r16(q+2),&r->sh);sh=r->sh;const char*sig=r->sig;link_(c);Meth*m=0;
    if(kind==0||kind==4){m=find_user(self->cls,nm,sig);if(!m)m=nat_meth(self->cls,nm,sig,sh);if(!m)m=nat_meth(c,nm,sig,sh);if(!m)m=missing(c,nm,sig,sh);if(m->shorty==0)m->shorty=sh;r->vc=self->cls;r->vm=m;return m;}
    Cls*s=kind==1?me->super:c;m=find_user(s,nm,sig);if(!m)m=nat_meth(s,nm,sig,sh);if(!m)m=missing(s,nm,sig,sh);if(m->shorty==0)m->shorty=sh;if(kind==3)cls_init(m->cls);if(kind!=1)r->m=m;return m;}
// ---- interpreter
static float F_(u64 v){union{u32 i;float f;}u;u.i=(u32)v;return u.f;} static u64 f_(float f){union{u32 i;float f;}u;u.f=f;return u.i;} static double D_(u64 v){union{u64 i;double d;}u;u.i=v;return u.d;} static u64 d_(double d){union{u64 i;double d;}u;u.d=d;return u.i;}
static i32 d2i(double d){return d!=d?0:d>=2147483647.0?0x7FFFFFFF:d<=-2147483648.0?(i32)0x80000000:(i32)d;} static i64 d2l(double d){return d!=d?0:d>=9.2233720368547758e18?0x7FFFFFFFFFFFFFFFll:d<=-9.2233720368547758e18?(i64)0x8000000000000000ull:(i64)d;}
static u64 aget(Obj*a,u32 i){switch(a->esz){case 1:return (u32)(i32)((i8*)a->f)[i];case 2:return a->cls->desc[1]=='S'?(u32)(i32)((i16*)a->f)[i]:((u16*)a->f)[i];case 4:return ((u32*)a->f)[i];default:return a->f[i];}}
static void aput(Obj*a,u32 i,u64 v){switch(a->esz){case 1:((u8*)a->f)[i]=v;break;case 2:((u16*)a->f)[i]=v;break;case 4:((u32*)a->f)[i]=v;break;default:a->f[i]=v;}}
static int handler(Dex*x,const u8*code,u32 at,Obj*e,u32*to){u32 nt=r16(code+6),ni=r32(code+12);const u8*t=code+16+ni*2+(nt&&(ni&1)?2:0),*hl=t+nt*8;for(u32 i=0;i<nt;i++){u32 s=r32(t+i*8),n=r16(t+i*8+4);if(at<s||at>=s+n)continue;const u8*p=hl+r16(t+i*8+6);i32 k=sl(&p);int all=k<=0;if(k<0)k=-k;while(k--){u32 ty=ul(&p),ad=ul(&p);if(subclass(e->cls,rtype(x,ty))){*to=ad;return 1;}}if(all){*to=ul(&p);return 1;}return 0;}return 0;}
u64 run_meth(Meth*m,u64*args,int nargs){Vm*vm=VM;if(vm->bytes>vm->limit)gc();if(m->fn)return m->fn(args,m);if(!m->code){jthrow("Ljava/lang/AbstractMethodError;","%s",m->name);return 0;}
    if(vm->depth>600||vm->sp+r16(m->code)>199000){jthrow("Ljava/lang/StackOverflowError;","stack size exceeded");return 0;}
    const u8*code=m->code;Dex*x=m->dex;u32 nr=r16(code),ins_=r16(code+2);u64*v=vm->vs+vm->sp;memset(v,0,nr*8);vm->sp+=nr;vm->depth++;{const char*s=m->shorty+1;u32 r=nr-ins_;int k=0;if(!(m->acc&8))v[r++]=args[k++];for(;*s&&k<nargs&&r<nr;s++){v[r]=args[k++];r+=*s=='J'||*s=='D'?2:1;}}
    const u16*base=(const u16*)(code+16),*pc=base;u64 res=0,ret=0;Obj*o;u32 i;
    #define A4 (in>>8&15)
    #define B4 (in>>12)
    #define AA (in>>8)
    #define I32(n) (*(i32*)(pc+(n)))
    #define BR(off) do{i32 of_=(off);pc+=of_;if(of_<=0&&--vm->budget<0){vm->budget=5000;yield();}goto next;}while(0)
    #define ARR(r) o=(Obj*)v[r];if(!o)NPE("Attempt to use a null array")
    for(;;){next:;u16 in=*pc;u8 op=in;switch(op){
        case 0x00:pc++;break;case 0x01:case 0x04:case 0x07:v[A4]=v[B4];pc++;break;case 0x02:case 0x05:case 0x08:v[AA]=v[pc[1]];pc+=2;break;case 0x03:case 0x06:case 0x09:v[pc[1]]=v[pc[2]];pc+=3;break;
        case 0x0A:case 0x0B:case 0x0C:v[AA]=res;pc++;break;case 0x0D:v[AA]=res;pc++;break;case 0x0E:goto done;case 0x0F:case 0x10:case 0x11:ret=v[AA];goto done;
        case 0x12:v[A4]=(u32)((i16)in>>12);pc++;break;case 0x13:v[AA]=(u32)(i32)(i16)pc[1];pc+=2;break;case 0x14:v[AA]=(u32)I32(1);pc+=3;break;case 0x15:v[AA]=(u32)pc[1]<<16;pc+=2;break;case 0x16:v[AA]=(i64)(i16)pc[1];pc+=2;break;case 0x17:v[AA]=(i64)I32(1);pc+=3;break;case 0x18:v[AA]=*(u64*)(pc+1);pc+=5;break;case 0x19:v[AA]=(u64)pc[1]<<48;pc+=2;break;
        case 0x1A:case 0x1B:{u32 s=op==0x1A?pc[1]:(u32)I32(1);if(!x->strs[s])x->strs[s]=str_new(dstr(x,s));v[AA]=(u64)x->strs[s];pc+=op==0x1A?2:3;break;}
        case 0x1C:{Cls*c=rtype(x,pc[1]);if(!c->mirror){c->mirror=obj_new(cls_get("Ljava/lang/Class;"));c->mirror->f[0]=(u64)c;}v[AA]=(u64)c->mirror;pc+=2;break;}case 0x1D:case 0x1E:pc++;break;
        case 0x1F:{o=(Obj*)v[AA];Cls*c=rtype(x,pc[1]);if(o&&!subclass(o->cls,c)&&!(o->cls->builtin&&c->builtin&&(o->cls->builtin==2||c->builtin==2||c->elem||c->desc[0]=='['))){jthrow("Ljava/lang/ClassCastException;","%s cannot be cast to %s",o->cls->desc,c->desc);goto thrown;}pc+=2;break;}
        case 0x20:o=(Obj*)v[B4];v[A4]=o&&subclass(o->cls,rtype(x,pc[1]));pc+=2;break;case 0x21:ARR(B4);v[A4]=o->n;pc++;break;
        case 0x22:{if(vm->bytes>vm->limit)gc();Cls*c=rtype(x,pc[1]);o=obj_new(c);if(vm->exc)goto thrown;v[AA]=(u64)o;pc+=2;break;}case 0x23:{if(vm->bytes>vm->limit)gc();i32 n=(i32)v[B4];if(n<0){jthrow("Ljava/lang/NegativeArraySizeException;","%d",n);goto thrown;}v[A4]=(u64)arr_new(rtype(x,pc[1]),n);pc+=2;break;}
        case 0x24:case 0x25:{int n=op==0x24?B4:AA;o=arr_new(rtype(x,pc[1]),n);for(int k=0;k<n;k++)aput(o,k,v[op==0x25?(u32)pc[2]+k:k==4?(u32)A4:(u32)(pc[2]>>(4*k)&15)]);res=(u64)o;pc+=3;break;}
        case 0x26:{ARR(AA);const u16*t=pc+I32(1);u32 n=*(u32*)(t+2),w=t[1];if(n>o->n)n=o->n;memcpy(o->f,t+4,n*w);pc+=3;break;}case 0x27:vm->exc=(Obj*)v[AA];if(!vm->exc)NPE("throw null");goto thrown;
        case 0x28:BR((i8)AA);case 0x29:BR((i16)pc[1]);case 0x2A:BR(I32(1));
        case 0x2B:{const u16*t=pc+I32(1);u32 k=(u32)v[AA]-(u32)*(i32*)(t+2);if(k<t[1])BR(((i32*)(t+4))[k]);pc+=3;break;}case 0x2C:{const u16*t=pc+I32(1);int n=t[1];const i32*k=(i32*)(t+2);int hit=0;for(int j=0;j<n;j++)if(k[j]==(i32)v[AA]){hit=k[n+j];break;}if(hit)BR(hit);pc+=3;break;}
        case 0x2D:case 0x2E:{float a=F_(v[pc[1]&255]),b=F_(v[pc[1]>>8]);v[AA]=(u32)(a>b?1:a==b?0:a<b?-1:op==0x2D?-1:1);pc+=2;break;}case 0x2F:case 0x30:{double a=D_(v[pc[1]&255]),b=D_(v[pc[1]>>8]);v[AA]=(u32)(a>b?1:a==b?0:a<b?-1:op==0x2F?-1:1);pc+=2;break;}case 0x31:{i64 a=v[pc[1]&255],b=v[pc[1]>>8];v[AA]=(u32)(a>b?1:a<b?-1:0);pc+=2;break;}
        case 0x32 ... 0x37:{u64 ra=v[A4],rb=v[B4];i32 a=ra,b=rb;int t=op==0x32?ra==rb:op==0x33?ra!=rb:op==0x34?a<b:op==0x35?a>=b:op==0x36?a>b:a<=b;if(t)BR((i16)pc[1]);pc+=2;break;}
        case 0x38 ... 0x3D:{u64 ra=v[AA];i32 a=ra;int t=op==0x38?ra==0:op==0x39?ra!=0:op==0x3A?a<0:op==0x3B?a>=0:op==0x3C?a>0:a<=0;if(t)BR((i16)pc[1]);pc+=2;break;}
        case 0x44 ... 0x4A:ARR(pc[1]&255);i=v[pc[1]>>8];if(i>=o->n){oob:jthrow("Ljava/lang/ArrayIndexOutOfBoundsException;","length=%d; index=%d",o->n,(i32)i);goto thrown;}v[AA]=aget(o,i);pc+=2;break;
        case 0x4B ... 0x51:ARR(pc[1]&255);i=v[pc[1]>>8];if(i>=o->n)goto oob;aput(o,i,v[AA]);pc+=2;break;
        case 0x52 ... 0x58:{o=(Obj*)v[B4];if(!o)NPE("Attempt to read a field of a null object");v[A4]=*fptr(o,rfld(x,pc[1],0));pc+=2;break;}case 0x59 ... 0x5F:{o=(Obj*)v[B4];if(!o)NPE("Attempt to write a field of a null object");*fptr(o,rfld(x,pc[1],0))=v[A4];pc+=2;break;}
        case 0x60 ... 0x66:{Fld*f=rfld(x,pc[1],1);if(vm->exc)goto thrown;v[AA]=f->cls->st[f->slot];pc+=2;break;}case 0x67 ... 0x6D:{Fld*f=rfld(x,pc[1],1);if(vm->exc)goto thrown;f->cls->st[f->slot]=v[AA];pc+=2;break;}
        case 0x6E ... 0x72:case 0x74 ... 0x78:{int rg=op>=0x74,kind=op-(rg?0x74:0x6E),n=rg?AA:B4;u32 rs[256];if(rg)for(int k=0;k<n;k++)rs[k]=pc[2]+k;else for(int k=0;k<n;k++)rs[k]=k==4?(u32)A4:(u32)(pc[2]>>(4*k)&15);Obj*self=kind!=3&&n?(Obj*)v[rs[0]]:0;
            if(kind!=3&&!self){const u8*q=x->mid+pc[1]*8;jthrow("Ljava/lang/NullPointerException;","Attempt to call %s() on a null object",dstr(x,r32(q+4)));goto thrown;}Meth*t=mres(x,pc[1],kind,m->cls,self);if(vm->exc)goto thrown;
            u64 av[64];int na=0,k=0;if(kind!=3)av[na++]=v[rs[k++]];for(const char*s=t->shorty+1;*s&&k<n&&na<64;s++){av[na++]=v[rs[k]];k+=*s=='J'||*s=='D'?2:1;}if(--vm->budget<0){vm->budget=5000;yield();}res=run_meth(t,av,na);if(vm->exc)goto thrown;pc+=3;break;}
        case 0x7B:v[A4]=(u32)-(i32)v[B4];pc++;break;case 0x7C:v[A4]=(u32)~v[B4];pc++;break;case 0x7D:v[A4]=-v[B4];pc++;break;case 0x7E:v[A4]=~v[B4];pc++;break;case 0x7F:v[A4]=f_(-F_(v[B4]));pc++;break;case 0x80:v[A4]=d_(-D_(v[B4]));pc++;break;
        case 0x81:v[A4]=(i64)(i32)v[B4];pc++;break;case 0x82:v[A4]=f_((i32)v[B4]);pc++;break;case 0x83:v[A4]=d_((i32)v[B4]);pc++;break;case 0x84:v[A4]=(u32)v[B4];pc++;break;case 0x85:v[A4]=f_((i64)v[B4]);pc++;break;case 0x86:v[A4]=d_((i64)v[B4]);pc++;break;case 0x87:v[A4]=(u32)d2i(F_(v[B4]));pc++;break;case 0x88:v[A4]=d2l(F_(v[B4]));pc++;break;case 0x89:v[A4]=d_(F_(v[B4]));pc++;break;case 0x8A:v[A4]=(u32)d2i(D_(v[B4]));pc++;break;case 0x8B:v[A4]=d2l(D_(v[B4]));pc++;break;case 0x8C:v[A4]=f_(D_(v[B4]));pc++;break;case 0x8D:v[A4]=(u32)(i32)(i8)v[B4];pc++;break;case 0x8E:v[A4]=(u16)v[B4];pc++;break;case 0x8F:v[A4]=(u32)(i32)(i16)v[B4];pc++;break;
        case 0x90 ... 0xCF:case 0xD0 ... 0xE2:{u64 p,q;u32 d;int k,len;if(op<0xB0){d=AA;p=v[pc[1]&255];q=v[pc[1]>>8];k=op-0x90;len=2;}else if(op<0xD0){d=A4;p=v[A4];q=v[B4];k=op-0xB0;len=1;}else if(op<0xD8){d=A4;p=v[B4];q=(u32)(i32)(i16)pc[1];k=op-0xD0;len=2;if(k==1){u64 t=p;p=q;q=t;}}else{d=AA;p=v[pc[1]&255];q=(u32)(i32)(i8)(pc[1]>>8);k=op-0xD8;len=2;if(k==1){u64 t=p;p=q;q=t;}}
            u64 r=0;if(k<11){i32 a=p,b=q;if((k==3||k==4)&&!b){div0:jthrow("Ljava/lang/ArithmeticException;","divide by zero");goto thrown;}switch(k){case 0:r=(u32)a+(u32)b;break;case 1:r=(u32)a-(u32)b;break;case 2:r=(u32)a*(u32)b;break;case 3:r=b==-1?-(u32)a:(u32)(a/b);break;case 4:r=b==-1?0:(u32)(a%b);break;case 5:r=a&b;break;case 6:r=a|b;break;case 7:r=a^b;break;case 8:r=(u32)a<<(b&31);break;case 9:r=a>>(b&31);break;case 10:r=(u32)a>>(b&31);break;}r=(u32)r;}
            else if(k<22){i64 a=p,b=q;if((k==14||k==15)&&!b)goto div0;int s=(int)q&63;switch(k){case 11:r=p+q;break;case 12:r=p-q;break;case 13:r=p*q;break;case 14:r=b==-1?-p:(u64)(a/b);break;case 15:r=b==-1?0:a%b;break;case 16:r=p&q;break;case 17:r=p|q;break;case 18:r=p^q;break;case 19:r=p<<s;break;case 20:r=a>>s;break;case 21:r=p>>s;break;}}
            else if(k<27){float a=F_(p),b=F_(q);r=f_(k==22?a+b:k==23?a-b:k==24?a*b:k==25?a/b:(float)kfmod(a,b));}else{double a=D_(p),b=D_(q);r=d_(k==27?a+b:k==28?a-b:k==29?a*b:k==30?a/b:kfmod(a,b));}v[d]=r;pc+=len;break;}
        default:app_die("The app uses a bytecode instruction TriOS does not support (0x%02x in %s.%s).",op,m->cls->desc,m->name);}
        continue;
        thrown:{u32 to;if(handler(x,code,pc-base,vm->exc,&to)){res=(u64)vm->exc;vm->exc=0;pc=base+to;continue;}goto done;}}
    done:vm->sp-=nr;vm->depth--;return ret;}
