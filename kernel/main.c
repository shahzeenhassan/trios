#include "kernel.h"
typedef struct { u32 fb,pitch,w,h,bpp,arc,arcn,ne; u32 pad[8]; struct { u64 base,len; u32 type,ext; } PACKED e[60]; } PACKED Boot;
extern u8 __bss_end[];
void kmain(Boot *b){
    outb(0x3F9,0);outb(0x3FB,0x80);outb(0x3F8,1);outb(0x3F9,0);outb(0x3FB,3);outb(0x3FA,0xC7);
    u64 top=0;for(u32 i=0;i<b->ne;i++)if(b->e[i].type==1&&b->e[i].base<=0x2000000&&b->e[i].base+b->e[i].len>top)top=b->e[i].base+b->e[i].len;
    top=MIN(top,W(0x30000000ull,0xC0000000ull));b=(Boot*)b;u64 s=((u64)b->arc+b->arcn+0x1FFFFF)&~0x1FFFFFull,mid=s+(top-s)/2;
    klog("TriOS: ram top %llx, kernel end %p, heap %llx-%llx, screen %dx%dx%d\n",top,__bss_end,s,mid,b->w,b->h,b->bpp);
    if(top<s+0x4000000){klog("not enough memory (need 256 MB)\n");for(;;)asm("cli;hlt");}
    cpu_init(top,mid);heap_init(s+KOFF,mid+KOFF);fs_init(P2V(b->arc),b->arcn);wm_init(map_mmio(0,b->fb),b->pitch,b->w,b->h,b->bpp);
    task_new("desktop",wm_task,0,0);klog("TriOS: ready\n");
    for(;;){schedule();asm volatile("sti;hlt;cli");}
}
