#include <stdio.h>
int main(int c,char**v){ printf("about to touch kernel memory\n"); *(volatile int*)(sizeof(void*)==4?0x40100000:0x100000)=1; printf("FAILED: kernel memory was writable\n"); return 0; }
