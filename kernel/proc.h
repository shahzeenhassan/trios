// Per-process state shared by the Windows and macOS runtimes.
#pragma once
#include "kernel.h"
#define THUNKS W(0x3FE00000ull,0x7FFE00000000ull)
#define NSLOT 4096
typedef struct { int used,kind,wr,eof,unget; File*f; u64 pos,ua; } Stream;   // kind 0 in, 1 out, 2 err, 3 file
typedef struct { const Api*slot[NSLOT]; char*miss[NSLOT]; int nslot;
    Stream st[64]; char line[512]; int lp,ln; u64 iob,errnop,atexit[64]; int natexit; int exiting; u64 seed,tokp;
    u64 argv,argc,env,cmdline,cmdlinew,teb,base,entry; void*gui; u64 mem[256][2]; } Proc;
#define PR ((Proc*)cur->os)
#define F(n) static u64 n(Ctx*c)
#define RET_ADDR(c) GP((up)(c)->r->rsp)
static inline u64 tailcall(Ctx*c,u64 fn){uchk(fn);c->r->rip=fn;W(,c->r->rcx=c->r->r10;)return c->r->rax;}
Stream*stream_of(u64 ua); int stream_getc(Stream*); void stream_put(Stream*,const char*,u64);
int uprintf_to(Stream*,const char*fmt,VA*);
