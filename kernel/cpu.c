// CPU tables, paging, ring-3 address spaces, preemptive scheduler, timer, keyboard, mouse, clock.
#include "proc.h"
extern up isr_table[]; extern void syscall_entry(void),task_tramp(void),gdt_load(void*);
extern void call_user_raw_v(void); extern u64 call_user_raw(Regs*,Fx*,u64*); extern void ret_user_raw(u64,u64) __attribute__((noreturn));
extern void switch_to(u64*,u64);
Task tasks[32], *cur; volatile u64 ticks; u64 ksp;
#if B32
struct { u32 link,esp0,ss0,rest[22]; u16 r3,iomap; } PACKED tss;
#else
struct { u32 r0; u64 rsp[3]; u64 r1; u64 ist[7]; u64 r2; u16 r3, iomap; } PACKED tss;
#endif
u8 bootstack[65536] __attribute__((aligned(16))); extern u8 bootstack_top[]; asm(".globl bootstack_top\n.set bootstack_top, bootstack+65536");
__attribute__((unused)) static u8 dfstack[8192] __attribute__((aligned(16)));
static u64 gdt[8]; static struct { u16 lo,sel; u8 ist,type; u16 mid; u32 hi,z; } PACKED idt[256];
#define KPML4 ((u64*)0x70000)
static void wrmsr(u32 m,u64 v){asm volatile("wrmsr"::"c"(m),"a"((u32)v),"d"((u32)(v>>32)));}
__attribute__((unused)) static u64 rdmsr(u32 m){u32 a,d;asm volatile("rdmsr":"=a"(a),"=d"(d):"c"(m));return (u64)d<<32|a;}
static u64 rdcr2(void){up v;asm volatile("mov %%cr2,%0":"=r"(v));return v;}
static void wrcr3(u64 v){asm volatile("mov %0,%%cr3"::"r"((up)v):"memory");}
static void invlpg(u64 a){asm volatile("invlpg (%0)"::"r"((up)a):"memory");}
u64 rdrand64(void){static u64 s;u32 a,d;asm volatile("rdtsc":"=a"(a),"=d"(d));s^=((u64)d<<32|a)+0x9E3779B97F4A7C15ull;s^=s<<13;s^=s>>7;s^=s<<17;return s*0x2545F4914F6CDD1Dull;}

// ---- physical pages
static u64 pbump,pend,pfree,pfreen;
u64 pages_free(void){return pfreen+(pend-pbump)/4096;}
static u64 page_alloc(void){u64 p; if(pfree){p=pfree;pfree=*(u64*)P2V(p);pfreen--;}else if(pbump<pend){p=pbump;pbump+=4096;}
    else{if(cur->app)app_die("The system ran out of memory.");klog("no pages\n");for(;;)asm("cli;hlt");} memset(P2V(p),0,4096);return p;}
static void page_free(u64 p){*(u64*)P2V(p)=pfree;pfree=p;pfreen++;}

// ---- user address spaces
#if B32
#define PMASK 0xFFFFF000u
#define KPD ((u32*)P2V(0x70000))
typedef u32 Pte;
static Pte*pte(u64 va,int make){u32*e=(u32*)P2V(cur->cr3)+(va>>22);if(!(*e&1)){if(!make)return 0;*e=page_alloc()|7;}return (u32*)P2V(*e&PMASK)+(va>>12&1023);}
static u32 pflags(int prot){return 5|(prot&P_W?2:0);}
#else
typedef u64 Pte;
#define NX (1ull<<63)
#define PMASK 0x000FFFFFFFFFF000ull
static u64 *pte(u64 va,int make){u64*t=(u64*)cur->cr3;for(int s=39;s>12;s-=9){u64*e=&t[va>>s&511];if(!(*e&1)){if(!make)return 0;*e=page_alloc()|7;}t=(u64*)(*e&PMASK);}return &t[va>>12&511];}
static u64 pflags(int prot){return 5|(prot&P_W?2:0)|(prot&P_X?0:NX);}
#endif
void vma_add(u64 s,u64 e,int prot){Vma*v=kmalloc(sizeof*v);*v=(Vma){s&~4095ull,(e+4095)&~4095ull,prot,cur->vmas};cur->vmas=v;}
int map_range(u64 va,u64 len,int prot){u64 e=(va+len+4095)&~4095ull;va&=~4095ull;if(va<UMIN||e>UMAX||e<va||e-va>(1ull<<30))return -1;
    for(u64 a=va;a<e;a+=4096){Pte*p=pte(a,1);if(!(*p&1))*p=page_alloc()|pflags(prot);}vma_add(va,e,prot);return 0;}
void protect(u64 va,u64 len,int prot){for(u64 a=va&~4095ull;a<va+len;a+=4096){Pte*p=pte(a,1);*p=(*p&1?*p&PMASK:page_alloc())|pflags(prot);invlpg(a);}}
#if B32
void user_space_init(void){cur->cr3=page_alloc();memcpy((u32*)P2V(cur->cr3)+256,KPD+256,1024);wrcr3(cur->cr3);cur->uheap=UHEAP;cur->uheap_end=UHEAP+UHEAP_LEN;cur->vnext=UVALLOC;
#else
void user_space_init(void){u64*m=(u64*)page_alloc(),*d=(u64*)page_alloc();u64*k=(u64*)(KPML4[0]&PMASK);for(int i=0;i<4;i++)d[i]=k[i];m[0]=(u64)d|7;
    cur->cr3=(u64)m;wrcr3(cur->cr3);cur->uheap=UHEAP;cur->uheap_end=UHEAP+UHEAP_LEN;cur->vnext=UVALLOC;
#endif
    vma_add(UHEAP,cur->uheap_end,P_W);vma_add(USTACK_TOP-(1<<23),USTACK_TOP,P_W);thunks_init();}
#if B32
static void free_tables(u64 t,int a,int b){(void)a;(void)b;u32*d=P2V(t);for(int i=0;i<256;i++)if(d[i]&1){u32*q=P2V(d[i]&PMASK);for(int k=0;k<1024;k++)if(q[k]&1)page_free(q[k]&PMASK);page_free(d[i]&PMASK);}page_free(t);}
#else
static void free_tables(u64 t,int lvl,int top){for(int i=0;i<512;i++){u64 e=((u64*)t)[i];if(!(e&1)||(e&0x80))continue;
        if(top==1&&i<4)continue; if(lvl>1)free_tables(e&PMASK,lvl-1,top==2&&i==0?1:0);else page_free(e&PMASK);}page_free(t);}
#endif
void *uchk(u64 p){if(p&&(p<UMIN||p>=UMAX))app_die("The program used a bad memory address (0x%llx).",p);return (void*)p;}
static int demand(u64 a){if(!cur||!cur->cr3)return 0;for(Vma*v=cur->vmas;v;v=v->next)if(a>=v->s&&a<v->e){Pte*p=pte(a,1);if(*p&1)return 0;*p=page_alloc()|pflags(v->prot);return 1;}return 0;}
// user heap: power-of-two size classes, 16-byte header
u64 umalloc(u64 n){int c=5;while((1ull<<c)<n+16)c++;if(c>32)return 0;u64 p=cur->ufreelist[c];if(p)cur->ufreelist[c]=*(u64*)(p+16);
    else{p=cur->uheap;if(p+(1ull<<c)>cur->uheap_end)return 0;cur->uheap+=1ull<<c;}*(u64*)p=n;*(u64*)(p+8)=0xA110C000|c;return p+16;}
void ufree(u64 p){if(!p)return;uchk(p);u64 h=*(u64*)(p-8);int c=h&63;if((h&~63ull)!=0xA110C000||c>32)return;*(u64*)(p-8)=0;*(u64*)p=cur->ufreelist[c];cur->ufreelist[c]=p-16;}
u64 usize(u64 p){return *(u64*)(p-16);}
#if B32
static void loadgs(u64 t){gdt[5]=0x00CFF2000000FFFFull|(t&0xFFFFFF)<<16|(t>>24&0xFF)<<56;} // programs reach it through fs:
#else
static void loadgs(u64 v){wrmsr(0xC0000101,v);}
#endif
void set_gs(u64 v){cur->gsbase=v;loadgs(v);}
u64 ustr(const char*s){u64 n=strlen(s)+1,p=umalloc(n);memcpy((void*)p,s,n);return p;}

// ---- scheduler
static void set_ksp(u64 v){ksp=v;W(tss.esp0,tss.rsp[0])=v;}
void schedule(void){
    Task*n=0;
    for(int i=1;i<32;i++){Task*t=&tasks[i];if(t->state==T_WAIT&&t->wake<=ticks)t->state=T_READY;}
    if(tasks[1].state==T_READY&&cur!=&tasks[1])n=&tasks[1];
    for(int i=1;i<=32&&!n;i++){Task*t=&tasks[(cur->id+i)%32];if(t->id>1&&t->state==T_READY)n=t;}
    if(!n)n=cur->state==T_READY?cur:&tasks[0];
    if(n==cur)return;
    Task*o=cur;o->top_ksp=ksp;cur=n;set_ksp(n->top_ksp);wrcr3(n->cr3?n->cr3:0x70000);loadgs(n->gsbase);switch_to(&o->rsp,n->rsp);
}
void yield(void){asm volatile("sti;nop;nop;cli");schedule();}
void wait_until(u64 d){cur->state=T_WAIT;cur->wake=d;schedule();}
void wake(Task*t){if(t&&t->state==T_WAIT)t->state=T_READY;}
void sleep_ms(u64 ms){u64 e=ticks+ms;if(!ms)yield();while(ticks<e)wait_until(e);}
void task_main(void){cur->fn(cur->arg);task_exit();}
Task *task_new(const char*name,void(*fn)(void*),void*arg,int app){
    for(int i=1;i<32;i++)if(tasks[i].state==T_FREE&&!tasks[i].kstack){Task*t=&tasks[i];memset(t,0,sizeof*t);t->id=i;t->app=app;strlcpy(t->name,name,48);t->fn=fn;t->arg=arg;
        Task*c=cur;cur=&tasks[0];t->kstack=kmalloc(512*1024);cur=c;t->top_ksp=((u64)t->kstack+512*1024)&~15ull;up*s=(up*)t->top_ksp;*--s=0;*--s=(up)task_tramp;for(int k=0;k<W(4,6);k++)*--s=0;t->rsp=(u64)s;t->state=T_READY;return t;}
    return 0;}
void task_kill(Task*t){ // t must not be running
    if(!t->grp)for(int i=1;i<32;i++)if(&tasks[i]!=cur&&tasks[i].kstack&&tasks[i].grp==t->id)task_kill(&tasks[i]);
    wm_drop_task(t);if(t->cr3)free_tables(t->cr3,4,2);heap_free_owner(t->id);kfree(t->kstack);t->kstack=0;t->cr3=0;t->state=T_FREE;klog("[%s] closed; kernel heap %lld KB, app pages free %lld\n",t->name,heap_used()/1024,pages_free());}
static Task*dead;
void reap(void){if(dead){Task*t=dead;dead=0;task_kill(t);}}
void task_exit(void){while(dead)yield();dead=cur;cur->state=T_FREE;schedule();for(;;);}
void(*fault_hook)(void);
void app_die(const char*f,...){char b[512];va_list ap;va_start(ap,f);VA v=KVA(ap);vfmt(b,sizeof b,f,&v);va_end(ap);klog("[%s] died: %s\n",cur->name,b);
    if(!cur->app)for(;;)asm("cli;hlt");
    char t[80];ksnprintf(t,80,"%s stopped",cur->name);msgbox(t,b,0);if(cur->grp){Task*m=&tasks[cur->grp];cur->grp=0;cur->app=1;task_kill(m);}task_exit();}

// ---- callbacks into ring 3
u64 call_user(u64 fn,int n,const u64*a){
    uchk(fn);Regs r=*cur->ur;static Fx clean;Fx fx=clean;*(u16*)fx.hdr=0x37F;*(u32*)(fx.hdr+24)=0x1F80;
    u64 sp=(cur->ur->rsp-256)&~15ull;int win=cur->os_kind==1,k=W(0,win?4:6);(void)win;
    if(n>k){sp-=((n-k)*sizeof(up)+15)&~15;for(int i=k;i<n;i++)((up*)sp)[i-k]=a[i];}
#if B32
    sp-=4;*(u32*)sp=THUNKS;r.ds=r.es=0x23;r.fs=0x2B;r.gs=0;
#else
    if(win)sp-=32;sp-=8;*(u64*)sp=THUNKS;
    u64*wr[]={&r.rcx,&r.rdx,&r.r8,&r.r9},*mr[]={&r.rdi,&r.rsi,&r.rdx,&r.rcx,&r.r8,&r.r9};
    for(int i=0;i<n&&i<k;i++)*(win?wr:mr)[i]=a[i];
#endif
    r.rip=fn;r.rsp=sp;r.rax=0;r.rflags=0x202;r.cs=W(0x1B,0x2B);r.ss=0x23;
    u64 os=cur->cb_sp,ok=ksp;Regs*ou=cur->ur;Fx*of=cur->ufx;
    u64 v=call_user_raw(&r,&fx,&cur->cb_sp);
    cur->cb_sp=os;cur->ur=ou;cur->ufx=of;set_ksp(ok);return v;}

// ---- traps
static void kbd(void),mouse(void);
void trap(Regs*r,Fx*fx){
    if(r->vec==0x80){cur->ur=r;cur->ufx=fx;u32 n=(u32)r->rax;if(n==0xFFFF)ret_user_raw(cur->cb_sp,W(r->rdx,r->r10));
        Ctx c={r,fx,cur->os_kind==1};u64 v=api_dispatch(&c,n);r->rax=v;W(if(n!=0xFFFE)r->rdx=v>>32,(void)0);return;}
    if(r->vec>=32){int q=r->vec-32;if(q==7||q==15){outb(0xA0,0x20);outb(0x20,0x20);return;}
        if(q==0)ticks++;else if(q==1)kbd();else if(q==12)mouse();
        if(q>=8)outb(0xA0,0x20);outb(0x20,0x20);
        if(q==0)cur->cputicks++; if((r->cs&3)&&(q==0||tasks[1].state==T_READY))schedule(); return;}
    if(r->vec==14&&!(r->err&1)&&demand(rdcr2()))return;
    static const char*nm[]={"divided by zero","hit a debug trap","","hit a breakpoint","overflowed","went out of bounds","ran an unsupported instruction","","double-faulted","","","","","broke a protection rule","used memory it does not own","","did an invalid calculation","used misaligned data","","did an invalid SIMD calculation"};
    klog("trap %lld err %llx rip %llx cr2 %llx rsp %llx task %s cs %llx\n",(u64)r->vec,(u64)r->err,(u64)r->rip,rdcr2(),(u64)r->rsp,cur?cur->name:"-",(u64)r->cs);
    if(!cur||!cur->app||r->vec==8){for(;;)asm("cli;hlt");}
    if(fault_hook)fault_hook();
    if(r->vec==14)app_die("The program used memory it does not own (address 0x%llx, at 0x%llx).",rdcr2(),(u64)r->rip);
    app_die("The program %s (at 0x%llx).",r->vec<20?nm[r->vec]:"crashed",(u64)r->rip);
}

// ---- keyboard, mouse, clock
static void kbd(void){static int ext;int c=inb(0x60);if(c==0xE0){ext=1;return;}wm_input_key(c&0x7F,!(c&0x80),ext);ext=0;wake(&tasks[1]);}
static int wheel;static void mouse(void){static u8 p[4];static int n;u8 c=inb(0x60);if(n==0&&(!(c&8)||(c&0xC0)))return;p[n++]=c;if(n<(wheel?4:3))return;n=0;
    wm_input_mouse(p[1]-((p[0]&0x10)<<4),-(p[2]-((p[0]&0x20)<<3)),p[0]&7,wheel?(i8)p[3]:0);wake(&tasks[1]);}
static void w1(void){for(int i=0;i<100000&&(inb(0x64)&2);i++);}
static int rd(void){for(int i=0;i<1000000;i++)if(inb(0x64)&1)return inb(0x60);return -1;}
static void mcmd(int c){w1();outb(0x64,0xD4);w1();outb(0x60,c);rd();}
static int cm(int r){outb(0x70,r);return inb(0x71);}
void rtc_now(int*y,int*mo,int*d,int*h,int*mi,int*s){while(cm(10)&0x80);int v[6],r[]={9,8,7,4,2,0},b=cm(11);for(int i=0;i<6;i++)v[i]=cm(r[i]);int pm=v[3]&0x80;v[3]&=0x7F;
    if(!(b&4))for(int i=0;i<6;i++)v[i]=(v[i]>>4)*10+(v[i]&15);if(!(b&2)){v[3]%=12;if(pm)v[3]+=12;}*y=2000+v[0];*mo=v[1];*d=v[2];*h=v[3];*mi=v[4];*s=v[5];}
static i64 days(int y,int m,int d){y-=m<=2;i64 e=y/400;u32 yo=y-e*400,doy=(153*(m+(m>2?-3:9))+2)/5+d-1;return e*146097+yo*365+yo/4-yo/100+doy-719468;}
i64 unix_time(void){static i64 base;static u64 at;if(!base||ticks-at>600000){int y,mo,d,h,m,s;rtc_now(&y,&mo,&d,&h,&m,&s);base=days(y,mo,d)*86400+h*3600+m*60+s;at=ticks;}return base+(ticks-at)/1000;}
void civil(i64 t,int*y,int*mo,int*d,int*wd){i64 z=t/86400;*wd=(z+4)%7;z+=719468;i64 e=z/146097;u32 doe=z-e*146097,yoe=(doe-doe/1460+doe/36524-doe/146096)/365,doy=doe-(365*yoe+yoe/4-yoe/100),mp=(5*doy+2)/153;*d=doy-(153*mp+2)/5+1;*mo=mp<10?mp+3:mp-9;*y=yoe+e*400+(*mo<=2);}

#if B32
void*map_mmio(int slot,u64 phys){u32 v=slot?0x7C000000:0x70000000,n=slot?1:4;for(u32 i=0;i<n;i++){u32 e=((u32)(phys&~0x3FFFFFull)+(i<<22))|0x83|(slot?0x10:8);KPD[(v>>22)+i]=e;}for(int i=0;i<32;i++)if(tasks[i].cr3)memcpy((u32*)P2V(tasks[i].cr3)+256,KPD+256,1024);wrcr3(cur&&cur->cr3?cur->cr3:0x70000);return (void*)(v+(u32)(phys&0x3FFFFF));}
#else
void*map_mmio(int slot,u64 phys){if(!slot)for(u64*pd=(u64*)0x72000,a=phys&~0x1FFFFFull;a<phys+0xA00000;a+=0x200000)pd[a>>21]|=8;return (void*)phys;}
#endif
void cpu_init(u64 ramtop,u64 pgstart){
    pbump=(pgstart+4095)&~4095ull;pend=ramtop&~4095ull;
#if B32
    gdt[1]=0x00CF9A000000FFFF;gdt[2]=0x00CF92000000FFFF;gdt[3]=0x00CFFA000000FFFF;gdt[4]=gdt[5]=0x00CFF2000000FFFF;
    u32 t=(u32)&tss;gdt[6]=0x0000890000000000ull|(sizeof tss-1)|(u64)(t&0xFFFFFF)<<16|(u64)(t>>24)<<56;tss.ss0=0x10;tss.iomap=sizeof tss;
    struct{u16 l;u32 b;}PACKED gr={sizeof gdt-1,(u32)gdt},ir={256*8-1,(u32)idt};gdt_load(&gr);
    for(int i=0;i<49;i++){u32 a=i<48?isr_table[i]:(u32)syscall_entry;int v=i<48?i:0x80;struct{u16 lo,sel;u8 z,type;u16 hi;}PACKED*g=(void*)((u8*)idt+v*8);g->lo=a;g->sel=8;g->type=i==3||i==48?0xEE:0x8E;g->hi=a>>16;}
    asm volatile("lidt %0"::"m"(ir));u32 a,b,c4=0,d;asm volatile("cpuid":"=a"(a),"=b"(b),"+c"(c4),"=d"(d):"0"(1));if(d>>16&1)wrmsr(0x277,0x0007040600070106ull);
    KPD[0]=0;wrcr3(0x70000); // NULL and everything else below the kernel now faults
#else
    gdt[1]=0x00AF9A000000FFFF;gdt[2]=0x00CF92000000FFFF;gdt[3]=0x00CFFA000000FFFF;gdt[4]=0x00CFF2000000FFFF;gdt[5]=0x00AFFA000000FFFF;
    u64 t=(u64)&tss;gdt[6]=0x0000890000000000ull|(sizeof tss-1)|(t&0xFFFFFF)<<16|(t>>24&0xFF)<<56;gdt[7]=t>>32;tss.iomap=sizeof tss;tss.ist[0]=(u64)dfstack+sizeof dfstack;
    struct{u16 l;u64 b;}PACKED gr={sizeof gdt-1,(u64)gdt},ir={sizeof idt-1,(u64)idt};gdt_load(&gr);
    for(int i=0;i<48;i++){u64 a=isr_table[i];idt[i].lo=a;idt[i].sel=8;idt[i].ist=i==8;idt[i].type=i==3?0xEE:0x8E;idt[i].mid=a>>16;idt[i].hi=a>>32;}
    asm volatile("lidt %0"::"m"(ir));
    wrmsr(0xC0000080,rdmsr(0xC0000080)|1);wrmsr(0xC0000081,(u64)0x1B<<48|(u64)8<<32);wrmsr(0xC0000082,(u64)syscall_entry);wrmsr(0xC0000084,0x47700);
    wrmsr(0x277,0x0007040600070106ull); // PAT entry 1 = write-combining, for the framebuffer
    // unmap page 0 so NULL dereferences fault
    static u64 low[512] __attribute__((aligned(4096)));for(int i=1;i<512;i++)low[i]=(u64)i<<12|3;((u64*)0x72000)[0]=(u64)low|3;wrcr3((u64)KPML4);
#endif
    cur=&tasks[0];cur->state=T_READY;cur->kstack=bootstack;
    outb(0x20,0x11);outb(0xA0,0x11);outb(0x21,32);outb(0xA1,40);outb(0x21,4);outb(0xA1,2);outb(0x21,1);outb(0xA1,1);outb(0x21,0xF8);outb(0xA1,0xEF);
    outb(0x43,0x36);outb(0x40,1193&255);outb(0x40,1193>>8);
    for(int i=0;i<64&&(inb(0x64)&1);i++)inb(0x60);
    w1();outb(0x64,0xA8);w1();outb(0x64,0x20);int c=rd();c=(c|0x43)&~0x30;w1();outb(0x64,0x60);w1();outb(0x60,c);mcmd(0xF6);mcmd(0xF3);mcmd(200);mcmd(0xF3);mcmd(100);mcmd(0xF3);mcmd(80);mcmd(0xF2);wheel=rd()==3;mcmd(0xF4);
    for(int i=0;i<64&&(inb(0x64)&1);i++)inb(0x60);
}
