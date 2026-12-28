// TriOS's own emulator for 64-bit ARM (AArch64) code, as found in Android apps' lib/arm64-v8a/*.so files.
// Guest addresses are host addresses: emulated code reads and writes TriOS memory directly.
#pragma once
#ifdef ARM_HOST_TEST
#include "arm_shim.h"
#else
#include "kernel.h"
#endif
typedef union{u8 b[16];u16 h[8];u32 s[4];u64 d[2];i8 sb[16];i16 sh[8];i32 ss[4];i64 sd[2];float f[4];double g[2];}Vr;
typedef struct Cpu Cpu;
typedef void(*Host)(Cpu*);
struct Cpu{u64 x[32];u64 pc;int fn,fz,fc,fv;Vr v[32];u32 fpcr,fpsr;u64 tpidr;u64 exaddr,exval;int exsize;u64 steps;int depth;void*user;};
// x[31] is the stack pointer; register 31 reads as zero where the instruction means XZR.
#define ARM_RET_MAGIC 0xFFFF
extern Host arm_hosts[];          // functions of TriOS that emulated code calls, by number
extern u32*arm_thunks;            // arm_thunks[2*i]: code that calls arm_hosts[i] and returns
int arm_host_add(Host h);         // registers a host function; returns its number
u64 arm_thunk(int i);             // the address emulated code calls to reach host function i
void arm_init(void);
// runs the emulated function at addr with up to 8 integer arguments; returns x0 (v0 is left in c->v[0])
u64 arm_call(Cpu*c,u64 addr,int n,const u64*args);
// called for an instruction the emulator does not know
extern void(*arm_unknown)(Cpu*c,u32 ins);
extern Cpu*arm_cur;  // the emulated processor that is running, if any
