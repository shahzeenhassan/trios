#include <stdio.h>
#include <stdlib.h>
#include <time.h>
int main(void){
    int n, g, tries=0; char name[40];
    srand((unsigned)time(NULL)); n=rand()%100+1;
    printf("Guess the number\n================\nWhat is your name? "); fflush(stdout);
    if(scanf("%39s",name)!=1) return 1;
    printf("Hi %s! I picked a number from 1 to 100.\n",name);
    for(;;){ printf("Your guess: "); fflush(stdout); if(scanf("%d",&g)!=1) return 1; tries++;
        if(g<n) puts("Too low."); else if(g>n) puts("Too high.");
        else { printf("Correct! It took you %d %s (%.1f%% of the range).\n",tries,tries==1?"try":"tries",tries*100.0/100); return 0; } }
}
