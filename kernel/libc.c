// Syscall thunks plus the C library, shared by .exe (msvcrt/ucrt names) and .dmg (libSystem names) programs.
#include "proc.h"
// ---- argument access for both calling conventions
#if B32 // every argument sits on the stack; long long and double take two slots
#define SLOT(c,i) (((u32*)(c)->r->rsp)+1+(i))
u64 A(Ctx*c,int i){return *SLOT(c,i);}
double D(Ctx*c,int i){return *(double*)SLOT(c,2*i);}
u64 RD(Ctx*c,double v){long double x=v;u8*h=c->fx->hdr;*(u16*)(h+2)=(*(u16*)(h+2)&~0x3800)|7<<11;h[4]=0x80;memcpy(c->fx->st,&x,10);return c->r->rax;} // floating results return in st(0)
static float FA(Ctx*c,int i){return *(float*)SLOT(c,i);}
#define RF(v) RD(c,(float)(v))
static i64 A64(Ctx*c,int i){return *(i64*)SLOT(c,i);}
void va_from_call(Ctx*c,VA*v,int nf,u64*st){(void)st;v->user=1;v->win=c->win;v->p=(u8*)SLOT(c,nf);v->sv=0;}
#else
#define FA(c,i) ((c)->fx->xmm[i].f[0])
#define RF(v) (c->fx->xmm[0].f[0]=(float)(v),c->r->rax)
static i64 A64(Ctx*c,int i){return A(c,i);}
u64 A(Ctx*c,int i){Regs*r=c->r;if(c->win){if(i<4)return i==0?r->r10:i==1?r->rdx:i==2?r->r8:r->r9;return ((u64*)r->rsp)[1+i];}
    if(i<6)return i==0?r->rdi:i==1?r->rsi:i==2?r->rdx:i==3?r->r10:i==4?r->r8:r->r9;return ((u64*)r->rsp)[1+i-6];}
double D(Ctx*c,int i){if(c->win&&i>=4)return ((double*)c->r->rsp)[1+i];return c->fx->xmm[i].d[0];}
u64 RD(Ctx*c,double v){c->fx->xmm[0].d[0]=v;return c->r->rax;}
void va_from_call(Ctx*c,VA*v,int nf,u64*st){ // st: 27 qwords of scratch
    v->user=1;v->win=c->win;if(c->win){u64*s=(u64*)c->r->rsp+1;for(int i=0;i<4;i++)s[i]=A(c,i);v->p=(u8*)(s+nf);return;}
    for(int i=0;i<6;i++)st[i]=A(c,i);for(int i=0;i<8;i++)st[6+2*i]=c->fx->xmm[i].q[0];
    u32*h=(u32*)(st+23);h[0]=nf*8;h[1]=48;st[24]=c->r->rsp+8;st[25]=(u64)st;v->sv=(void*)h;}
#endif
void*P(Ctx*c,int i){return uchk(A(c,i));}
void va_from_list(Ctx*c,VA*v,int i){v->user=1;v->win=c->win;v->p=P(c,i);v->sv=P(c,i);}

// ---- thunks
#if B32
#include "stdcall.h"
#endif
static const Api*find(const char*n,int os){const Api*t[]={os==1?api_win:api_mac,api_libc};for(int k=0;k<2;k++)for(const Api*a=t[k];a->name;a++)if(!strcmp(a->name,n))return a;return 0;}
void thunks_init(void){cur->os=kzalloc(sizeof(Proc));PR->seed=1;map_range(THUNKS,NSLOT*16+16,P_X);static const u8 s[]={W(0x89,0x49),W(0xC2,0x89),W(0xB8,0xC2),W(0xFF,0xB8),0xFF,W(0,0xFF),0,W(0xCD,0),W(0x80,0x0F),0x05};memcpy((void*)THUNKS,s,sizeof s);}
u64 api_thunk(const char*n,const char*lib,int os){Proc*p=PR;const Api*a=find(n,os);char m[160];ksnprintf(m,160,"%s (%s)",n,lib?lib:"?");
    for(int i=0;i<p->nslot;i++)if(a?p->slot[i]==a:p->miss[i]&&!strcmp(p->miss[i],m))return THUNKS+16+i*16;
    if(p->nslot>=NSLOT)app_die("The program imports too many functions.");
    int i=p->nslot++;p->slot[i]=a;if(!a){p->miss[i]=kstrdup(m);klog("[%s] not implemented: %s\n",cur->name,m);}
    u8*t=(u8*)THUNKS+16+i*16;
#if B32
    int pop=0;if(os==1&&a)for(int k=0;stdcall_args[k].n;k++)if(!strcmp(stdcall_args[k].n,n))pop=stdcall_args[k].b;t[0]=0xB8;*(u32*)(t+1)=i;t[5]=0xCD;t[6]=0x80;t[7]=0xC2;*(u16*)(t+8)=pop;return (u64)t;}
#else
    t[0]=0x49;t[1]=0x89;t[2]=0xCA;t[3]=0xB8;*(u32*)(t+4)=i;t[8]=0x0F;t[9]=0x05;t[10]=0xC3;return (u64)t;}
#endif
u64 api_dispatch(Ctx*c,u32 n){Proc*p=PR;if(!p||n>=(u32)p->nslot)app_die("The program made an unknown system call.");
    if(!p->slot[n])app_die("This program needs a system function that TriOS does not have yet:\n\n%s",p->miss[n]);return p->slot[n]->fn(c);}

// ---- streams
#define FSZ W(32,48) // size of the C runtime FILE record
u64 stdio_base(void){Proc*p=PR;if(!p->iob){p->iob=umalloc(FSZ*8);memset((void*)p->iob,0,FSZ*8);for(int i=0;i<3;i++)p->st[i]=(Stream){1,i,i>0,0,-1,0,0,p->iob+i*FSZ};}return p->iob;}
Stream*stream_of(u64 u){stdio_base();for(int i=0;i<64;i++)if(PR->st[i].used&&PR->st[i].ua==u)return &PR->st[i];return 0;}
static Stream*fdst(int fd){stdio_base();return fd>=0&&fd<64&&PR->st[fd].used?&PR->st[fd]:0;}
static Stream*sopen(const char*n,const char*m){File*f=fs_find(n);int w=m[0]!='r'||strchr(m,'+');if(m[0]=='r'&&!f)return 0;if(m[0]=='w'||!f)f=fs_create(n);if(!f)return 0;stdio_base();
    for(int i=3;i<64;i++)if(!PR->st[i].used){PR->st[i]=(Stream){1,3,w,0,-1,f,m[0]=='a'?f->size:0,umalloc(48)};memset((void*)PR->st[i].ua,0,48);win_dirty(0);return &PR->st[i];}return 0;}
int stream_getc(Stream*s){Proc*p=PR;if(!s)return -1;if(s->unget>=0){int c=s->unget;s->unget=-1;return c;}
    if(s->kind==0){if(p->lp>=p->ln){p->ln=con_readline(p->line,sizeof p->line);p->lp=0;if(!p->ln){s->eof=1;return -1;}}return (u8)p->line[p->lp++];}
    if(s->kind!=3||s->pos>=s->f->size){s->eof=1;return -1;}return s->f->data[s->pos++];}
void stream_put(Stream*s,const char*b,u64 n){if(!s)return;if(s->kind==3){if(s->wr){fs_write(s->f,s->pos,b,n);s->pos+=n;}}else con_write(b,n);}
int uprintf_to(Stream*s,const char*f,VA*v){char b[1024];u8 save[24];u8*p0=v->p;if(!v->win)memcpy(save,v->sv,24);int n=vfmt(b,1024,f,v);char*o=b;if(n>=1024){if(!v->win)memcpy(v->sv,save,24);else v->p=p0;o=kmalloc(n+1);vfmt(o,n+1,f,v);}stream_put(s,o,n);if(o!=b)kfree(o);return n;}
#define SOUT (stdio_base(),&PR->st[1])
void proc_exit(int code){Proc*p=PR;if(!p->exiting){p->exiting=1;while(p->natexit>0)call_user(p->atexit[--p->natexit],0,0);}if(cur->con)con_finish(code);task_exit();}

// ---- printf family
#define VC(nf) u64 st_[27];VA v;va_from_call(c,&v,nf,st_)
#define VL(i) VA v;va_from_list(c,&v,i)
F(l_printf){VC(1);return uprintf_to(SOUT,P(c,0),&v);} F(l_vprintf){VL(1);return uprintf_to(SOUT,P(c,0),&v);}
F(l_fprintf){VC(2);return uprintf_to(stream_of(A(c,0)),P(c,1),&v);} F(l_vfprintf){VL(2);return uprintf_to(stream_of(A(c,0)),P(c,1),&v);}
F(l_sprintf){VC(2);return vfmt(P(c,0),1<<20,P(c,1),&v);} F(l_vsprintf){VL(2);return vfmt(P(c,0),1<<20,P(c,1),&v);}
F(l_snprintf){VC(3);return vfmt(P(c,0),A(c,1),P(c,2),&v);} F(l_vsnprintf){VL(3);return vfmt(P(c,0),A(c,1),P(c,2),&v);}
F(l_sprintf_chk){VC(4);return vfmt(P(c,0),A(c,2),P(c,3),&v);} F(l_snprintf_chk){VC(5);return vfmt(P(c,0),A(c,1),P(c,4),&v);} F(l_vsnprintf_chk){VL(5);return vfmt(P(c,0),A(c,1),P(c,4),&v);}
F(l_wprintf){VC(1);v.win=2;char*f=w2u(P(c,0));int n=uprintf_to(SOUT,f,&v);kfree(f);return n;}
F(l_swprintf){VC(3);v.win=2;char*f=w2u(P(c,2));char b[2048];vfmt(b,2048,f,&v);kfree(f);return u2w(b,P(c,0),A(c,1));}
#define X W(1,0) // the 64-bit options argument takes two slots on 32-bit
F(l_ucrt_vfprintf){VL(4+X);return uprintf_to(stream_of(A(c,1+X)),P(c,2+X),&v);} F(l_ucrt_vsprintf){VL(5+X);return vfmt(P(c,1+X),A(c,2+X),P(c,3+X),&v);}
// ---- scanf
typedef struct{Stream*s;const char*p;int n;}Src;
static int sg(Src*s){s->n++;if(s->s)return stream_getc(s->s);return *s->p?(u8)*s->p++:-1;} static void su(Src*s,int ch){s->n--;if(ch<0)return;if(s->s)s->s->unget=ch;else s->p--;}
static int sp(int ch){return ch==' '||(ch>=9&&ch<=13);}
static u64 scan(Src*s,const char*f,VA*v){int got=0,ch;
    for(;*f;f++){if(sp(*f)){do ch=sg(s);while(sp(ch));su(s,ch);continue;}if(*f!='%'){ch=sg(s);if(ch!=(u8)*f){su(s,ch);return got?got:ch<0?-1:0;}continue;}
        f++;int sup=0,w=0,L=0,H=0;if(*f=='*'){sup=1;f++;}while(*f>='0'&&*f<='9')w=w*10+*f++-'0';for(;;f++){if(*f=='l'||*f=='L')L++;else if(*f=='z')L=W(1,2);else if(*f=='j')L=2;else if(*f=='h')H++;else if(*f=='I'&&f[1]=='6'){L=2;f+=2;}else break;}
        if(!w)w=0x7FFFFFFF;if(*f!='c'&&*f!='['&&*f!='n'){do ch=sg(s);while(sp(ch));su(s,ch);if(ch<0)return got?got:-1;}
        void*o=sup||*f=='%'?0:uchk(va_int(v));char b[64];int k=0;
        switch(*f){case 'n':*(int*)o=s->n;continue;case '%':ch=sg(s);if(ch!='%')return got;continue;
        case 'c':{if(w==0x7FFFFFFF)w=1;for(;k<w;k++){ch=sg(s);if(ch<0)return got?got:-1;if(o)((char*)o)[k]=ch;}break;}
        case 's':{for(;k<w;k++){ch=sg(s);if(ch<0||sp(ch)){su(s,ch);break;}if(o)((char*)o)[k]=ch;}if(o)((char*)o)[k]=0;break;}
        case '[':{int neg=f[1]=='^';const char*set=f+1+neg,*e=strchr(set+1,']');if(!e)return got;for(;k<w;k++){ch=sg(s);int in=0;for(const char*q=set;q<e;q++){if(q[1]=='-'&&q+2<e){if(ch>=q[0]&&ch<=q[2])in=1;q+=2;}else if(*q==ch)in=1;}if(ch<0||in==neg){su(s,ch);break;}if(o)((char*)o)[k]=ch;}if(!k)return got;if(o)((char*)o)[k]=0;f=e;break;}
        default:{int flt=*f=='f'||*f=='g'||*f=='e',hex=*f=='x'||*f=='X'||*f=='p';for(;k<w&&k<63;k++){ch=sg(s);int ok=(ch>='0'&&ch<='9')||((ch=='-'||ch=='+')&&(!k||(flt&&(b[k-1]|32)=='e')))||(flt&&(ch=='.'||(ch|32)=='e'))||((hex||*f=='i')&&((ch>='a'&&ch<='f')||(ch>='A'&&ch<='F')||(ch|32)=='x'));if(!ok){su(s,ch);break;}b[k]=ch;}b[k]=0;
            char*e;if(flt){double d=kstrtod(b,&e);if(e==b)return got;if(o){if(L)*(double*)o=d;else *(float*)o=d;}}else{i64 q=kstrtol(b,&e,hex?16:*f=='i'?0:*f=='o'?8:10);if(e==b)return got;if(o){if(L>1||(L&&!v->win&&!B32))*(i64*)o=q;else if(H==1)*(i16*)o=q;else if(H)*(i8*)o=q;else *(i32*)o=q;}}}}
        if(!sup)got++;}
    return got;}
F(l_scanf){VC(1);stdio_base();Src s={&PR->st[0]};return scan(&s,P(c,0),&v);} F(l_fscanf){VC(2);Src s={stream_of(A(c,0))};return scan(&s,P(c,1),&v);} F(l_sscanf){VC(2);Src s={0,P(c,0)};return scan(&s,P(c,1),&v);}
F(l_ucrt_vfscanf){VL(4+X);Src s={stream_of(A(c,1+X))};return scan(&s,P(c,2+X),&v);} F(l_ucrt_vsscanf){VL(5+X);Src s={0,P(c,1+X)};return scan(&s,P(c,3+X),&v);}
// ---- stdio
F(l_puts){const char*s=P(c,0);stream_put(SOUT,s,strlen(s));stream_put(SOUT,"\n",1);return 1;} F(l_putchar){char b=A(c,0);stream_put(SOUT,&b,1);return (u8)b;}
F(l_fputs){const char*s=P(c,0);stream_put(stream_of(A(c,1)),s,strlen(s));return 1;} F(l_fputc){char b=A(c,0);stream_put(stream_of(A(c,1)),&b,1);return (u8)b;}
F(l_fwrite){u64 n=A(c,1)*A(c,2);uchk(A(c,0)+n);stream_put(stream_of(A(c,3)),P(c,0),n);return A(c,2);}
F(l_fread){u64 sz=A(c,1),n=sz*A(c,2),i=0;char*b=P(c,0);Stream*s=stream_of(A(c,3));for(;i<n;i++){int ch=stream_getc(s);if(ch<0)break;b[i]=ch;}return sz?i/sz:0;}
F(l_getchar){stdio_base();return stream_getc(&PR->st[0]);} F(l_fgetc){return stream_getc(stream_of(A(c,0)));} F(l_ungetc){Stream*s=stream_of(A(c,1));if(s)s->unget=(u8)A(c,0);return A(c,0);}
F(l_fgets){char*b=P(c,0);int n=(int)A(c,1),i=0;Stream*s=stream_of(A(c,2));while(i<n-1){int ch=stream_getc(s);if(ch<0)break;b[i++]=ch;if(ch=='\n')break;}if(!i)return 0;b[i]=0;return A(c,0);}
F(l_gets){char*b=P(c,0);stdio_base();int i=0,ch;while((ch=stream_getc(&PR->st[0]))>=0&&ch!='\n')b[i++]=ch;b[i]=0;return i||ch>=0?A(c,0):0;}
F(l_fopen){Stream*s=sopen(P(c,0),P(c,1));return s?s->ua:0;} F(l_fopen_s){Stream*s=sopen(P(c,1),P(c,2));GP(P(c,0))=s?s->ua:0;return s?0:2;}
F(l_fclose){Stream*s=stream_of(A(c,0));if(s&&s->kind==3){s->used=0;ufree(s->ua);}return 0;}
static u64 seek(Stream*s,i64 o,int w){if(!s||s->kind!=3)return -1;i64 p=w==0?o:w==1?(i64)s->pos+o:(i64)s->f->size+o;if(p<0)return -1;s->pos=p;s->eof=0;s->unget=-1;return p;}
F(l_fseek){return (i64)seek(stream_of(A(c,0)),c->win?(i32)A(c,1):(i64)A(c,1),A(c,2))<0?-1:0;} F(l_fseek64){return (i64)seek(stream_of(A(c,0)),A64(c,1),A(c,W(3,2)))<0?-1:0;} F(l_ftell){Stream*s=stream_of(A(c,0));return s?s->pos:-1;} F(l_rewind){seek(stream_of(A(c,0)),0,0);return 0;}
F(l_feof){Stream*s=stream_of(A(c,0));return s?s->eof:1;} F(l_zero){(void)c;return 0;} F(l_one){(void)c;return 1;}
F(l_fileno){Stream*s=stream_of(A(c,0));return s?s-PR->st:-1;} F(l_isatty){return A(c,0)<3;}
F(l_write){stream_put(fdst(A(c,0)),P(c,1),A(c,2));return A(c,2);} F(l_read){char*b=P(c,1);u64 i=0;Stream*s=fdst(A(c,0));while(i<A(c,2)){int ch=stream_getc(s);if(ch<0)break;b[i++]=ch;if(s->kind==0&&ch=='\n')break;}return i;}
F(l_open){int fl=A(c,1),cr=c->win?0x100:0x200,tr=c->win?0x200:0x400;Stream*s=sopen(P(c,0),fl&tr?"w":fl&cr&&!fs_find(P(c,0))?"w":fl&3?"r+":"r");return s?s-PR->st:-1;}
F(l_close){Stream*s=fdst(A(c,0));if(s&&s->kind==3){s->used=0;ufree(s->ua);}return 0;} F(l_lseek){return seek(fdst(A(c,0)),c->win?(i32)A(c,1):(i64)A(c,1),A(c,2));} F(l_lseek64){return seek(fdst(A(c,0)),A64(c,1),A(c,W(3,2)));}
F(l_remove){File*f=fs_find(P(c,0));if(!f)return -1;f->used=0;win_dirty(0);return 0;}
F(l_perror){const char*s=P(c,0);char b[200];int n=ksnprintf(b,200,"%s: error\n",s);stream_put(SOUT,b,n);return 0;}
F(l_iob){stdio_base();(void)c;return PR->iob;} F(l_acrt_iob){return stdio_base()+FSZ*(A(c,0)&7);} F(l_flsbuf){char b=A(c,0);*(int*)(uchk(A(c,1))+sizeof(up))=0;stream_put(stream_of(A(c,1)),&b,1);return (u8)b;}
F(l_getch){(void)c;return con_getch(1)&0xFF;} F(l_kbhit){(void)c;Win*w=con_get();while(w->qt!=w->qh&&(w->q[w->qt].type!=EV_KEY||!w->q[w->qt].ch))w->qt=(w->qt+1)%64;if(w->qt==w->qh)yield();return w->qt!=w->qh;}
F(l_system){const char*s=(char*)P(c,0);if(s&&!stricmp(s,"cls"))con_clear();if(s&&!stricmp(s,"clear"))con_clear();if(s&&!strnicmp(s,"pause",5)){const char*m="Press any key to continue . . . ";con_write(m,strlen(m));con_getch(1);con_write("\n",1);}return 0;}
// ---- memory and strings
F(l_malloc){return umalloc(A(c,0));} F(l_calloc){u64 n=A(c,0)*A(c,1),p=umalloc(n);if(p)memset((void*)p,0,n);return p;} F(l_free){ufree(A(c,0));return 0;}
F(l_realloc){u64 p=A(c,0),n=A(c,1);if(!p)return umalloc(n);u64 o=usize((u64)P(c,0));u64 q=umalloc(n);if(q)memcpy((void*)q,(void*)p,MIN(o,n));ufree(p);return q;}
F(l_msize){return usize((u64)P(c,0));} F(l_posix_memalign){u64 al=A(c,1),p=umalloc(A(c,2)+al);GP(P(c,0))=al<=16?p:(p+al-1)&~(al-1);return 0;} F(l_aligned_alloc){u64 al=c->win?A(c,1):A(c,0),n=c->win?A(c,0):A(c,1),p=umalloc(n+al);return (p+al-1)&~(al-1);}
F(l_memcpy){memmove(P(c,0),P(c,1),A(c,2));return A(c,0);} F(l_memset){memset(P(c,0),A(c,1),A(c,2));return A(c,0);} F(l_bzero){memset(P(c,0),0,A(c,1));return 0;} F(l_memcmp){return (i64)memcmp(P(c,0),P(c,1),A(c,2));}
F(l_memchr){u8*p=P(c,0);for(u64 i=0;i<A(c,2);i++)if(p[i]==(u8)A(c,1))return (u64)(p+i);return 0;}
F(l_strlen){return strlen(P(c,0));} F(l_strnlen){char*s=P(c,0);u64 i=0;while(i<A(c,1)&&s[i])i++;return i;} F(l_strcmp){return (i64)strcmp(P(c,0),P(c,1));} F(l_strncmp){return (i64)strncmp(P(c,0),P(c,1),A(c,2));} F(l_stricmp){return (i64)stricmp(P(c,0),P(c,1));} F(l_strnicmp){return (i64)strnicmp(P(c,0),P(c,1),A(c,2));}
F(l_strcpy){char*s=P(c,1);memmove(P(c,0),s,strlen(s)+1);return A(c,0);} F(l_stpcpy){char*s=P(c,1);u64 n=strlen(s);memmove(P(c,0),s,n+1);return A(c,0)+n;} F(l_strcpy_s){strlcpy(P(c,0),P(c,2),A(c,1));return 0;} F(l_strlcpy){strlcpy(P(c,0),P(c,1),A(c,2));return strlen(P(c,1));}
F(l_strncpy){char*d=P(c,0),*s=P(c,1);u64 n=A(c,2),i=0;for(;i<n&&s[i];i++)d[i]=s[i];for(;i<n;i++)d[i]=0;return A(c,0);} F(l_strcat){char*d=P(c,0),*s=P(c,1);memmove(d+strlen(d),s,strlen(s)+1);return A(c,0);} F(l_strcat_s){char*d=P(c,0);u64 l=strlen(d);if(l<A(c,1))strlcpy(d+l,P(c,2),A(c,1)-l);return 0;}
F(l_strncat){char*d=P(c,0),*s=P(c,1);u64 n=A(c,2);d+=strlen(d);while(n--&&*s)*d++=*s++;*d=0;return A(c,0);} F(l_strchr){return (u64)strchr(P(c,0),A(c,1));} F(l_strrchr){return (u64)strrchr(P(c,0),A(c,1));} F(l_strstr){return (u64)strstr(P(c,0),P(c,1));} F(l_strdup){return ustr(P(c,0));}
F(l_strspn){char*s=P(c,0),*t=P(c,1);u64 i=0;while(s[i]&&strchr(t,s[i]))i++;return i;} F(l_strcspn){char*s=P(c,0),*t=P(c,1);u64 i=0;while(s[i]&&!strchr(t,s[i]))i++;return i;} F(l_strpbrk){char*s=P(c,0),*t=P(c,1);for(;*s;s++)if(strchr(t,*s))return (u64)s;return 0;}
static u64 tok(char*s,char*d,up*sv){if(!s)s=uchk(*sv);if(!s)return 0;while(*s&&strchr(d,*s))s++;if(!*s){*sv=0;return 0;}char*r=s;while(*s&&!strchr(d,*s))s++;if(*s){*s=0;*sv=(up)s+1;}else *sv=0;return (u64)r;}
F(l_strtok){return tok(P(c,0),P(c,1),(up*)&PR->tokp);} F(l_strtok_r){return tok(P(c,0),P(c,1),P(c,2));} F(l_strerror){(void)c;return ustr("Error");}
F(l_strrev){char*s=P(c,0);for(int i=0,j=strlen(s)-1;i<j;i++,j--){char t=s[i];s[i]=s[j];s[j]=t;}return A(c,0);} F(l_strlwr){for(char*s=P(c,0);*s;s++)if(*s>='A'&&*s<='Z')*s|=32;return A(c,0);} F(l_strupr){for(char*s=P(c,0);*s;s++)if(*s>='a'&&*s<='z')*s&=~32;return A(c,0);}
F(l_wcslen){u64 n=0;if(c->win){u16*s=P(c,0);while(s[n])n++;}else{u32*s=P(c,0);while(s[n])n++;}return n;} F(l_wcscpy){u16*d=P(c,0),*s=P(c,1);while((*d++=*s++));return A(c,0);} F(l_wcscat){u16*d=P(c,0),*s=P(c,1);while(*d)d++;while((*d++=*s++));return A(c,0);} F(l_wcscmp){u16*d=P(c,0),*s=P(c,1);while(*d&&*d==*s)d++,s++;return (i64)*d-*s;}
// ---- ctype
F(l_isalpha){int x=A(c,0)|32;return x>='a'&&x<='z';} F(l_isdigit){int x=A(c,0);return x>='0'&&x<='9';} F(l_isalnum){int x=A(c,0);return (x>='0'&&x<='9')||((x|32)>='a'&&(x|32)<='z');} F(l_isspace){return sp(A(c,0));} F(l_isupper){int x=A(c,0);return x>='A'&&x<='Z';} F(l_islower){int x=A(c,0);return x>='a'&&x<='z';} F(l_isxdigit){int x=A(c,0);return (x>='0'&&x<='9')||((x|32)>='a'&&(x|32)<='f');} F(l_isprint){int x=A(c,0);return x>=32&&x<127;} F(l_ispunct){int x=A(c,0);return x>32&&x<127&&!l_isalnum(c);}
F(l_toupper){int x=A(c,0);return x>='a'&&x<='z'?x-32:x;} F(l_tolower){int x=A(c,0);return x>='A'&&x<='Z'?x+32:x;}
F(l_maskrune){int x=A(c,0),m=A(c,1),r=0;if(x>127)return 0;if((x|32)>='a'&&(x|32)<='z')r|=0x100|(x&32?0x1000:0x8000);if(x>='0'&&x<='9')r|=0x400;if(((x|32)>='a'&&(x|32)<='f')||(x>='0'&&x<='9'))r|=0x10000;if(sp(x))r|=0x4000;if(x<32||x==127)r|=0x200;else r|=0x40000;return r&m;}
// ---- numbers
F(l_atoi){return (u64)(i64)(i32)kstrtol(P(c,0),0,10);} F(l_atoll){return kstrtol(P(c,0),0,10);} F(l_atof){return RD(c,kstrtod(P(c,0),0));} F(l_strtol){char*e;u64 r=kstrtol(P(c,0),&e,A(c,2));if(A(c,1))*(char**)P(c,1)=e;return r;} F(l_strtod){char*e;double r=kstrtod(P(c,0),&e);if(A(c,1))*(char**)P(c,1)=e;return RD(c,r);}
F(l_itoa){char t[70];u32 n=0;i64 x=(i32)A(c,0);int b=A(c,2);char*o=P(c,1);u64 v=x<0&&b==10?-x:(u32)x;do t[n++]="0123456789abcdefghijklmnopqrstuvwxyz"[v%b];while((v/=b));if(x<0&&b==10)*o++='-';while(n)*o++=t[--n];*o=0;return A(c,1);}
F(l_rand){(void)c;PR->seed=PR->seed*214013+2531011;return (u32)PR->seed>>16&0x7FFF;} F(l_rand_mac){(void)c;PR->seed=PR->seed*16807%2147483647;return PR->seed;} F(l_srand){PR->seed=(u32)A(c,0)?(u32)A(c,0):1;return 0;} F(l_arc4){(void)c;return (u32)rdrand64();} F(l_arc4u){u32 n=A(c,0);return n?rdrand64()%n:0;} F(l_abs){int x=A(c,0);return x<0?-x:x;} F(l_labs){i64 x=A64(c,0);return x<0?-x:x;}
#define M1(n,e) F(m_##n){double x=D(c,0);return RD(c,e);} F(m_##n##f){float x=FA(c,0);return RF(e);}
#define M2(n,e) F(m_##n){double x=D(c,0),y=D(c,1);return RD(c,e);} F(m_##n##f){float x=FA(c,0),y=FA(c,1);return RF(e);}
M1(sin,ksin(x))M1(cos,kcos(x))M1(tan,ktan(x))M1(asin,katan2(x,ksqrt(1-x*x)))M1(acos,katan2(ksqrt(1-x*x),x))M1(atan,katan2(x,1))M1(exp,kexp(x))M1(log,klogn(x))M1(log2,klogn(x)*1.4426950408889634)M1(log10,klogn(x)*0.4342944819032518)M1(sqrt,ksqrt(x))M1(fabs,x<0?-x:x)M1(floor,kfloor(x))M1(ceil,kceil(x))M1(round,x<0?kceil(x-0.5):kfloor(x+0.5))M1(trunc,x<0?kceil(x):kfloor(x))M1(sinh,(kexp(x)-kexp(-x))/2)M1(cosh,(kexp(x)+kexp(-x))/2)M1(tanh,x>20?1:x<-20?-1:(kexp(2*x)-1)/(kexp(2*x)+1))M1(cbrt,x<0?-kpow(-x,1/3.0):kpow(x,1/3.0))
M2(pow,kpow(x,y))M2(fmod,kfmod(x,y))M2(atan2,katan2(x,y))M2(hypot,ksqrt(x*x+y*y))M2(fmin,x<y?x:y)M2(fmax,x>y?x:y)
F(m_ldexp){double x=D(c,0);int n=A(c,W(2,c->win?1:0));return RD(c,x*kpow(2,n));} F(m_frexp){double x=D(c,0);int e=0,s=x<0;if(s)x=-x;if(x>0&&x<1e308*10){while(x>=1){x/=2;e++;}while(x<0.5){x*=2;e--;}}*(int*)uchk(A(c,W(2,c->win?1:0)))=e;return RD(c,s?-x:x);} F(m_modf){double x=D(c,0),t=x<0?kceil(x):kfloor(x);*(double*)uchk(A(c,W(2,c->win?1:0)))=t;return RD(c,x-t);}
// ---- sorting (heap sort: no recursion, calls back into the program)
static int cmpu(u64 f,u64 a,u64 b){u64 v[]={a,b};return (int)call_user(f,2,v);}
static void swp(u8*a,u8*b,u64 z){while(z--){u8 t=*a;*a++=*b;*b++=t;}}
F(l_qsort){u8*b=P(c,0);i64 n=A(c,1);u64 z=A(c,2),f=A(c,3);for(i64 s=n/2-1,e=n;e>1;){if(s>=0)s--;else{e--;swp(b,b+e*z,z);}for(i64 r=s<0?0:s+1;;){i64 k=2*r+1;if(k>=e)break;if(k+1<e&&cmpu(f,(u64)b+k*z,(u64)b+(k+1)*z)<0)k++;if(cmpu(f,(u64)b+r*z,(u64)b+k*z)>=0)break;swp(b+r*z,b+k*z,z);r=k;}}return 0;}
F(l_bsearch){u64 l=0,h=A(c,2),z=A(c,3);while(l<h){u64 m=(l+h)/2,p=A(c,1)+m*z;int r=cmpu(A(c,4),A(c,0),p);if(!r)return p;if(r<0)h=m;else l=m+1;}return 0;}
// ---- time
F(l_clock){return c->win?ticks:ticks*1000;}
static void mktm(i64 t,int*o){int y,m,d,w;civil(t,&y,&m,&d,&w);static const u16 cum[]={0,31,59,90,120,151,181,212,243,273,304,334};o[0]=t%60;o[1]=t/60%60;o[2]=t/3600%24;o[3]=d;o[4]=m-1;o[5]=y-1900;o[6]=w;o[7]=cum[m-1]+d-1+(m>2&&((y%4==0&&y%100)||y%400==0));o[8]=0;}
static const char*dn[]={"Sunday","Monday","Tuesday","Wednesday","Thursday","Friday","Saturday"},*mn[]={"January","February","March","April","May","June","July","August","September","October","November","December"};
F(l_strftime){char*o=P(c,0);u64 cap=A(c,1),n=0;const char*f=P(c,2);int*t=P(c,3);char b[40];for(;*f;f++){if(*f!='%'){b[0]=*f;b[1]=0;}else{f++;int h=t[2]%12;if(!h)h=12;switch(*f){case 'Y':ksnprintf(b,40,"%d",t[5]+1900);break;case 'y':ksnprintf(b,40,"%02d",t[5]%100);break;case 'm':ksnprintf(b,40,"%02d",t[4]+1);break;case 'd':ksnprintf(b,40,"%02d",t[3]);break;case 'H':ksnprintf(b,40,"%02d",t[2]);break;case 'I':ksnprintf(b,40,"%02d",h);break;case 'M':ksnprintf(b,40,"%02d",t[1]);break;case 'S':ksnprintf(b,40,"%02d",t[0]);break;case 'p':strlcpy(b,t[2]>11?"PM":"AM",40);break;case 'A':strlcpy(b,dn[t[6]%7],40);break;case 'a':strlcpy(b,dn[t[6]%7],4);break;case 'B':strlcpy(b,mn[t[4]%12],40);break;case 'b':strlcpy(b,mn[t[4]%12],4);break;case 'F':ksnprintf(b,40,"%d-%02d-%02d",t[5]+1900,t[4]+1,t[3]);break;case 'T':case 'X':ksnprintf(b,40,"%02d:%02d:%02d",t[2],t[1],t[0]);break;default:b[0]=*f;b[1]=0;}}u64 l=strlen(b);if(n+l>=cap)return 0;memcpy(o+n,b,l);n+=l;}o[n]=0;return n;}
#define TIMES(x,T,sl) F(l_time##x){i64 t=unix_time();if(A(c,0))*(T*)P(c,0)=t;return t;} F(l_difftime##x){return RD(c,(double)(*(T*)&(T){sl?A64(c,0):(i64)A(c,0)}-(T)(sl?A64(c,W(2,1)):(i64)A(c,1))));} F(l_localtime##x){u64 p=umalloc(64);memset((void*)p,0,64);mktm(*(T*)P(c,0),(int*)p);return p;} __attribute__((unused)) F(l_localtime_r##x){mktm(*(T*)P(c,0),P(c,1));return A(c,1);} F(l_localtime_s##x){mktm(*(T*)P(c,1),P(c,0));return 0;} F(l_ctime##x){int t[9];mktm(*(T*)P(c,0),t);return tmtext(t);}
static u64 tmtext(int*t){char b[64];ksnprintf(b,64,"%.3s %.3s %2d %02d:%02d:%02d %d\n",dn[t[6]%7],mn[t[4]%12],t[3],t[2],t[1],t[0],t[5]+1900);return ustr(b);}
TIMES(,up,0) TIMES(64,i64,1) TIMES(32,i32,0)
F(l_asctime){int*t=P(c,0);char b[64];ksnprintf(b,64,"%.3s %.3s %2d %02d:%02d:%02d %d\n",dn[t[6]%7],mn[t[4]%12],t[3],t[2],t[1],t[0],t[5]+1900);return ustr(b);}
// ---- process
F(l_exit){proc_exit(A(c,0));} F(l_quick){PR->natexit=0;proc_exit(A(c,0));} F(l_abort){(void)c;app_die("The program aborted itself.");}
F(l_atexit){if(PR->natexit<64)PR->atexit[PR->natexit++]=A(c,0);return c->win?A(c,0):0;} F(l_atexit0){if(PR->natexit<64)PR->atexit[PR->natexit++]=A(c,0);return 0;} F(l_onexit_reg){if(PR->natexit<64)PR->atexit[PR->natexit++]=A(c,1);return 0;}
F(l_errno){(void)c;if(!PR->errnop)PR->errnop=umalloc(16);return PR->errnop;} F(l_getenv){(void)c;return 0;}
F(l_assert_mac){app_die("Assertion failed: %s, %s:%d",(char*)P(c,3),(char*)P(c,1),(int)A(c,2));} F(l_assert_win){app_die("Assertion failed: %s, %s:%d",(char*)P(c,0),(char*)P(c,1),(int)A(c,2));}
#if B32
F(l_setjmp){u32*b=P(c,0);Regs*r=c->r;b[0]=r->rbp;b[1]=r->rbx;b[2]=r->rdi;b[3]=r->rsi;b[4]=r->rsp+4;b[5]=RET_ADDR(c);return 0;}
F(l_longjmp){u32*b=P(c,0);int v=A(c,1);Regs*r=c->r;r->rbp=b[0];r->rbx=b[1];r->rdi=b[2];r->rsi=b[3];r->rsp=b[4];r->rip=(up)uchk(b[5]);return v?v:1;}
#else
F(l_setjmp){u64*b=P(c,0);Regs*r=c->r;b[0]=r->rbx;b[1]=r->rbp;b[2]=r->rdi;b[3]=r->rsi;b[4]=r->r12;b[5]=r->r13;b[6]=r->r14;b[7]=r->r15;b[8]=r->rsp+8;b[9]=RET_ADDR(c);if(c->win)for(int i=0;i<10;i++)b[10+i]=c->fx->xmm[6+i].q[0];return 0;}
F(l_longjmp){u64*b=P(c,0);int v=A(c,1);Regs*r=c->r;r->rbx=b[0];r->rbp=b[1];r->rdi=b[2];r->rsi=b[3];r->r12=b[4];r->r13=b[5];r->r14=b[6];r->r15=b[7];r->rsp=b[8];r->rip=(u64)uchk(b[9]);if(c->win)for(int i=0;i<10;i++)c->fx->xmm[6+i].q[0]=b[10+i];return v?v:1;}
#endif
F(l_initterm){up*a=P(c,0),*e=P(c,1);for(;a<e;a++)if(*a)call_user(*a,0,0);return 0;} F(l_initterm_e){up*a=P(c,0),*e=P(c,1);for(;a<e;a++)if(*a){int r=call_user(*a,0,0);if(r)return r;}return 0;}
F(l_getmainargs){*(int*)P(c,0)=PR->argc;GP(P(c,1))=PR->argv;GP(P(c,2))=PR->env;return 0;}
static u64 cell(u64 v){u64 p=umalloc(8);*(u64*)p=v;return p;}
F(l_pargc){(void)c;return cell(PR->argc);} F(l_pargv){(void)c;return cell(PR->argv);} F(l_env){(void)c;return PR->env;} F(l_pcmd){(void)c;return cell(PR->cmdline);} F(l_pzero){(void)c;return cell(0);} F(l_setlocale){(void)c;return ustr("C");}
F(l_usleep){sleep_ms(((u32)A(c,0)+999)/1000);return 0;} F(l_sleep){sleep_ms(A(c,0)*1000);return 0;} F(l_nanosleep){i64*t=P(c,0);sleep_ms(t[0]*1000+(t[1]+999999)/1000000);return 0;}
F(l_gettimeofday){i64*t=P(c,0);if(t){t[0]=unix_time();t[1]=ticks%1000*1000;}return 0;} F(l_clock_gettime){i64*t=P(c,1);t[0]=A(c,0)?ticks/1000:unix_time();t[1]=ticks%1000*1000000;return 0;}
F(l_cp){(void)c;return 65001;} F(l_localeconv){(void)c;u64 p=umalloc(152),e=ustr(""),d=ustr(".");memset((void*)p,0,152);up*q=(up*)p;q[0]=d;for(int i=1;i<10;i++)q[i]=e;memset((void*)(p+W(40,80)),127,8);if(c->win)for(int i=W(12,11);i<W(20,19);i++)q[i]=p+144;return p;}
F(l_wctomb){char b[8];int n=utf8_enc((u32)A(c,1)&(c->win?0xFFFF:~0u),b);if(!A(c,0))return 0;memcpy(P(c,0),b,n);return n;} F(l_mbtowc){const char*s=P(c,1),*t=s;if(!s||!A(c,2))return 0;int ch=utf8_dec(&t);if(A(c,0)){if(c->win)*(u16*)P(c,0)=ch;else *(u32*)P(c,0)=ch;}return ch?t-s:0;}
#define MM(n) {#n,m_##n},{#n "f",m_##n##f}
const Api api_libc[]={
{"printf",l_printf},{"vprintf",l_vprintf},{"fprintf",l_fprintf},{"vfprintf",l_vfprintf},{"sprintf",l_sprintf},{"vsprintf",l_vsprintf},{"snprintf",l_snprintf},{"_snprintf",l_snprintf},{"vsnprintf",l_vsnprintf},{"_vsnprintf",l_vsnprintf},{"sprintf_s",l_snprintf},{"__sprintf_chk",l_sprintf_chk},{"__snprintf_chk",l_snprintf_chk},{"__vsnprintf_chk",l_vsnprintf_chk},{"wprintf",l_wprintf},{"swprintf",l_swprintf},{"swprintf_s",l_swprintf},{"_snwprintf",l_swprintf},{"__stdio_common_vfprintf",l_ucrt_vfprintf},{"__stdio_common_vfprintf_s",l_ucrt_vfprintf},{"__stdio_common_vsprintf",l_ucrt_vsprintf},{"__stdio_common_vsprintf_s",l_ucrt_vsprintf},
{"scanf",l_scanf},{"scanf_s",l_scanf},{"fscanf",l_fscanf},{"sscanf",l_sscanf},{"__stdio_common_vfscanf",l_ucrt_vfscanf},{"__stdio_common_vsscanf",l_ucrt_vsscanf},{"puts",l_puts},{"putchar",l_putchar},{"fputs",l_fputs},{"fputc",l_fputc},{"putc",l_fputc},{"fwrite",l_fwrite},{"fread",l_fread},{"getchar",l_getchar},{"fgetc",l_fgetc},{"getc",l_fgetc},{"ungetc",l_ungetc},{"fgets",l_fgets},{"gets",l_gets},{"fopen",l_fopen},{"fopen_s",l_fopen_s},{"fclose",l_fclose},{"fseek",l_fseek},{"_fseeki64",l_fseek64},{"ftell",l_ftell},{"_ftelli64",l_ftell},{"rewind",l_rewind},{"feof",l_feof},{"ferror",l_zero},{"clearerr",l_zero},{"fflush",l_zero},{"setvbuf",l_zero},{"setbuf",l_zero},{"fileno",l_fileno},{"_fileno",l_fileno},{"_isatty",l_isatty},{"isatty",l_isatty},{"write",l_write},{"_write",l_write},{"read",l_read},{"_read",l_read},{"open",l_open},{"_open",l_open},{"close",l_close},{"_close",l_close},{"lseek",l_lseek},{"_lseek",l_lseek},{"_lseeki64",l_lseek64},{"remove",l_remove},{"unlink",l_remove},{"_unlink",l_remove},{"perror",l_perror},{"__iob_func",l_iob},{"__acrt_iob_func",l_acrt_iob},{"_flsbuf",l_flsbuf},{"__swbuf",l_flsbuf},{"_setmode",l_zero},{"_getch",l_getch},{"getch",l_getch},{"_getche",l_getch},{"_kbhit",l_kbhit},{"kbhit",l_kbhit},{"system",l_system},{"_lock_file",l_zero},{"_unlock_file",l_zero},{"_lock",l_zero},{"_unlock",l_zero},
{"malloc",l_malloc},{"calloc",l_calloc},{"free",l_free},{"realloc",l_realloc},{"reallocf",l_realloc},{"_msize",l_msize},{"malloc_size",l_msize},{"posix_memalign",l_posix_memalign},{"aligned_alloc",l_aligned_alloc},{"_aligned_malloc",l_aligned_alloc},{"memcpy",l_memcpy},{"memmove",l_memcpy},{"__memcpy_chk",l_memcpy},{"__memmove_chk",l_memcpy},{"memset",l_memset},{"__memset_chk",l_memset},{"bzero",l_bzero},{"__bzero",l_bzero},{"memcmp",l_memcmp},{"memchr",l_memchr},{"strlen",l_strlen},{"strnlen",l_strnlen},{"strcmp",l_strcmp},{"strcoll",l_strcmp},{"strncmp",l_strncmp},{"_stricmp",l_stricmp},{"stricmp",l_stricmp},{"strcasecmp",l_stricmp},{"_strnicmp",l_strnicmp},{"strncasecmp",l_strnicmp},{"strcpy",l_strcpy},{"__strcpy_chk",l_strcpy},{"stpcpy",l_stpcpy},{"__stpcpy_chk",l_stpcpy},{"strcpy_s",l_strcpy_s},{"strlcpy",l_strlcpy},{"__strlcpy_chk",l_strlcpy},{"strncpy",l_strncpy},{"__strncpy_chk",l_strncpy},{"strcat",l_strcat},{"__strcat_chk",l_strcat},{"strcat_s",l_strcat_s},{"strncat",l_strncat},{"__strncat_chk",l_strncat},{"strchr",l_strchr},{"strrchr",l_strrchr},{"strstr",l_strstr},{"strdup",l_strdup},{"_strdup",l_strdup},{"strspn",l_strspn},{"strcspn",l_strcspn},{"strpbrk",l_strpbrk},{"strtok",l_strtok},{"strtok_r",l_strtok_r},{"strtok_s",l_strtok_r},{"strerror",l_strerror},{"_strrev",l_strrev},{"_strlwr",l_strlwr},{"_strupr",l_strupr},{"wcslen",l_wcslen},{"wcscpy",l_wcscpy},{"wcscat",l_wcscat},{"wcscmp",l_wcscmp},
{"isalpha",l_isalpha},{"isdigit",l_isdigit},{"isalnum",l_isalnum},{"isspace",l_isspace},{"isupper",l_isupper},{"islower",l_islower},{"isxdigit",l_isxdigit},{"isprint",l_isprint},{"ispunct",l_ispunct},{"toupper",l_toupper},{"tolower",l_tolower},{"__toupper",l_toupper},{"__tolower",l_tolower},{"__maskrune",l_maskrune},{"atoi",l_atoi},{"atol",l_atoi},{"atoll",l_atoll},{"_atoi64",l_atoll},{"atof",l_atof},{"strtol",l_strtol},{"strtoul",l_strtol},{"strtoll",l_strtol},{"strtoull",l_strtol},{"_strtoi64",l_strtol},{"_strtoui64",l_strtol},{"strtod",l_strtod},{"_itoa",l_itoa},{"itoa",l_itoa},{"_ltoa",l_itoa},{"random",l_rand_mac},{"rand",l_rand},{"srand",l_srand},{"srandom",l_srand},{"arc4random",l_arc4},{"arc4random_uniform",l_arc4u},{"abs",l_abs},{"labs",W(l_abs,l_labs)},{"llabs",l_labs},
MM(sin),MM(cos),MM(tan),MM(asin),MM(acos),MM(atan),MM(exp),MM(log),MM(log2),MM(log10),MM(sqrt),MM(fabs),MM(floor),MM(ceil),MM(round),MM(trunc),MM(sinh),MM(cosh),MM(tanh),MM(cbrt),MM(pow),MM(fmod),MM(atan2),MM(hypot),MM(fmin),MM(fmax),{"ldexp",m_ldexp},{"frexp",m_frexp},{"modf",m_modf},
{"qsort",l_qsort},{"bsearch",l_bsearch},{"time",l_time},{"_time64",l_time64},{"_time32",l_time32},{"clock",l_clock},{"difftime",l_difftime},{"_difftime64",l_difftime64},{"_difftime32",l_difftime32},{"localtime",l_localtime},{"_localtime64",l_localtime64},{"_localtime32",l_localtime32},{"gmtime",l_localtime},{"_gmtime64",l_localtime64},{"_gmtime32",l_localtime32},{"localtime_r",l_localtime_r},{"gmtime_r",l_localtime_r},{"localtime_s",l_localtime_s},{"_localtime64_s",l_localtime_s64},{"_localtime32_s",l_localtime_s32},{"strftime",l_strftime},{"ctime",l_ctime},{"_ctime64",l_ctime64},{"_ctime32",l_ctime32},{"asctime",l_asctime},
{"exit",l_exit},{"_exit",l_quick},{"_Exit",l_quick},{"_cexit",l_zero},{"_c_exit",l_zero},{"abort",l_abort},{"terminate",l_abort},{"__stack_chk_fail",l_abort},{"atexit",l_atexit0},{"_crt_atexit",l_atexit0},{"_onexit",l_atexit},{"__dllonexit",l_atexit},{"_register_onexit_function",l_onexit_reg},{"_initialize_onexit_table",l_zero},{"__cxa_atexit",l_zero},{"_errno",l_errno},{"__error",l_errno},{"getenv",l_getenv},{"__assert_rtn",l_assert_mac},{"_assert",l_assert_win},{"_setjmp",l_setjmp},{"_setjmp3",l_setjmp},{"_setjmpex",l_setjmp},{"__intrinsic_setjmp",l_setjmp},{"__intrinsic_setjmpex",l_setjmp},{"setjmp",l_setjmp},{"sigsetjmp",l_setjmp},{"longjmp",l_longjmp},{"_longjmp",l_longjmp},{"siglongjmp",l_longjmp},{"signal",l_zero},{"_initterm",l_initterm},{"_initterm_e",l_initterm_e},{"__getmainargs",l_getmainargs},{"__set_app_type",l_zero},{"_set_app_type",l_zero},{"__setusermatherr",l_zero},{"_amsg_exit",l_exit},{"_configthreadlocale",l_zero},{"_configure_narrow_argv",l_zero},{"_initialize_narrow_environment",l_zero},{"_get_initial_narrow_environment",l_env},{"_get_narrow_winmain_command_line",l_pzero},{"__p___argc",l_pargc},{"__p___argv",l_pargv},{"__p__environ",l_pzero},{"__p__acmdln",l_pcmd},{"__p___initenv",l_pzero},{"__p__commode",l_pzero},{"__p__fmode",l_pzero},{"_set_fmode",l_zero},{"_set_new_mode",l_zero},{"_controlfp_s",l_zero},{"_controlfp",l_zero},{"_register_thread_local_exe_atexit_callback",l_zero},{"_seh_filter_exe",l_zero},{"setlocale",l_setlocale},{"usleep",l_usleep},{"sleep",l_sleep},{"nanosleep",l_nanosleep},{"gettimeofday",l_gettimeofday},{"clock_gettime",l_clock_gettime},{"getpid",l_one},{"___lc_codepage_func",l_cp},{"___mb_cur_max_func",l_one},{"__mb_cur_max_func",l_one},{"localeconv",l_localeconv},{"_ismbblead",l_zero},{"wctomb",l_wctomb},{"wcrtomb",l_wctomb},{"mbtowc",l_mbtowc},{"mbrtowc",l_mbtowc},
{0,0}};
