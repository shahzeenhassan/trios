int printf(const char*,...); int scanf(const char*,...); void*calloc(unsigned long,unsigned long); void free(void*); double sqrt(double);
int main(void){ int n; printf("Count primes up to: "); if(scanf("%d",&n)!=1||n<2||n>50000000){ printf("Enter 2 to 50000000.\n"); return 1; }
  char*c=calloc(n+1,1); int k=0,last=0; int r=(int)sqrt((double)n); for(int i=2;i<=n;i++){ if(c[i])continue; k++; last=i; if(i<=r) for(int j=i*i;j<=n;j+=i)c[j]=1; }
  free(c); printf("There are %d primes. The largest is %d (%.2f%% are prime).\n",k,last,100.0*k/n); return 0; }
