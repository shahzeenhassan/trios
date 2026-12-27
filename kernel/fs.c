// RAM file system. Files come from the archive packed into the boot image; changes last until power-off.
#include "kernel.h"
File files[256];
static const char *base(const char*n){for(const char*p=n;*p;p++)if(*p=='/'||*p=='\\')n=p+1;return n;}
File *fs_find(const char*n){n=base(n);for(int i=0;i<256;i++)if(files[i].used&&!stricmp(files[i].name,n))return &files[i];return 0;}
File *fs_create(const char*n){File*f=fs_find(n);if(f){f->size=0;return f;}for(int i=0;i<256;i++)if(!files[i].used){f=&files[i];memset(f,0,sizeof*f);strlcpy(f->name,base(n),64);f->used=1;return f;}return 0;}
int fs_write(File*f,u64 pos,const void*d,u64 n){if(pos+n>f->cap){u64 c=MAX(pos+n,f->cap*2);Task*t=cur;cur=&tasks[0];u8*q=kzalloc(c);cur=t;memcpy(q,f->data,f->size);if(f->cap)kfree(f->data);f->data=q;f->cap=c;}
    if(pos>f->size)memset(f->data+f->size,0,pos-f->size);memcpy(f->data+pos,d,n);f->size=MAX(f->size,pos+n);return n;}
void fs_init(u8*a,u64 n){if(n<16||memcmp(a,"TRIOARC1",8))return;u32 c=*(u32*)(a+8);struct{char name[64];u64 off,size;}*e=(void*)(a+16);
    for(u32 i=0;i<c&&i<200;i++){files[i].used=1;strlcpy(files[i].name,e[i].name,64);files[i].data=a+e[i].off;files[i].size=e[i].size;files[i].cap=0;}fs_create("Browser.web");}
