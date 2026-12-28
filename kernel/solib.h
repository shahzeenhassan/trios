// Android shared libraries for the AArch64 emulator (solib.c) and TriOS's versions of Android's system libraries (bionic.c).
#pragma once
#include "arm64.h"
typedef struct So{char name[64];u8*base,*raw;u64 size,dyn,phdr,phnum;char*strtab;u8*symtab;u64 nsyms,init,init_array,init_arraysz;u64 tls_size,tls_init,tls_filesz,tls_align,tls_off,tls_mod;int inited;struct So*next;}So;
typedef struct{const char*name;u64 addr;}HostSym;
extern So*so_list;extern const HostSym*so_hostsyms;extern int so_nhost;extern char so_err[256];
So*so_load(const char*name,const u8*d,u64 n,So*(*need)(const char*));
void so_init(So*s);
u64 so_sym(So*s,const char*n);u64 so_find(const char*n,So*skip);
void so_on_missing(void(*f)(const char*));int so_missing_list(const char**out,int cap);
Cpu*so_cpu(void);u64 so_tlsdesc_resolver(void);
void bionic_init(void);void bionic_add(const char*name,Host f);extern int(*bionic_fread_)(const char*path,u8**d,u64*n);extern int(*bionic_fwrite_)(const char*path,const u8*d,u64 n);extern int(*bionic_fdel_)(const char*path);
