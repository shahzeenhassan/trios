// TriOS kernel: shared declarations.
#pragma once
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64;
typedef int8_t i8; typedef int16_t i16; typedef int32_t i32; typedef int64_t i64;
#define MIN(a,b) ((a)<(b)?(a):(b))
#define MAX(a,b) ((a)>(b)?(a):(b))
#define LEN(a) (int)(sizeof(a)/sizeof((a)[0]))
#define PACKED __attribute__((packed))
#ifdef __i386__
#define B32 1
#else
#define B32 0
#endif

// ---- lib.c
void *memcpy(void*,const void*,size_t); void *memmove(void*,const void*,size_t);
void *memset(void*,int,size_t); int memcmp(const void*,const void*,size_t);
size_t strlen(const char*); int strcmp(const char*,const char*); int strncmp(const char*,const char*,size_t);
int stricmp(const char*,const char*); int strnicmp(const char*,const char*,size_t);
char *strchr(const char*,int); char *strrchr(const char*,int); char *strstr(const char*,const char*);
char *kstrdup(const char*); void strlcpy(char*,const char*,size_t);
extern void(*fault_hook)(void); void heap_init(u64 start,u64 end); void *kmalloc(size_t); void *kzalloc(size_t); void *krealloc(void*,size_t);
void kfree(void*); void heap_free_owner(int id); u64 heap_used(void); u64 heap_size(void); void heap_disown(void*);
typedef struct { int win, user; u8 *p; struct { u32 gp, fp; u8 *ov, *save; } *sv; } VA;
#if B32
#define KVA(ap) {0,0,(u8*)(ap),0}
#else
#define KVA(ap) {0,0,0,(void*)(ap)}
#endif
u64 va_int(VA*); double va_dbl(VA*);
int vfmt(char *out, size_t cap, const char *f, VA *va);   // always returns the full length
int ksnprintf(char*,size_t,const char*,...) __attribute__((format(printf,3,4)));
void klog(const char*,...) __attribute__((format(printf,1,2)));
double kstrtod(const char*,char**); i64 kstrtol(const char*,char**,int base);
void dtoa_short(double,char*,int isfloat);
int utf8_dec(const char **s); int utf8_enc(u32 c,char *o);
char *w2u(const u16*); int u2w(const char*,u16*,int cap);
double ksqrt(double),ksin(double),kcos(double),ktan(double),katan2(double,double),kpow(double,double),
       kexp(double),klogn(double),kfloor(double),kceil(double),kfmod(double,double);
int inflate_raw(const u8 *in,size_t n,u8 *out,size_t cap,size_t *outn); int inflate_raw2(const u8*in,size_t n,u8*out,size_t cap,size_t*outn,size_t*used);
int inflate_zlib(const u8 *in,size_t n,u8 *out,size_t cap,size_t *outn);

// ---- cpu.c
#ifdef __i386__   // 32-bit build: physical memory is visible at KOFF, programs own the first gigabyte
#define W(a,b) a
typedef u32 up;
#define KOFF 0x40000000u
typedef struct { u32 gs,fs,es,ds,rdi,rsi,rbp,sp0,rbx,rdx,rcx,rax,vec,err,rip,cs,rflags,rsp,ss; } Regs;
#else
#define W(a,b) b
typedef u64 up;
#define KOFF 0ull
typedef struct { u64 r15,r14,r13,r12,r11,r10,r9,r8,rbp,rdi,rsi,rdx,rcx,rbx,rax,vec,err,rip,cs,rflags,rsp,ss; } Regs;
#endif
#define GP(a) (*(up*)(a))          // a pointer-sized value in program memory
#define P2V(p) ((void*)(up)((p)+KOFF))
#define V2P(v) ((u64)(up)(v)-KOFF)
typedef struct { u8 hdr[32], st[128]; union { double d[2]; float f[4]; u64 q[2]; } xmm[16]; u8 rest[96]; } __attribute__((aligned(16))) Fx;
typedef struct Vma { u64 s,e; int prot; struct Vma *next; } Vma;
enum { P_W=1, P_X=2 };
enum { T_FREE, T_READY, T_WAIT };
typedef struct Win Win;
typedef struct Task {
    int id, state, app; char name[48];
    u64 rsp, cr3, gsbase, wake, top_ksp; u8 *kstack;
    void (*fn)(void*); void *arg;
    Vma *vmas; u64 cb_sp; Regs *ur; Fx *ufx;
    u64 uheap, uheap_end, ufreelist[40], vnext; void *os; int os_kind;   // 1 = win, 2 = mac
    Win *con; u64 cputicks; int grp; void *thr;
} Task;
extern Task tasks[32], *cur; extern volatile u64 ticks;   // 1000 Hz
#define UMIN W(0x10000ull,0x100000000ull)
#define UMAX W(0x40000000ull,0x800000000000ull)
#define USTACK_TOP W(0x3F000000ull,0x7F0000000000ull)
#define UHEAP W(0x20000000ull,0x10000000000ull)
#define UHEAP_LEN W(0x10000000ull,(1ull<<36))
#define UVALLOC W(0x30000000ull,0x20000000000ull)
#define UVALLOC_END W(0x3E000000ull,0x30000000000ull)
void *map_mmio(int slot,u64 phys);      // device memory: slot 0 framebuffer, 1 network card
void cpu_init(u64 ramtop,u64 pgstart); u64 pages_free(void);
Task *task_new(const char *name,void (*fn)(void*),void *arg,int app);
void task_exit(void) __attribute__((noreturn)); void task_kill(Task*);
void schedule(void); void yield(void); void sleep_ms(u64); void wait_until(u64 deadline); void wake(Task*);
void app_die(const char *fmt,...) __attribute__((noreturn,format(printf,1,2)));
int  map_range(u64 va,u64 len,int prot); void vma_add(u64 s,u64 e,int prot); void protect(u64 va,u64 len,int prot);
void user_space_init(void); void *uchk(u64 p); u64 umalloc(u64 n); void ufree(u64 p); u64 usize(u64 p);
u64 call_user(u64 fn,int n,const u64 *args); void set_gs(u64);
u64 rdrand64(void);
static inline void outb(u16 p,u8 v){asm volatile("outb %0,%1"::"a"(v),"Nd"(p));}
static inline u8 inb(u16 p){u8 v;asm volatile("inb %1,%0":"=a"(v):"Nd"(p));return v;}
static inline void outw(u16 p,u16 v){asm volatile("outw %0,%1"::"a"(v),"Nd"(p));}
void rtc_now(int *y,int *mo,int *d,int *h,int *mi,int *s); i64 unix_time(void);
void civil(i64 t,int *y,int *mo,int *d,int *wd);

// ---- fs.c
typedef struct { char name[64]; u8 *data; u64 size, cap; int used; } File;
extern File files[256]; File *fs_find(const char*); File *fs_create(const char*); int fs_write(File*,u64 pos,const void*,u64 n);
void fs_init(u8 *arc,u64 n);

// ---- gfx.c
typedef struct { u32 *px; int w,h; int ox,oy; int cx0,cy0,cx1,cy1; } Surf;
enum { F_UI, F_MONO, F_MED, F_BIG, F_HUGE, F_BOLD, F_WEB, F_WEBB, F_MEDB, F_BIGB, F_HUGEB, F_TINY };
void g_init(Surf*,u32*,int w,int h); Surf g_sub(Surf*,int x,int y,int w,int h);
void g_fill(Surf*,int x,int y,int w,int h,u32 c); void g_px(Surf*,int x,int y,u32 c,int a);
void g_round(Surf*,int x,int y,int w,int h,int r,u32 c); void g_frame(Surf*,int x,int y,int w,int h,u32 c);
void g_line(Surf*,int x0,int y0,int x1,int y1,int th,u32 c); void g_ellipse(Surf*,double cx,double cy,double rx,double ry,u32 c);
void g_ring(Surf*,double cx,double cy,double rx,double ry,double th,u32 c);
void g_blit(Surf*,int x,int y,const u32*,int w,int h,int stride);
int g_text(Surf*,int x,int y,const char*,u32 c,int font); int g_textw(const char*,int font,int n); int g_fonth(int font);
int g_char(Surf*,int x,int y,int ch,u32 c,int font);
int g_wrap(Surf*,int x,int y,int w,const char*,u32 c,int font,int align);  // returns height; Surf may be NULL
int font_for(int px);

// ---- wm.c
enum { EV_NONE, EV_KEY, EV_KEYUP, EV_DOWN, EV_UP, EV_MOVE, EV_CLOSE, EV_WHEEL };
typedef struct { int type,x,y,ch,vk; } Event;
typedef struct Con Con;
struct Win { int used, x,y,w,h, closing, hidden; char title[80]; u32 *buf; Surf s; Task *task; Event q[64]; int qh,qt; Con *con; u32 accent; Win *next; };
extern int sw,sh; extern int mouse_x,mouse_y,mouse_b;
void wm_init(u32 *fb,int pitch,int w,int h,int bpp); void wm_task(void*);
Win *win_create(const char *title,int w,int h,u32 accent); void win_close(Win*); void win_dirty(Win*); void win_resize(Win*,int w,int h);
int win_poll(Win*,Event*); int win_wait(Win*,Event*,u64 deadline);   // 0 on timeout
void wm_drop_task(Task*); void wm_input_key(int sc,int down,int ext); void wm_input_mouse(int dx,int dy,int b,int wheel);
int msgbox(const char *title,const char *text,int buttons);         // 0 = OK, 1 = OK/Cancel, 4 = Yes/No; returns 1 first button, 0 other
Win *con_get(void); void con_write(const char*,int n); int con_readline(char *buf,int cap); int con_getch(int block);
void con_clear(void); void con_goto(int x,int y); void con_color(int attr); void con_size(int*w,int*h);
void con_finish(int code);
void launch(File*); void button_draw(Surf*,int x,int y,int w,int h,const char*,int style);

// ---- loaders
typedef struct { Regs *r; Fx *fx; int win; } Ctx;
typedef struct { const char *name; u64 (*fn)(Ctx*); } Api;
u64 A(Ctx*,int i); double D(Ctx*,int i); void *P(Ctx*,int i); u64 RD(Ctx*,double);
void va_from_call(Ctx*,VA*,int nfixed,u64 *store); void va_from_list(Ctx*,VA*,int i);
extern const Api api_libc[], api_win[], api_mac[];
u64 api_thunk(const char *name,const char *lib,int os);            // address of a user thunk; unknown names die when called
u64 api_dispatch(Ctx*,u32 n);
u64 stdio_base(void); void proc_exit(int code) __attribute__((noreturn)); void thunks_init(void);
u64 ustr(const char*);
void run_exe(void*); void run_apk(void*); void run_macho(const u8*,u64,const char *name,const char *title); void open_dmg(void*);
void run_browser(void*); u32 *img_decode(const u8*,u32,int*w,int*h); void net_drop(Task*);
