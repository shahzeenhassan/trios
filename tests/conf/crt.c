#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include <setjmp.h>
#ifdef _WIN32
#include <windows.h>
#endif
static int fails; static void eq(const char*w,const char*a,const char*b){ if(strcmp(a,b)){fails++;printf("FAIL %s: got [%s] want [%s]\n",w,a,b);} }
static int cmp(const void*a,const void*b){ return *(int*)a-*(int*)b; }
static void bye(void){ puts("atexit ran"); }
int main(void){ char b[200];
#define T(want,...) sprintf(b,__VA_ARGS__); eq(#__VA_ARGS__,b,want)
 T("  42|42   |00042|+42","%4d|%-5d|%05d|%+d",42,42,42,42); T("ff FF 0x1f 17","%x %X %#x %o",255,255,31,15); T("3.142 1.50e+03 0.0001 1e-05 100000","%.3f %.2e %g %g %g",3.14159,1500.0,0.0001,0.00001,100000.0);
 T("abc       |  abc|ab","%-10s|%5s|%.2s","abc","abc","abc"); T("-9223372036854775808 18446744073709551615","%lld %llu",(long long)1<<63,~0ull); T("1 2 3 4 5 6 7.5 8 9.25","%d %d %d %d %d %d %.1f %d %.2f",1,2,3,4,5,6,7.5,8,9.25);
 T("0.8415 0.5403 2.7183 1.0000 1024 1.4142 0.7854","%.4f %.4f %.4f %.4f %.0f %.4f %.4f",sin(1),cos(1),exp(1),log(exp(1)),pow(2,10),sqrt(2),atan2(1,1)); T("2.2214","%.4f",pow(3.0,0.7265)); T("-3 -2 3 2","%.0f %.0f %.0f %.0f",floor(-2.5),ceil(-2.5),ceil(2.5),floor(2.5));
 int a[1000]; srand(7); for(int i=0;i<1000;i++)a[i]=rand()%5000; qsort(a,1000,sizeof*a,cmp); int ok=1; for(int i=1;i<1000;i++) if(a[i-1]>a[i])ok=0; T("1","%d",ok); int k=a[500]; T("1","%d",bsearch(&k,a,1000,4,cmp)!=NULL);
 int x,n; double d; char w[20]; T("4","%d",sscanf("12 3.5 hey 0x1F","%d %lf %s %i",&x,&d,w,&n)); T("12 3.5 hey 31","%d %g %s %d",x,d,w,n); T("255 -7","%ld %d",strtol("ff",NULL,16),atoi("-7x"));
 strcpy(b,"a,b;c"); char*t=strtok(b,",;"); char o[20]=""; while(t){strcat(o,t);t=strtok(NULL,",;");} eq("strtok",o,"abc");
 FILE*f=fopen("t.txt","w"); fprintf(f,"line1\nline2\n"); fclose(f); f=fopen("t.txt","r"); fgets(b,200,f); fgets(b,200,f); eq("file",b,"line2\n"); fseek(f,0,SEEK_END); x=ftell(f); fclose(f); T("12","%d",x); remove("t.txt"); T("1","%d",fopen("t.txt","r")==NULL);
 char*p=malloc(10); strcpy(p,"grow"); p=realloc(p,100000); eq("realloc",p,"grow"); memset(p,1,100000); free(p);
 jmp_buf j; volatile int hops=0; if(setjmp(j)<3){ hops++; longjmp(j,hops); } T("3","%d",hops);
 float ff=0; for(int i=0;i<10;i++)ff+=0.1f; T("1.0000","%.4f",ff);
#ifdef _WIN32
 T("wide ok 42","%ls %d",L"wide ok",42); wchar_t wb[50]; char u[50]; MultiByteToWideChar(CP_UTF8,0,"h\xC3\xA9",-1,wb,50); T("2","%d",lstrlenW(wb)); WideCharToMultiByte(CP_UTF8,0,wb,-1,u,50,NULL,NULL); eq("utf8",u,"h\xC3\xA9");
 char*v=VirtualAlloc(NULL,1<<20,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE); v[1<<19]=5; T("5 0","%d %d",v[1<<19],v[9]); DWORD t0=GetTickCount(); Sleep(120); T("1","%d",GetTickCount()-t0>=110);
#endif
 atexit(bye); printf("%s, %d failures\n",fails?"FAILED":"ALL PASSED",fails); return fails; }
