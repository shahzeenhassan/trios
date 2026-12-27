// Dalvik virtual machine: shared types.
#pragma once
#include "kernel.h"
typedef struct Obj{struct Obj*next;struct Cls*cls;u32 n;u8 mark,kind,esz,pad;u64 f[];}Obj; // kind: 0 instance, 1 array, 2 native data (scanned), 3 native data (not scanned), 4 string
typedef struct Meth{struct Cls*cls;const char*name,*sig;const char*shorty;u32 acc;const u8*code;struct Dex*dex;u64(*fn)(u64*,struct Meth*);int nargs;struct Meth*next;}Meth;
typedef struct Fld{const char*name,*type;struct Cls*cls;int slot,stat;}Fld;
typedef struct Cls{const char*desc;struct Cls*super,*next,*elem;struct Dex*dex;const u8*def;struct Cls**ifc;int nifc;Fld*fl;int nf;Meth*me;int nm;int nslots,state,builtin;u64*st;int nst;Obj*mirror;Meth*nat;}Cls;
typedef struct{Meth*m;Cls*vc;Meth*vm;const char*sig,*sh;}MRef;
typedef struct Dex{const u8*d;u64 n;u32 ns,nt,np,nfl,nm,nc;const u32*sid,*tid,*pid;const u8*fid,*mid,*cid;Obj**strs;Cls**types;Fld**flds;MRef*mrefs;struct Dex*next;}Dex;
typedef struct{Obj*run;u64 due;u64 what;Obj*obj;}Post;
typedef struct{Obj*objs;u64 bytes,limit,nobj;Cls*hash[1024];Dex*dexes;u64*vs;u64 sp;int depth,budget;Obj*exc;Obj*small[256];Obj*cstrs[4];Post posts[128];int np;
    const u8*zip;u64 zn;u8*arsc;u64 arscn;Win*win;Obj*acts[16];int na;Obj*press,*focus;int dirty,finish;Obj*toast;u64 toast_end;Obj*sysout;Obj*prefs;Obj*thread;const char*pkg;}Vm;
#define VM ((Vm*)cur->os)
#define NATIVES extern const Nat natives[]
typedef struct{const char*cls,*name,*sig;u64(*fn)(u64*,Meth*);}Nat;
extern const Nat natives[]; extern const char*const bhier[][3];
Obj*gc_new(u64 bytes,int kind,Cls*c); void*raw_new(u64 bytes,int scan); Cls*cls_get(const char*desc); int subclass(Cls*c,Cls*p); void cls_init(Cls*);
Obj*str_new(const char*utf8); Obj*str_u16(const u16*,int); char*cstr(Obj*); Obj*arr_new(Cls*,u32 n); Obj*obj_new(Cls*);
void jthrow(const char*cls,const char*fmt,...); u64 run_meth(Meth*,u64*args,int n); Meth*find_virt(Cls*,const char*name,const char*sig); Meth*user_virt(Obj*,const char*name,const char*sig);
u64 call_virt(Obj*,const char*name,const char*sig,int n,u64 a,u64 b); void check_exc(void);
Obj*box_int(i32); char*jstr(Obj*);
u8*zip_get(const char*name,u64*n); int dex_load(const u8*,u64);
// resources
typedef struct{u16 type;u32 data;}Res; int res_get(u32 id,Res*); const char*res_str(u32 idx); const char*res_string(u32 id);
typedef struct{const char*name;const char*str;u8 type;u32 data;}Attr;
typedef struct{u8*d;u64 n,p;char**sp;u32 ns;const char*name;Attr at[64];int na;}Xml; int xml_open(Xml*,u8*,u64); int xml_next(Xml*); // 1 start, 2 end, 0 eof
#define UTF(o) ((u16*)(o)->f)
void ui_main(Obj*act); Cls*launcher(void);
