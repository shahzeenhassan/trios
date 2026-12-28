// libnat.so: JNI test library (built for arm64-v8a). The JNI function table is used by index, without jni.h.
#include <stdint.h>
#include <stddef.h>
typedef void*J;typedef void**Env;
#define F(e,i) ((*(void***)(e))[i])
typedef J(*Pfn)();int snprintf(char*,size_t,const char*,...);size_t strlen(const char*);
int Java_t_Nat_add(Env e,J c,int a,int b){return a+b;}
int64_t Java_t_Nat_mul(Env e,J c,int64_t a,int64_t b){return a*b;}
double Java_t_Nat_mix(Env e,J c,float a,double b,int ci,float d,double ee,int64_t f,float g,double h,float i,double j,int k){return a+b+ci+d+ee+f+g+h+i+j+k;}
J Java_t_Nat_hello(Env e,J c,J s){const char*u=((const char*(*)(Env,J,void*))F(e,169))(e,s,0);char b[100];snprintf(b,100,"Hello, %s! (%d chars)",u,(int)((int(*)(Env,J))F(e,164))(e,s));((void(*)(Env,J,const char*))F(e,170))(e,s,u);return ((J(*)(Env,const char*))F(e,167))(e,b);}
int Java_t_Nat_sum(Env e,J c,J arr){int n=((int(*)(Env,J))F(e,171))(e,arr);int*p=((int*(*)(Env,J,void*))F(e,187))(e,arr,0);int s=0;for(int i=0;i<n;i++)s+=p[i];((void(*)(Env,J,int*,int))F(e,195))(e,arr,p,0);return s;}
J Java_t_Nat_bytes(Env e,J c,int n){J a=((J(*)(Env,int))F(e,176))(e,n);signed char b[64];for(int i=0;i<n;i++)b[i]=i*4;((void(*)(Env,J,int,int,signed char*))F(e,208))(e,a,0,n,b);return a;}
int Java_t_Nat_callback(Env e,J self,int x){J cls=((J(*)(Env,J))F(e,31))(e,self);void*m=((void*(*)(Env,J,const char*,const char*))F(e,33))(e,cls,"twice","(I)I");int r=((int(*)(Env,J,void*,...))F(e,49))(e,self,m,x);
 void*sm=((void*(*)(Env,J,const char*,const char*))F(e,113))(e,cls,"join","(Ljava/lang/String;ID)Ljava/lang/String;");J str=((J(*)(Env,J,void*,...))F(e,114))(e,cls,sm,((J(*)(Env,const char*))F(e,167))(e,"x"),3,0.5);
 const char*u=((const char*(*)(Env,J,void*))F(e,169))(e,str,0);int ok=u[0]=='x'&&u[2]=='3'&&u[4]=='0';return r+(ok?3:0);}
static J regd(Env e,J c,int x){void*f=((void*(*)(Env,J,const char*,const char*))F(e,144))(e,c,"sfield","I");int sf=((int(*)(Env,J,void*))F(e,149))(e,c,f);char b[80];snprintf(b,80,"reg %d obj %d",x,sf);return ((J(*)(Env,const char*))F(e,167))(e,b);}
static int thrower(Env e,J c){J k=((J(*)(Env,const char*))F(e,6))(e,"java/lang/IllegalStateException");((int(*)(Env,J,const char*))F(e,14))(e,k,"from native");return 0;}
static J cpu(Env e,J c){return ((J(*)(Env,const char*))F(e,167))(e,"aarch64 ok");}
int JNI_OnLoad(void*vm,void*r){Env e=0;((int(*)(void*,Env*,int))((*(void***)vm)[6]))(vm,&e,0x10006);J cls=((J(*)(Env,const char*))F(e,6))(e,"t/Nat");struct{const char*n,*s;void*f;}m[3]={{"regd","(I)Ljava/lang/String;",(void*)regd},{"thrower","()Z",(void*)thrower},{"cpu","()Ljava/lang/String;",(void*)cpu}};((int(*)(Env,J,void*,int))F(e,215))(e,cls,m,3);return 0x10006;}
