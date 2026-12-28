// TriOS's own GLSL ES 1.00 compiler (glsl.c) and software OpenGL ES 2.0 (gl.c).
#pragma once
#ifdef ARM_HOST_TEST
#include "arm_shim.h"
#else
#include "kernel.h"
#endif
// compiled shader code: every value lives in a 4-float register; instructions read three registers through swizzles
typedef struct{u8 op,mask,n,neg;u16 d,a,b,c;u8 sa,sb,sc,pad;}Ins;
enum{T_VOID,T_FLOAT,T_INT,T_BOOL,T_S2D,T_SCUBE};
typedef struct{u8 t,n,cols;u16 arr;}Ty;          // base type, vector size, matrix columns (1 for vectors), array length (0: not an array)
typedef struct{char name[64];Ty ty;int reg;int loc;}Var; // a uniform, attribute or varying of one shader stage
typedef struct{int stage,ok;Ins*code;int ncode,nregs;Var uni[64],in[32],out[32];int nuni,nin,nout;float(*consts)[4];int nconst,constbase;int pos_reg,psize_reg,fragcolor_reg,fragcoord_reg,frontfacing_reg,pointcoord_reg,fragdata;char log[512];int discards;}Shader;
int glsl_compile(int stage,const char*src,Shader*out); // stage 0 vertex, 1 fragment; returns ok
typedef struct{float(*r)[4];void*tex_ctx;int(*tex)(void*ctx,int unit,int cube,const float*coord,float bias,float*out);}Run;
int glsl_run(const Shader*s,Run*r);   // runs the code once; returns 0 if the fragment was discarded
