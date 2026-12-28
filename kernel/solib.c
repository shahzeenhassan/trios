// Loads Android shared libraries (lib/arm64-v8a/*.so): ELF64 for AArch64, linked against each other and against TriOS's own
// versions of Android's system libraries (libc, libm, libdl, liblog, ...), found by name in a table of host symbols.
#include "solib.h"
typedef struct{u8 id[16];u16 type,mach;u32 ver;u64 entry,phoff,shoff;u32 flags;u16 ehsize,phentsize,phnum,shentsize,shnum,shstrndx;}Ehdr;
typedef struct{u32 type,flags;u64 off,vaddr,paddr,filesz,memsz,align;}Phdr;
typedef struct{i64 tag;u64 val;}Dyn;
typedef struct{u32 name;u8 info,other;u16 shndx;u64 value,size;}Sym;
typedef struct{u64 off,info;i64 add;}Rela;
So*so_list;const HostSym*so_hostsyms;int so_nhost;char so_err[256];
static void(*missing_cb)(const char*);
// calls to a function nobody provides end up here: the name is reported when the code runs it
typedef struct{char name[80];}Miss;static Miss misses[512];static int nmiss;static int miss_host[512];
static void miss_call(Cpu*c){u64 pc=c->pc-4;for(int i=0;i<nmiss;i++)if(arm_thunk(miss_host[i])==pc){if(missing_cb)missing_cb(misses[i].name);c->x[0]=0;return;}}
void so_on_missing(void(*f)(const char*)){missing_cb=f;}
int so_missing_list(const char**out,int cap){int n=0;for(int i=0;i<nmiss&&n<cap;i++)out[n++]=misses[i].name;return n;}
static u64 missing(const char*n){for(int i=0;i<nmiss;i++)if(!strcmp(misses[i].name,n))return arm_thunk(miss_host[i]);if(nmiss>=512)return 0;int id=arm_host_add(miss_call);if(!id)return 0;strlcpy(misses[nmiss].name,n,80);miss_host[nmiss]=id;nmiss++;return arm_thunk(id);}
static u64 hostsym(const char*n){for(int i=0;i<so_nhost;i++)if(!strcmp(so_hostsyms[i].name,n))return so_hostsyms[i].addr;return 0;}
static u32 elfhash(const char*s){u32 h=0,g;while(*s){h=(h<<4)+(u8)*s++;g=h&0xF0000000;if(g)h^=g>>24;h&=~g;}return h;}
// the address of an exported (defined, global or weak) symbol of one library
u64 so_sym(So*s,const char*n){Sym*sy=(Sym*)s->symtab;for(u64 i=1;i<s->nsyms;i++){Sym*e=&sy[i];if(!e->shndx||(e->info>>4)==0)continue;if(!strcmp(s->strtab+e->name,n))return (u64)(uintptr_t)s->base+e->value;}return 0;}
// a symbol from anywhere: the libraries in load order, then TriOS's system libraries
u64 so_find(const char*n,So*skip){for(So*s=so_list;s;s=s->next){if(s==skip)continue;u64 a=so_sym(s,n);if(a)return a;}return hostsym(n);}
static i64 sleb(const u8**p){i64 r=0;int s=0;u8 b;do{b=*(*p)++;r|=(i64)(b&127)<<s;s+=7;}while(b&128);if(s<64&&(b&64))r|=-(1ll<<s);return r;}
static int reloc(So*s,u64 off,u64 info,i64 add){u8*B=s->base;u32 type=info&0xFFFFFFFF,si=info>>32;u64*w=(u64*)(B+off);Sym*sy=(Sym*)s->symtab;u64 S=0;const char*nm=si?s->strtab+sy[si].name:"";
    if(si&&type!=1027){Sym*e=&sy[si];if(e->shndx&&(e->info>>4)!=0&&(e->info>>4)!=10)S=(u64)(uintptr_t)B+e->value;else{S=so_find(nm,0);if(!S&&e->shndx)S=(u64)(uintptr_t)B+e->value;if(!S&&(e->info>>4)!=2)S=missing(nm);}}
    switch(type){case 0:break;case 257:case 1025:case 1026:*w=S+add;break;case 1027:*w=(u64)(uintptr_t)B+add;break;
    case 1032:{u64 f=(u64)(uintptr_t)B+add;*w=arm_call(so_cpu(),f,0,0);break;}
    case 1030:*w=s->tls_off+(si?sy[si].value:0)+add;break;case 1028:*w=s->tls_mod;break;case 1029:*w=(si?sy[si].value:0)+add;break;
    case 1031:w[0]=so_tlsdesc_resolver();w[1]=s->tls_off+(si?sy[si].value:0)+add;break;
    default:ksnprintf(so_err,256,"%s: unsupported relocation type %u",s->name,type);return 0;}return 1;}
static int rela(So*s,u64 a,u64 sz){Rela*r=(Rela*)(s->base+a);for(u64 i=0;i<sz/sizeof(Rela);i++)if(!reloc(s,r[i].off,r[i].info,r[i].add))return 0;return 1;}
static void relr(So*s,u64 a,u64 sz){u64*e=(u64*)(s->base+a),*end=e+sz/8;u64*where=0;for(;e<end;e++){u64 v=*e;if(!(v&1)){where=(u64*)(s->base+v);*where+++=(u64)(uintptr_t)s->base;}else{u64*w=where;for(v>>=1;v;v>>=1,w++)if(v&1)*w+=(u64)(uintptr_t)s->base;where+=63;}}}
// Android's packed relocations ("APS2")
static int aps2(So*s,u64 a,u64 sz){const u8*p=s->base+a,*end=p+sz;if(sz<4||memcmp(p,"APS2",4))return 0;p+=4;i64 n=sleb(&p);u64 off=sleb(&p);i64 info=0,ad=0;while(n>0&&p<end){i64 gs=sleb(&p),fl=sleb(&p);i64 od=0;if(fl&2)od=sleb(&p);if(fl&1)info=sleb(&p);int ha=(fl&8)!=0,ga=(fl&4)!=0;if(ha&&ga)ad+=sleb(&p);if(!ha)ad=0;
        for(i64 k=0;k<gs;k++){off+=(fl&2)?od:sleb(&p);if(!(fl&1))info=sleb(&p);if(ha&&!ga)ad+=sleb(&p);if(!reloc(s,off,info,ha?ad:0))return -1;}n-=gs;}return 1;}
static u64 tls_next=64;
So*so_load(const char*name,const u8*d,u64 n,So*(*need)(const char*)){Ehdr*h=(Ehdr*)d;if(n<sizeof(Ehdr)||memcmp(h->id,"\x7f" "ELF",4)||h->id[4]!=2){ksnprintf(so_err,256,"%s is not a 64-bit ELF library",name);return 0;}
    if(h->mach!=183){ksnprintf(so_err,256,"%s is for another processor (machine %u)",name,h->mach);return 0;}Phdr*ph=(Phdr*)(d+h->phoff);u64 lo=~0ull,hi=0;for(int i=0;i<h->phnum;i++)if(ph[i].type==1){if(ph[i].vaddr<lo)lo=ph[i].vaddr;if(ph[i].vaddr+ph[i].memsz>hi)hi=ph[i].vaddr+ph[i].memsz;}
    if(hi<=lo){ksnprintf(so_err,256,"%s has nothing to load",name);return 0;}lo&=~0xFFFull;u64 size=(hi-lo+0xFFF)&~0xFFFull;u8*raw=kmalloc(size+0x10000);if(!raw){ksnprintf(so_err,256,"not enough memory for %s",name);return 0;}u8*base=(u8*)(((uintptr_t)raw+0xFFFF)&~(uintptr_t)0xFFFF)-lo;memset(base+lo,0,size);
    So*s=kzalloc(sizeof(So));strlcpy(s->name,name,64);s->base=base;s->size=size;s->raw=raw;s->phdr=(u64)(uintptr_t)(base+lo)+h->phoff;s->phnum=h->phnum;
    for(int i=0;i<h->phnum;i++){if(ph[i].type==1){if(ph[i].off+ph[i].filesz>n){kfree(raw);kfree(s);ksnprintf(so_err,256,"%s is cut short",name);return 0;}memcpy(base+ph[i].vaddr,d+ph[i].off,ph[i].filesz);}if(ph[i].type==2)s->dyn=(u64)ph[i].vaddr;if(ph[i].type==7){s->tls_size=ph[i].memsz;s->tls_init=ph[i].vaddr;s->tls_filesz=ph[i].filesz;s->tls_align=ph[i].align?ph[i].align:1;}}
    s->phdr=0;for(int i=0;i<h->phnum;i++)if(ph[i].type==6)s->phdr=(u64)(uintptr_t)base+ph[i].vaddr;if(!s->phdr){for(int i=0;i<h->phnum;i++)if(ph[i].type==1&&ph[i].off==0)s->phdr=(u64)(uintptr_t)base+ph[i].vaddr+h->phoff;}
    if(s->tls_size){u64 al=s->tls_align;tls_next=(tls_next+al-1)&~(al-1);s->tls_off=tls_next;tls_next+=s->tls_size;s->tls_mod=(u64)(uintptr_t)s;}
    if(!s->dyn){ksnprintf(so_err,256,"%s has no dynamic section",name);kfree(raw);kfree(s);return 0;}
    Dyn*dy=(Dyn*)(base+s->dyn);u64 rel=0,relsz=0,jmp=0,jmpsz=0,rr=0,rrsz=0,ar=0,arsz=0,gnuh=0,sysh=0;
    for(Dyn*e=dy;e->tag;e++)switch(e->tag){case 5:s->strtab=(char*)base+e->val;break;case 6:s->symtab=base+e->val;break;case 7:rel=e->val;break;case 8:relsz=e->val;break;case 23:jmp=e->val;break;case 2:jmpsz=e->val;break;case 36:rr=e->val;break;case 35:rrsz=e->val;break;case 0x60000011:ar=e->val;break;case 0x60000012:arsz=e->val;break;case 0x6FFFFEF5:gnuh=e->val;break;case 4:sysh=e->val;break;case 12:s->init=e->val;break;case 25:s->init_array=e->val;break;case 27:s->init_arraysz=e->val;break;case 14:break;}
    if(sysh)s->nsyms=((u32*)(base+sysh))[1];else if(gnuh){u32*g=(u32*)(base+gnuh);u32 nb=g[0],so=g[1],bw=g[2];u64*bloom=(u64*)(g+4);u32*bk=(u32*)(bloom+bw),*ch=bk+nb;u32 mx=0;for(u32 i=0;i<nb;i++)if(bk[i]>mx)mx=bk[i];if(mx){while(!(ch[mx-so]&1))mx++;mx++;}else mx=so;s->nsyms=mx;}
    (void)elfhash;
    // libraries it needs come first
    for(Dyn*e=dy;e->tag;e++)if(e->tag==1){const char*nn=s->strtab+e->val;int have=0;for(So*x=so_list;x;x=x->next)if(!strcmp(x->name,nn))have=1;if(!have&&need){So*dep=need(nn);(void)dep;}}
    // this library joins the end of the list, so earlier ones win when two define the same name
    So**pp=&so_list;while(*pp)pp=&(*pp)->next;*pp=s;
    if(rr&&rrsz)relr(s,rr,rrsz);if(ar&&aps2(s,ar,arsz)<0)return 0;if(rel&&!rela(s,rel,relsz))return 0;if(jmp&&!rela(s,jmp,jmpsz))return 0;
    return s;}
// runs DT_INIT and DT_INIT_ARRAY (C++ constructors and the like)
void so_init(So*s){if(s->inited)return;s->inited=1;Cpu*c=so_cpu();if(s->init)arm_call(c,(u64)(uintptr_t)s->base+s->init,0,0);if(s->init_array){u64*f=(u64*)(s->base+s->init_array);for(u64 i=0;i<s->init_arraysz/8;i++)if(f[i]&&f[i]!=~0ull)arm_call(c,f[i],0,0);}}
