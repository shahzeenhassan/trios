// JNI: the bridge between an app's Java code (dex.c) and its native code (ARM64 libraries run by arm64.c).
// jobject is an Obj*, jclass the class's mirror object, jmethodID a Meth*, jfieldID a Fld*. Objects never move, so
// array and string contents are handed to native code in place.
#include "vm.h"
#include "solib.h"
u64*vm_fldptr(Obj*o,Fld*f);Obj*vm_mirror(Cls*c);void vm_link(Cls*c);Fld*vm_fld(Cls*c,const char*nm,const char*sig,int stat);u64 vm_missing(u64*a,Meth*m);
static void strlcat(char*d,const char*s,int cap){int n=strlen(d);strlcpy(d+n,s,cap-n);}
#define NENV 233
static u64 envtab[NENV],vmtab[8];static u64 envobj[2],vmobj[2];static int ready;
static u64 ENV(void){return (u64)(up)envobj;}static u64 JVM(void){return (u64)(up)vmobj;}
// ---- objects native code holds: global references, and local ones made during a native call
static Obj**globals;static int nglob,capglob;static Obj*locals[4096];static int nloc;
static Obj*keep(Obj*o){if(o&&nloc<4096)locals[nloc++]=o;return o;}
void jni_gc(void(*scan)(const void*,u64)){if(globals)scan(globals,(u64)capglob*sizeof(Obj*));scan(locals,sizeof locals);Cpu*c=so_list?so_cpu():0;if(c){scan(c,sizeof*c);u64 sp=c->x[31];scan((void*)(up)sp,64*1024);}}
static Obj*gref(Obj*o){if(!o)return 0;for(int i=0;i<nglob;i++)if(!globals[i]){globals[i]=o;return o;}if(nglob==capglob){capglob=capglob?capglob*2:256;Obj**n=kzalloc(capglob*sizeof(Obj*));if(globals)memcpy(n,globals,nglob*sizeof(Obj*));kfree(globals);globals=n;}globals[nglob++]=o;return o;}
static void gdel(Obj*o){for(int i=nglob-1;i>=0;i--)if(globals[i]==o){globals[i]=0;return;}}
// ---- which native function each Java method is bound to
typedef struct{Meth*m;u64 fn;}Bind;static Bind*binds;static int nb,capb;
static u64 bound(Meth*m){for(int i=0;i<nb;i++)if(binds[i].m==m)return binds[i].fn;return 0;}
static void bind(Meth*m,u64 fn){for(int i=0;i<nb;i++)if(binds[i].m==m){binds[i].fn=fn;return;}if(nb==capb){capb=capb?capb*2:64;Bind*n=kzalloc(capb*sizeof(Bind));if(binds)memcpy(n,binds,nb*sizeof(Bind));kfree(binds);binds=n;}binds[nb].m=m;binds[nb++].fn=fn;}
static void mangle(char*o,int cap,const char*s,int stop_paren){int n=strlen(o);for(;*s&&n<cap-8;s++){u8 ch=*s;if(stop_paren&&ch==')')break;if(ch=='/')o[n++]='_';else if(ch=='_'){o[n++]='_';o[n++]='1';}else if(ch==';'){o[n++]='_';o[n++]='2';}else if(ch=='['){o[n++]='_';o[n++]='3';}else if((ch>='a'&&ch<='z')||(ch>='A'&&ch<='Z')||(ch>='0'&&ch<='9'))o[n++]=ch;else{n+=ksnprintf(o+n,cap-n,"_0%04x",ch);}}o[n]=0;}
static u64 lookup(Meth*m){char b[1024]="Java_";const char*d=m->cls->desc+1;char cl[400];int l=strlen(d)-1;if(l>399)l=399;memcpy(cl,d,l);cl[l]=0;mangle(b,1024,cl,0);strlcat(b,"_",1024);mangle(b,1024,m->name,0);u64 a=so_find(b,0);if(a)return a;strlcat(b,"__",1024);mangle(b,1024,m->sig+1,1);return so_find(b,0);}
static char*jname(Meth*m,char*b,int cap){const char*d=m->cls->desc+1;int k=0;for(;*d&&*d!=';'&&k<cap-2;d++)b[k++]=*d=='/'?'.':*d;b[k]=0;return b;}
// ---- calling native code from Java
static Cpu*cpu(void){return so_cpu();}
u64 jni_native(u64*a,Meth*m){u64 fn=bound(m);if(!fn){fn=so_list?lookup(m):0;if(fn)bind(m,fn);}if(!fn){char b[300];if(!so_list)return vm_missing(a,m);app_die("The app's native code has no function for %s.%s (it may need a library TriOS could not load).",jname(m,b,300),m->name);}
    Cpu*c=cpu();int st=(m->acc&8)!=0;const char*sh=m->shorty?m->shorty:"V";int np=strlen(sh)-1;u64 xs[64];int nx=0,nv=0;u64 stk[64];int ns=0;
    xs[nx++]=ENV();xs[nx++]=st?(u64)(up)keep(vm_mirror(m->cls)):a[0];int ai=st?0:1;
    for(int k=0;k<np&&k<60;k++){char t=sh[k+1];u64 v=a[ai++];if(t=='F'||t=='D'){if(nv<8){memset(&c->v[nv],0,16);if(t=='F')c->v[nv].s[0]=(u32)v;else c->v[nv].d[0]=v;nv++;}else stk[ns++]=t=='F'?(u32)v:v;}else{if(t=='Z')v&=0xFF;else if(t=='B')v=(u64)(i64)(i8)v;else if(t=='C')v&=0xFFFF;else if(t=='S')v=(u64)(i64)(i16)v;else if(t=='I')v=(u64)(i64)(i32)v;if(nx<8)xs[nx++]=v;else stk[ns++]=v;}}
    u64 sp0=c->x[31];if(ns){u64 sp=(sp0-8*ns)&~15ull;for(int k=0;k<ns;k++)*(u64*)(up)(sp+8*k)=stk[k];c->x[31]=sp;}int l0=nloc;
    u64 r=arm_call(c,fn,nx,xs);c->x[31]=sp0;nloc=l0;
    switch(sh[0]){case 'Z':return r&0xFF;case 'B':return (u64)(i64)(i8)r;case 'C':return r&0xFFFF;case 'S':return (u64)(i64)(i16)r;case 'I':return (u64)(u32)r;case 'F':return c->v[0].s[0];case 'D':return c->v[0].d[0];case 'V':return 0;default:return r;}}
// ---- calling Java from native code: arguments as varargs (registers), a va_list, or a jvalue array
typedef struct{Cpu*c;int ni,nf;u64 sp;u8*va;u64*arr;}Src;
static u64 s_int(Src*s){if(s->arr)return *s->arr++;if(s->va){i32*go=(i32*)(s->va+24);if(*go<0){i32 o=*go;*go+=8;if(*go<=0)return *(u64*)(up)(*(u64*)(s->va+8)+o);}u64*st=(u64*)s->va;u64 v=*(u64*)(up)*st;*st+=8;return v;}if(s->ni<8)return s->c->x[s->ni++];u64 v=*(u64*)(up)s->sp;s->sp+=8;return v;}
static u64 s_dbl(Src*s){if(s->arr)return *s->arr++;if(s->va){i32*vo=(i32*)(s->va+28);if(*vo<0){i32 o=*vo;*vo+=16;if(*vo<=0)return *(u64*)(up)(*(u64*)(s->va+16)+o);}u64*st=(u64*)s->va;u64 v=*(u64*)(up)*st;*st+=8;return v;}if(s->nf<8)return s->c->v[s->nf++].d[0];u64 v=*(u64*)(up)s->sp;s->sp+=8;return v;}
static int jargs(Meth*m,Src*s,u64*out,int st){const char*sh=m->shorty?m->shorty:"V";int n=0;for(int k=1;sh[k];k++){char t=sh[k];u64 v;if(t=='F'){u64 b=s_dbl(s);if(s->arr){v=(u32)b;}else{double d;memcpy(&d,&b,8);float f=(float)d;u32 u;memcpy(&u,&f,4);v=u;}}else if(t=='D')v=s_dbl(s);else{v=s_int(s);if(s->arr){if(t=='Z')v&=0xFF;else if(t=='B')v=(u64)(i64)(i8)v;else if(t=='C')v&=0xFFFF;else if(t=='S')v=(u64)(i64)(i16)v;else if(t=='I')v=(u32)v;}else if(t!='J'&&t!='L'&&t!='[')v=(u32)v;}out[n++]=v;}(void)st;return n;}
static Cls*C_(u64 jc){Obj*o=(Obj*)(up)jc;return o?(Cls*)(up)o->f[0]:0;}
static u64 retconv(Cpu*c,char t,u64 r){switch(t){case 'Z':return r&0xFF;case 'B':return (u64)(i64)(i8)r;case 'C':return r&0xFFFF;case 'S':return (u64)(i64)(i16)r;case 'I':return (u64)(i64)(i32)r;case 'F':memset(&c->v[0],0,16);c->v[0].s[0]=(u32)r;return 0;case 'D':memset(&c->v[0],0,16);c->v[0].d[0]=r;return 0;case 'V':return 0;default:keep((Obj*)(up)r);return r;}}
static u64 invoke(Cpu*c,Obj*o,Meth*m,Src*s,int virt,int st){if(!m)return 0;Meth*t=m;if(virt&&o&&!(m->acc&8)){Meth*v=find_virt(o->cls,m->name,m->sig);if(v)t=v;}u64 a[70];int n=0;if(!st)a[n++]=(u64)(up)o;n+=jargs(m,s,a+n,st);Cpu keepc=*c;u64 r=run_meth(t,a,n);u64 sp=c->x[31];*c=keepc;c->x[31]=sp;return r;}
static const char TY[]="LZBCSIJFDV",FT[]="LZBCSIJFD",AT[]="ZBCSIJFD";
static const char*ADESC[]={"[Z","[B","[C","[S","[I","[J","[F","[D"};static const int ASZ[]={1,1,2,2,4,8,4,8};
static Obj*newstr8(const char*s){return keep(str_new(s?s:""));}
static char*utf8of(Obj*o){if(!o)return 0;u32 n=o->n;u16*u=UTF(o);char*b=kmalloc(n*3+1);u32 k=0;for(u32 i=0;i<n;i++){u32 ch=u[i];if(ch&&ch<0x80)b[k++]=ch;else if(ch<0x800){b[k++]=0xC0|(ch>>6);b[k++]=0x80|(ch&63);}else{b[k++]=0xE0|(ch>>12);b[k++]=0x80|((ch>>6)&63);b[k++]=0x80|(ch&63);}}b[k]=0;return b;}
static u64 fget(Obj*o,Fld*f){if(!f)return 0;if(f->stat==1){cls_init(f->cls);return f->cls->st[f->slot];}return o?*vm_fldptr(o,f):0;}
static void fset(Obj*o,Fld*f,u64 v){if(!f)return;if(f->stat==1){cls_init(f->cls);f->cls->st[f->slot]=v;}else if(o)*vm_fldptr(o,f)=v;}
static u64 tconv(char t,u64 v){switch(t){case 'Z':return v&0xFF;case 'B':return (u64)(i64)(i8)v;case 'C':return v&0xFFFF;case 'S':return (u64)(i64)(i16)v;case 'I':return (u64)(i64)(i32)v;case 'F':return (u32)v;default:return v;}}
static Obj*buffer_cls_obj;
static void jni(Cpu*c,int i){
#define A(k) (c->x[k])
#define OB(k) ((Obj*)(up)c->x[k])
#define RET(v) do{c->x[0]=(u64)(v);return;}while(0)
    if(i>=34&&i<=143&&i!=113&&!(i>=94&&i<113)){int base=i<64?34:i<94?64:114;int k=i-base,ty=k/3,var=k%3;char t=TY[ty];Obj*o=0;Meth*m;Src s={c,0,0,c->x[31],0,0};int st=base==114,virt=base==34;int ai;
        if(st){m=(Meth*)(up)A(2);ai=3;}else if(base==64){o=OB(1);m=(Meth*)(up)A(3);ai=4;}else{o=OB(1);m=(Meth*)(up)A(2);ai=3;}s.ni=ai;if(var==1){s.va=(u8*)(up)A(ai);}else if(var==2)s.arr=(u64*)(up)A(ai);
        if(!st&&!o){jthrow("Ljava/lang/NullPointerException;","JNI call of %s on a null object",m?m->name:"?");RET(0);}u64 r=invoke(c,o,m,&s,virt,st);RET(retconv(c,t,r));}
    if((i>=95&&i<=112)||(i>=145&&i<=162)){int st=i>=145;int k=i-(st?145:95);int set=k>=9;char t=FT[set?k-9:k];Obj*o=st?0:OB(1);Fld*f=(Fld*)(up)A(2);if(!st&&!o){jthrow("Ljava/lang/NullPointerException;","JNI field access on a null object");RET(0);}
        if(set){u64 v=(t=='F')?c->v[0].s[0]:(t=='D')?c->v[0].d[0]:A(3);fset(o,f,tconv(t,v));return;}u64 v=fget(o,f);RET(retconv(c,t,tconv(t,v)));}
    if(i>=175&&i<=182){Obj*o=arr_new(cls_get(ADESC[i-175]),(u32)A(1));RET(keep(o));}
    if(i>=183&&i<=190){Obj*o=OB(1);if(A(2))*(u8*)(up)A(2)=0;RET(o?(u64)(up)o->f:0);}
    if(i>=191&&i<=198)return;
    if(i>=199&&i<=214){int set=i>=207;int k=i-(set?207:199);Obj*o=OB(1);u64 st=A(2),n=A(3);u8*buf=(u8*)(up)A(4);int sz=ASZ[k];if(!o||st+n>o->n){jthrow("Ljava/lang/ArrayIndexOutOfBoundsException;","length=%d; regionStart=%lld; regionLength=%lld",o?(int)o->n:0,(i64)st,(i64)n);return;}u8*p=(u8*)o->f+st*sz;if(set)memcpy(p,buf,n*sz);else memcpy(buf,p,n*sz);return;}
    switch(i){
    case 4:RET(0x10006);
    case 6:{const char*n=(const char*)(up)A(1);char d[300];if(n[0]=='[')strlcpy(d,n,300);else ksnprintf(d,300,"L%s;",n);for(char*p=d;*p;p++)if(*p=='.')*p='/';Cls*k=cls_get(d);if(!k||k->builtin==2){jthrow("Ljava/lang/NoClassDefFoundError;","%s",n);RET(0);}RET(keep(vm_mirror(k)));}
    case 7:case 8:RET(0);case 9:case 12:RET(0);
    case 10:{Cls*k=C_(A(1));RET(k&&k->super?keep(vm_mirror(k->super)):0);}
    case 11:{Cls*a=C_(A(1)),*b=C_(A(2));RET(a&&b&&subclass(a,b));}
    case 13:TH->exc=OB(1);RET(0);
    case 14:{Cls*k=C_(A(1));jthrow(k?k->desc:"Ljava/lang/RuntimeException;","%s",A(2)?(const char*)(up)A(2):"");RET(0);}
    case 15:RET(keep(TH->exc));case 16:klog("[%s] native code saw an error: %s\n",cur->name,TH->exc?TH->exc->cls->desc:"none");return;case 17:TH->exc=0;return;
    case 18:app_die("The app's native code stopped: %s",(const char*)(up)A(1));
    case 19:RET(0);case 20:RET(A(1));
    case 21:RET(gref(OB(1)));case 22:gdel(OB(1));return;case 23:return;case 24:RET(A(1)==A(2));case 25:RET(keep(OB(1)));case 26:RET(0);
    case 27:{Cls*k=C_(A(1));RET(k?keep(obj_new(k)):0);}
    case 28:case 29:case 30:{Cls*k=C_(A(1));Meth*m=(Meth*)(up)A(2);if(!k||!m)RET(0);Obj*o=keep(obj_new(k));Src s={c,3,0,c->x[31],0,0};if(i==29)s.va=(u8*)(up)A(3);if(i==30)s.arr=(u64*)(up)A(3);invoke(c,o,m,&s,0,0);RET(o);}
    case 31:{Obj*o=OB(1);RET(o?keep(vm_mirror(o->cls)):0);}
    case 32:{Obj*o=OB(1);Cls*k=C_(A(2));RET(!o||(k&&subclass(o->cls,k)));}
    case 33:case 113:{Cls*k=C_(A(1));const char*n=(const char*)(up)A(2),*sg=(const char*)(up)A(3);if(!k)RET(0);cls_init(k);Meth*m=find_virt(k,n,sg);if(!m){jthrow("Ljava/lang/NoSuchMethodError;","no method %s%s in %s",n,sg,k->desc);RET(0);}if(!m->shorty){static char shb[64][80];static int shk;char*b=shb[shk++&63];int q=0;const char*p=sg+1;char rt=0;while(*p&&*p!=')'){char t=*p;if(t=='['){while(*p=='[')p++;if(*p=='L')while(*p!=';')p++;p++;t='L';}else if(t=='L'){while(*p!=';')p++;p++;}else p++;if(q<78)b[++q]=t;}p++;rt=*p=='['?'L':*p;b[0]=rt;b[q+1]=0;m->shorty=b;}RET(m);}
    case 94:case 144:{Cls*k=C_(A(1));if(!k)RET(0);cls_init(k);Fld*f=vm_fld(k,(const char*)(up)A(2),(const char*)(up)A(3),i==144);if(!f){jthrow("Ljava/lang/NoSuchFieldError;","no field %s in %s",(const char*)(up)A(2),k->desc);RET(0);}RET(f);}
    case 163:{Obj*o=keep(str_u16((const u16*)(up)A(1),(int)A(2)));RET(o);}
    case 164:{Obj*o=OB(1);RET(o?o->n:0);}
    case 165:case 224:{Obj*o=OB(1);if(A(2))*(u8*)(up)A(2)=0;RET(o?(u64)(up)UTF(o):0);}
    case 166:case 225:return;
    case 167:RET(newstr8((const char*)(up)A(1)));
    case 168:{char*s=utf8of(OB(1));u64 n=s?strlen(s):0;kfree(s);RET(n);}
    case 169:{if(A(2))*(u8*)(up)A(2)=1;RET(utf8of(OB(1)));}
    case 170:kfree((void*)(up)A(2));return;
    case 171:{Obj*o=OB(1);RET(o?o->n:0);}
    case 172:{Cls*e=C_(A(2));char d[300];if(!e)RET(0);ksnprintf(d,300,"[%s",e->desc);Obj*o=keep(arr_new(cls_get(d),(u32)A(1)));if(A(3))for(u32 k=0;k<o->n;k++)o->f[k]=A(3);RET(o);}
    case 173:{Obj*o=OB(1);u64 k=A(2);if(!o||k>=o->n){jthrow("Ljava/lang/ArrayIndexOutOfBoundsException;","index %lld",(i64)k);RET(0);}RET(keep((Obj*)(up)o->f[k]));}
    case 174:{Obj*o=OB(1);u64 k=A(2);if(!o||k>=o->n){jthrow("Ljava/lang/ArrayIndexOutOfBoundsException;","index %lld",(i64)k);return;}o->f[k]=A(3);return;}
    case 215:{Cls*k=C_(A(1));u64*t=(u64*)(up)A(2);int n=(int)A(3);if(!k)RET(-1);vm_link(k);for(int j=0;j<n;j++){const char*nm=(const char*)(up)t[3*j],*sg=(const char*)(up)t[3*j+1];int done=0;for(Cls*q=k;q&&!done;q=q->super){vm_link(q);for(int z=0;z<q->nm;z++)if(!strcmp(q->me[z].name,nm)&&!strcmp(q->me[z].sig,sg)){bind(&q->me[z],t[3*j+2]);q->me[z].fn=jni_native;done=1;break;}}if(!done)klog("[%s] RegisterNatives: no method %s%s\n",cur->name,nm,sg);}RET(0);}
    case 216:RET(0);case 217:case 218:RET(0);
    case 219:*(u64*)(up)A(1)=JVM();RET(0);
    case 220:{Obj*o=OB(1);if(o)memcpy((void*)(up)A(4),UTF(o)+A(2),A(3)*2);return;}
    case 221:{Obj*o=OB(1);if(!o)return;Obj*t=str_u16(UTF(o)+A(2),(int)A(3));char*s=utf8of(t);memcpy((char*)(up)A(4),s,strlen(s)+1);kfree(s);return;}
    case 222:{Obj*o=OB(1);if(A(2))*(u8*)(up)A(2)=0;RET(o?(u64)(up)o->f:0);}case 223:return;
    case 226:RET(gref(OB(1)));case 227:gdel(OB(1));return;
    case 228:RET(TH->exc!=0);
    case 229:{Obj*o=(Obj*)(up)call_static("Ljava/nio/ByteBuffer;","direct","(JI)Ljava/nio/ByteBuffer;",2,A(1),(u32)A(2),0);RET(keep(o));}
    case 230:{Obj*o=OB(1);if(!o)RET(0);RET(call_virt(o,"address","()J",0,0,0));}
    case 231:{Obj*o=OB(1);RET(o?(i64)(i32)call_virt(o,"capacity","()I",0,0,0):-1);}
    case 232:RET(1);
    }
    klog("[%s] JNI function %d is not supported\n",cur->name,i);RET(0);}
#define J10(a) J(a##0)J(a##1)J(a##2)J(a##3)J(a##4)J(a##5)J(a##6)J(a##7)J(a##8)J(a##9)
#define J(n) static void j##n(Cpu*c){jni(c,n);}
J10()J10(1)J10(2)J10(3)J10(4)J10(5)J10(6)J10(7)J10(8)J10(9)J10(10)J10(11)J10(12)J10(13)J10(14)J10(15)J10(16)J10(17)J10(18)J10(19)J10(20)J10(21)J10(22)J(230)J(231)J(232)
#undef J
#define J(n) j##n,
static const Host jt[]={J10()J10(1)J10(2)J10(3)J10(4)J10(5)J10(6)J10(7)J10(8)J10(9)J10(10)J10(11)J10(12)J10(13)J10(14)J10(15)J10(16)J10(17)J10(18)J10(19)J10(20)J10(21)J10(22)J(230)J(231)J(232)};
// JavaVM: AttachCurrentThread, GetEnv and friends
static void vm_ok(Cpu*c){c->x[0]=0;}static void vm_env(Cpu*c){if(c->x[1])*(u64*)(up)c->x[1]=ENV();c->x[0]=0;}
void gl_arm_register(void);static void setup(void){if(ready)return;ready=1;arm_init();bionic_init();gl_arm_register();for(int i=0;i<NENV;i++)envtab[i]=arm_thunk(arm_host_add(jt[i]));envobj[0]=(u64)(up)envtab;int ok=arm_host_add(vm_ok),en=arm_host_add(vm_env);for(int i=0;i<8;i++)vmtab[i]=arm_thunk(ok);vmtab[4]=vmtab[6]=vmtab[7]=arm_thunk(en);vmobj[0]=(u64)(up)vmtab;}
// ---- System.loadLibrary: the library and the libraries it needs come from the APK's lib/arm64-v8a folder
static const char*abi="lib/arm64-v8a/";
static int sysl(const char*n){static const char*s[]={"libc.so","libm.so","libdl.so","liblog.so","libandroid.so","libGLESv1_CM.so","libGLESv2.so","libGLESv3.so","libEGL.so","libOpenSLES.so","libz.so","libjnigraphics.so","libstdc++.so","libvulkan.so","libmediandk.so","libaaudio.so","libOpenMAXAL.so",0};for(int i=0;s[i];i++)if(!strcmp(n,s[i]))return 1;return 0;}
static So*need(const char*n){for(So*s=so_list;s;s=s->next)if(!strcmp(s->name,n))return s;if(sysl(n))return 0;char p[300];ksnprintf(p,300,"%s%s",abi,n);u64 sz;u8*d=zip_get(p,&sz);if(!d){klog("[%s] native library %s needs %s, which is missing\n",cur->name,"?",n);return 0;}So*s=so_load(n,d,sz,need);kfree(d);if(s){extern void so_tls_update(void);so_tls_update();so_init(s);}return s;}
// where emulated code was when it crashed: library, nearest exported function, offset
static void where(u64 pc,char*o,int cap){for(So*s=so_list;s;s=s->next){u64 b=(u64)(up)s->base;if(pc<b||pc>=b+s->size+0x200000)continue;const char*best=0;u64 bv=0;typedef struct{u32 name;u8 info,other;u16 shndx;u64 value,size;}Sy;Sy*sy=(Sy*)s->symtab;for(u64 i=1;i<s->nsyms;i++){u64 v=b+sy[i].value;if(sy[i].shndx&&v<=pc&&v>=bv&&(sy[i].info&15)==2){bv=v;best=s->strtab+sy[i].name;}}ksnprintf(o,cap,"%s+0x%llx (%s+0x%llx)",s->name,pc-b,best?best:"?",best?pc-bv:0);return;}ksnprintf(o,cap,"0x%llx",pc);}
static void arm_fault(void){Cpu*c=arm_cur;if(!c)return;char w[300],l[300];where(c->pc-4,w,300);where(c->x[30],l,300);klog("[%s] native code crashed at %s, called from %s; x0=%llx x1=%llx x8=%llx\n",cur->name,w,l,c->x[0],c->x[1],c->x[8]);}
static void on_missing(const char*n){app_die("The app's native code needs a system function TriOS does not have yet:\n\n%s",n);}
static void on_unknown(Cpu*c,u32 ins){app_die("The app's native code used an ARM instruction TriOS cannot run yet (%08x at %llx).",ins,(u64)(c->pc-4));}
static void nfname(const char*c,char*o){u32 h=5381;for(const char*p=VM->pkg;*p;p++)h=h*33^(u8)*p;ksnprintf(o,64,"~%x%s",h,strlen(c)>50?c+strlen(c)-50:c);for(char*p=o;*p;p++)if(*p=='/'||*p=='\\')*p='|';}
static int st_read(const char*p,u8**d,u64*n){char b[64];nfname(p,b);File*f=fs_find(b);if(!f)return 0;*d=kmalloc(f->size+1);memcpy(*d,f->data,f->size);*n=f->size;return 1;}
static int st_write(const char*p,const u8*d,u64 n){char b[64];nfname(p,b);File*f=fs_create(b);if(!f)return 0;f->size=0;fs_write(f,0,d,n);return 1;}
static int st_del(const char*p){char b[64];nfname(p,b);File*f=fs_find(b);if(f)f->used=0;return f!=0;}
const char*jni_load(const char*name){setup();fault_hook=arm_fault;bionic_fread_=st_read;bionic_fwrite_=st_write;bionic_fdel_=st_del;arm_unknown=on_unknown;so_on_missing(on_missing);char n[200];const char*b=strrchr(name,'/');b=b?b+1:name;if(!strncmp(b,"lib",3)&&strstr(b,".so"))strlcpy(n,b,200);else ksnprintf(n,200,"lib%s.so",b);
    for(So*s=so_list;s;s=s->next)if(!strcmp(s->name,n))return 0;char p[300];ksnprintf(p,300,"%s%s",abi,n);u64 sz;u8*d=zip_get(p,&sz);if(!d){static char e[300];ksnprintf(e,300,"The app's native library %s is not in this .apk for 64-bit ARM processors.",n);return e;}
    So*s=so_load(n,d,sz,need);kfree(d);if(!s)return so_err;extern void so_tls_update(void);so_tls_update();so_init(s);u64 onload=so_sym(s,"JNI_OnLoad");if(onload){u64 a[2]={JVM(),0};Cpu*c=cpu();int l0=nloc;arm_call(c,onload,2,a);nloc=l0;}return 0;}
