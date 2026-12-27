#include <stdio.h>
int main(void){ printf("spinning forever\n"); for(volatile long i=0;;i++); }
