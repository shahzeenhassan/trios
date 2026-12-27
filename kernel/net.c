// Drivers for common (virtual) network cards and a small polled IPv4 stack: ARP, DHCP, UDP, DNS, TCP client.
#include "net.h"
#define NRX 64
#define NTX 16
static struct{u64 addr;u16 len,sum;u8 st,err;u16 sp;}PACKED rxd[NRX] __attribute__((aligned(128)));
static struct{u64 addr;u16 len;u8 cso,cmd,st,css;u16 sp;}PACKED txd[NTX] __attribute__((aligned(128)));
static u8 rxb[NRX][2048] __attribute__((aligned(16))),txb[NTX][2048] __attribute__((aligned(16)));
static volatile u32*io;static u32 rxi,txi;static u8 mac[6];static u32 ip,mask,gw,dns;static u16 ipid;
static inline void outl(u16 p,u32 v){asm volatile("outl %0,%1"::"a"(v),"Nd"(p));} static inline u32 inl(u16 p){u32 v;asm volatile("inl %1,%0":"=a"(v):"Nd"(p));return v;}
static u32 pci(int b,int d,int f,int r){outl(0xCF8,1u<<31|b<<16|d<<11|f<<8|r);return inl(0xCFC);} static void pciw(int b,int d,int f,int r,u32 v){outl(0xCF8,1u<<31|b<<16|d<<11|f<<8|r);outl(0xCFC,v);}
static u16 g16(const u8*p){return p[0]<<8|p[1];} static u32 g32(const u8*p){return (u32)g16(p)<<16|g16(p+2);} static void p16(u8*p,u16 v){p[0]=v>>8;p[1]=v;} static void p32(u8*p,u32 v){p16(p,v>>16);p16(p+2,v);}
static u16 inw(u16 p){u16 v;asm volatile("inw %1,%0":"=a"(v):"Nd"(p));return v;}
static int kind;static u16 pio;static u32 seen;static u8 big[72*1024] __attribute__((aligned(4096))); // DMA memory for the port-based cards
static void nap(u32 ms){u64 t=ticks+ms;while(ticks<t)yield();}
// ---- Intel PRO/1000
static int e_init(void){io[0xD8/4]=~0u;io[0]|=1<<26;u64 t=ticks+20;while(ticks<t)yield();io[0xD8/4]=~0u;(void)io[0xC0/4];io[0]=(io[0]&~(1u<<3|1u<<31|1u<<30))|1<<6|1<<5;
        u32 l=io[0x5400/4],h=io[0x5404/4];for(int i=0;i<4;i++)mac[i]=l>>(8*i);mac[4]=h;mac[5]=h>>8;io[0x5404/4]=(h&0xFFFF)|1u<<31;for(int i=0;i<128;i++)io[0x5200/4+i]=0;
        for(int i=0;i<NRX;i++)rxd[i].addr=V2P(rxb[i]);for(int i=0;i<NTX;i++)txd[i].st=1;
        io[0x2800/4]=V2P(rxd);io[0x2804/4]=0;io[0x2808/4]=sizeof rxd;io[0x2810/4]=0;io[0x2818/4]=NRX-1;io[0x100/4]=1<<1|1<<15|1<<26;
        io[0x3800/4]=V2P(txd);io[0x3804/4]=0;io[0x3808/4]=sizeof txd;io[0x3810/4]=0;io[0x3818/4]=0;io[0x410/4]=10|8<<10|6<<20;io[0x400/4]=1<<1|1<<3|15<<4|64<<12;return 1;}
static void e_tx(const u8*d,u32 n){u32 i=txi;for(int k=0;k<2000000&&!(txd[i].st&1);k++)asm("pause");memcpy(txb[i],d,n);if(n<60){memset(txb[i]+n,0,60-n);n=60;}txd[i].addr=V2P(txb[i]);txd[i].len=n;txd[i].cmd=0x0B;txd[i].st=0;asm volatile("mfence");txi=(i+1)%NTX;io[0x3818/4]=txi;}
static int e_rx(u8*f){if(!(rxd[rxi].st&1))return -1;u32 n=rxd[rxi].len;int ok=(rxd[rxi].st&2)&&!rxd[rxi].err&&n>=14&&n<=1518;if(ok)memcpy(f,rxb[rxi],n);rxd[rxi].st=0;asm volatile("mfence":::"memory");io[0x2818/4]=rxi;rxi=(rxi+1)%NRX;return ok?(int)n:0;}
// ---- AMD PCnet (VirtualBox and VMware)
typedef volatile struct{u32 addr,st,len,x;}Pd;
#define PRX ((Pd*)big)
#define PTX ((Pd*)(big+1024))
#define PBUF(i) (big+4096+(i)*2048)
static void csr(int r,u32 v){outl(pio+0x14,r);outl(pio+0x10,v);} static u32 csrr(int r){outl(pio+0x14,r);return inl(pio+0x10);}
static int p_init(void){(void)inl(pio+0x18);(void)inw(pio+0x14);nap(5);outl(pio+0x10,0);csr(0,4);outl(pio+0x14,20);outl(pio+0x1C,2);u32 a=inl(pio),b=inl(pio+4);for(int i=0;i<4;i++)mac[i]=a>>(8*i);mac[4]=b;mac[5]=b>>8;
    for(int i=0;i<16;i++){PRX[i].addr=V2P(PBUF(i));PRX[i].len=0;PRX[i].st=0x8000F000u|(4096-1536);PTX[i].addr=V2P(PBUF(16+i));PTX[i].st=0;}u8*q=big+2048;memset(q,0,28);q[2]=4<<4;q[3]=4<<4;memcpy(q+4,mac,6);*(u32*)(q+20)=V2P(PRX);*(u32*)(q+24)=V2P(PTX);
    csr(1,V2P(q)&0xFFFF);csr(2,V2P(q)>>16);csr(3,0x5F00);csr(4,csrr(4)|0x800);csr(0,1);u64 t=ticks+200;while(!(csrr(0)&0x100)&&ticks<t)yield();if(!(csrr(0)&0x100))return 0;csr(0,2);rxi=txi=0;return 1;}
static void p_tx(const u8*d,u32 n){Pd*t=&PTX[txi];for(int k=0;k<200000&&(t->st>>31);k++)(void)csrr(0);if(n<60){memset(PBUF(16+txi)+n,0,60-n);}memcpy(PBUF(16+txi),d,n);n=MAX(n,60);t->len=0;asm volatile("":::"memory");t->st=0x8300F000u|(4096-n);txi=(txi+1)%16;csr(0,8);}
static int p_rx(u8*f){Pd*r=&PRX[rxi];if(r->st>>31)return -1;int n=(int)(r->len&0xFFF)-4,ok=!(r->st>>30&1)&&(r->st>>24&3)==3&&n>=14&&n<=1518;if(ok)memcpy(f,PBUF(rxi),n);r->len=0;asm volatile("":::"memory");r->st=0x8000F000u|(4096-1536);rxi=(rxi+1)%16;return ok?n:0;}
// ---- Realtek 8139
static int r_init(void){outb(pio+0x52,0);outb(pio+0x37,0x10);u64 t=ticks+200;while((inb(pio+0x37)&0x10)&&ticks<t)yield();for(int i=0;i<6;i++)mac[i]=inb(pio+i);outl(pio+0x30,V2P(big));outw(pio+0x3C,0);outb(pio+0x37,0x0C);outl(pio+0x44,0x8F|7<<8);outl(pio+0x40,7<<8|3<<24);outl(pio+0x4C,0);rxi=txi=0;return 1;}
static void r_tx(const u8*d,u32 n){u32 i=txi;static u8 used;for(int k=0;k<200000&&(used>>i&1)&&!(inl(pio+0x10+4*i)&0x2000);k++);u8*b=big+16384+i*2048;memcpy(b,d,n);if(n<60){memset(b+n,0,60-n);n=60;}outl(pio+0x20+4*i,V2P(b));outl(pio+0x10+4*i,n);used|=1<<i;txi=(i+1)%4;}
static int r_rx(u8*f){if(inb(pio+0x37)&1)return -1;asm volatile("":::"memory");u8*h=big+rxi;u32 st=h[0]|h[1]<<8,n=h[2]|h[3]<<8;if(!(st&1)||n<18||n>1522){r_init();return 0;}n-=4;memcpy(f,h+4,n);rxi=((rxi+n+4+4+3)&~3u)%8192;outw(pio+0x38,rxi-16);outw(pio+0x3E,0x11);return n;}
// ---- NE2000 family (Realtek 8029)
static void n_dma(u16 at,u16 n,int wr){outb(pio,0x22);outb(pio+7,0x40);outb(pio+10,n);outb(pio+11,n>>8);outb(pio+8,at);outb(pio+9,at>>8);outb(pio,wr?0x12:0x0A);}
static void n_read(u16 at,u8*b,u32 n){n=(n+1)&~1u;n_dma(at,n,0);for(u32 i=0;i<n;i+=2){u16 v=inw(pio+16);b[i]=v;b[i+1]=v>>8;}outb(pio+7,0x40);}
static int n_init(void){outb(pio+31,inb(pio+31));u64 t=ticks+100;while(!(inb(pio+7)&0x80)&&ticks<t)yield();outb(pio+7,255);outb(pio,0x21);outb(pio+14,0x49);outb(pio+10,0);outb(pio+11,0);outb(pio+12,0x20);outb(pio+13,2);u8 r[32];n_read(0,r,32);for(int i=0;i<6;i++)mac[i]=r[2*i];
    outb(pio,0x21);outb(pio+4,0x40);outb(pio+1,0x46);outb(pio+3,0x46);outb(pio+2,0x80);outb(pio+15,0);outb(pio+7,255);outb(pio,0x61);for(int i=0;i<6;i++)outb(pio+1+i,mac[i]);outb(pio+7,0x47);for(int i=0;i<8;i++)outb(pio+8+i,255);outb(pio,0x22);outb(pio+13,0);outb(pio+12,4);rxi=0x47;return 1;}
static void n_tx(const u8*d,u32 n){u8 b[1520];if(n>1514)return;memcpy(b,d,n);if(n<60){memset(b+n,0,60-n);n=60;}for(int k=0;k<200000&&(inb(pio)&4);k++);u32 m=(n+1)&~1u;n_dma(0x4000,m,1);for(u32 i=0;i<m;i+=2)outw(pio+16,b[i]|b[i+1]<<8);for(int k=0;k<100000&&!(inb(pio+7)&0x40);k++);outb(pio+7,0x40);outb(pio+4,0x40);outb(pio+5,n);outb(pio+6,n>>8);outb(pio,0x26);}
static int n_rx(u8*f){if(inb(pio+7)&0x10){n_init();return 0;}outb(pio,0x62);u8 cu=inb(pio+7);outb(pio,0x22);if(cu==rxi)return -1;u8 h[4];n_read(rxi<<8,h,4);int n=(h[2]|h[3]<<8)-4;if(h[1]<0x46||h[1]>=0x80||n<14||n>1518){n_init();return 0;}u32 at=(rxi<<8)+4,k=MIN((u32)n,0x8000-at);n_read(at,f,k);if(k<(u32)n)n_read(0x4600,f+k,n-k);rxi=h[1];outb(pio+3,rxi==0x46?0x7F:rxi-1);return n;}
// ---- virtio (KVM, Proxmox, cloud machines): legacy port interface, queue 0 receives, 1 sends
static struct{u32 n;volatile struct{u64 a;u32 l;u16 f,nx;}*d;volatile u16*av,*us;u16 last;}vq[2];
static int v_init(void){outb(pio+18,0);outb(pio+18,1);outb(pio+18,3);u32 fe=inl(pio)&(1<<5);outl(pio+4,fe);for(int q=0;q<2;q++){outw(pio+14,q);u32 n=inw(pio+12);if(!n||n>1024)return 0;u8*m=big+q*32768;memset(m,0,32768);vq[q].n=n;vq[q].d=(void*)m;vq[q].av=(void*)(m+16*n);vq[q].us=(void*)(m+((16*n+6+2*n+4095)&~4095u));vq[q].last=0;outl(pio+8,V2P(m)>>12);}
    for(int i=0;i<6;i++)mac[i]=inb(pio+20+i);u32 k=MIN(vq[0].n,NRX);for(u32 i=0;i<k;i++){vq[0].d[i].a=V2P(rxb[i]);vq[0].d[i].l=2048;vq[0].d[i].f=2;vq[0].av[2+i]=i;}asm volatile("mfence":::"memory");vq[0].av[1]=k;outb(pio+18,7);outw(pio+16,0);txi=0;return 1;}
static void v_tx(const u8*d,u32 n){u32 i=txi%MIN(vq[1].n,NTX);for(int k=0;k<2000000&&(u16)(vq[1].av[1]-vq[1].us[1])>=MIN(vq[1].n,NTX);k++)asm volatile("pause");memset(txb[i],0,10);memcpy(txb[i]+10,d,n);if(n<60){memset(txb[i]+10+n,0,60-n);n=60;}vq[1].d[i].a=V2P(txb[i]);vq[1].d[i].l=n+10;vq[1].d[i].f=0;vq[1].av[2+vq[1].av[1]%vq[1].n]=i;asm volatile("mfence":::"memory");vq[1].av[1]++;asm volatile("mfence":::"memory");outw(pio+16,1);txi++;}
static int v_rx(u8*f){if(vq[0].last==vq[0].us[1])return -1;asm volatile("mfence":::"memory");volatile u32*e=(volatile u32*)(vq[0].us+2)+2*(vq[0].last%vq[0].n);u32 i=e[0],n=e[1]-10;vq[0].last++;if(i>=NRX)return 0;int ok=n>=14&&n<=1518;if(ok)memcpy(f,rxb[i]+10,n);vq[0].av[2+vq[0].av[1]%vq[0].n]=i;asm volatile("mfence":::"memory");vq[0].av[1]++;outw(pio+16,0);return ok?(int)n:0;}
// ---- pick a card
static const struct{const char*name;int(*init)(void);void(*tx)(const u8*,u32);int(*rx)(u8*);}drv[]={{"",0,0,0},{"Intel PRO/1000",e_init,e_tx,e_rx},{"AMD PCnet",p_init,p_tx,p_rx},{"Realtek 8139",r_init,r_tx,r_rx},{"NE2000",n_init,n_tx,n_rx},{"virtio",v_init,v_tx,v_rx}};
static int match(u32 id){static const u16 e[]={0x100E,0x100F,0x1004,0x1008,0x1010,0x1011,0x1015,0x1019,0x1026,0x107C,0x10D3,0x153A,0x15B8};u32 v=id&0xFFFF,d=id>>16;if(v==0x8086)for(int i=0;i<LEN(e);i++)if(e[i]==d)return 1;if(v==0x1022&&(d==0x2000||d==0x2001))return 2;if(v==0x10EC&&d==0x8139)return 3;if((v==0x10EC&&d==0x8029)||(v==0x1050&&d==0x0940))return 4;if(v==0x1AF4&&d==0x1000)return 5;return 0;}
static int nic(void){for(int b=0;b<256;b++)for(int d=0;d<32;d++)for(int f=0;f<8;f++){u32 id=pci(b,d,f,0);if(id==~0u){if(!f)break;continue;}int k=match(id);if(!k){if(pci(b,d,f,8)>>24==2)seen=id;continue;}
        u32 bar=pci(b,d,f,0x10);if(k==1){if(bar&1||!(bar&~15u)||((bar&6)==4&&pci(b,d,f,0x14)))continue;}else if(!(bar&1)||!(bar&0xFFFC)){seen=id;continue;}pciw(b,d,f,4,(pci(b,d,f,4)&0xFFFF)|(k==1?6:5));if(k==1)io=map_mmio(1,bar&~15u);else pio=bar&0xFFFC;
        if(drv[k].init()){kind=k;klog("net: %s card\n",drv[k].name);return 1;}seen=id;}return 0;}
static void tx(const u8*d,u32 n){drv[kind].tx(d,n);}
static struct{u32 ip;u8 m[6];int ok;}arp[16];static int arpn;
static u32 csum(const u8*p,u32 n,u32 s){for(;n>1;n-=2,p+=2)s+=g16(p);if(n)s+=*p<<8;return s;} static u16 fold(u32 s){while(s>>16)s=(s&0xFFFF)+(s>>16);return ~s;}
static void arp_tx(int op,const u8*dm,u32 dip){u8 f[42];memset(f,255,6);if(op==2)memcpy(f,dm,6);memcpy(f+6,mac,6);p16(f+12,0x806);p16(f+14,1);p16(f+16,0x800);f[18]=6;f[19]=4;p16(f+20,op);memcpy(f+22,mac,6);p32(f+28,ip);memset(f+32,0,6);if(op==2)memcpy(f+32,dm,6);p32(f+38,dip);tx(f,42);}
void net_poll(void);
static int hop(u32 d,u8*m){if(d==~0u){memset(m,255,6);return 1;}if((d&mask)!=(ip&mask))d=gw;for(int t=0;t<40;t++){for(int i=0;i<16;i++)if(arp[i].ok&&arp[i].ip==d){memcpy(m,arp[i].m,6);return 1;}if(t%10==0)arp_tx(1,0,d);sleep_ms(20);net_poll();}return 0;}
static int ip_tx(u32 d,int proto,const u8*pl,u32 n){u8 f[1514];if(n>1480||!hop(d,f))return 0;memcpy(f+6,mac,6);p16(f+12,0x800);u8*h=f+14;h[0]=0x45;h[1]=0;p16(h+2,n+20);p16(h+4,++ipid);p16(h+6,0x4000);h[8]=64;h[9]=proto;p16(h+10,0);p32(h+12,ip);p32(h+16,d);p16(h+10,fold(csum(h,20,0)));memcpy(h+20,pl,n);tx(f,n+34);return 1;}
static int udp_tx(u32 d,u16 sp,u16 dp,const u8*b,u32 n){u8 p[1480];if(n>1400)return 0;p16(p,sp);p16(p+2,dp);p16(p+4,n+8);p16(p+6,0);memcpy(p+8,b,n);u32 s=17+n+8;u8 a[8];p32(a,ip);p32(a+4,d);s=csum(a,8,s);u16 c=fold(csum(p,n+8,s));p16(p+6,c?c:0xFFFF);return ip_tx(d,17,p,n+8);}
static struct{u16 port;u32 from;u32 n;u8 b[1500];}ud; // the one UDP reply being waited for
// ---- TCP: in-order receive ring, one unacknowledged segment at a time
#define RING 65536
struct Conn{int st;Task*task;u32 ip;u16 lp,rp;u32 snd,una,rcv;u32 head,tail;int fin,rst;u8 ring[RING];}; // st: 0 free, 1 SYN sent, 2 open
static Conn cs[8];
static u32 room(Conn*c){return RING-1-((c->head-c->tail)&(RING-1));}
static int seg(Conn*c,int fl,u32 seq,const u8*b,u32 n){u8 p[1480];u32 h=fl&2?24:20;p16(p,c->lp);p16(p+2,c->rp);p32(p+4,seq);p32(p+8,fl&16?c->rcv:0);p[12]=h/4<<4;p[13]=fl;p16(p+14,room(c));p32(p+16,0);if(fl&2){p[20]=2;p[21]=4;p16(p+22,1460);}memcpy(p+h,b,n);u8 a[8];p32(a,ip);p32(a+4,c->ip);p16(p+16,fold(csum(p,h+n,csum(a,8,6+h+n))));return ip_tx(c->ip,6,p,h+n);}
static void tcp_rx(u32 from,const u8*p,u32 n){if(n<20)return;u32 h=(p[12]>>4)*4;if(h<20||h>n)return;for(int i=0;i<8;i++){Conn*c=&cs[i];if(!c->st||c->ip!=from||c->rp!=g16(p)||c->lp!=g16(p+2))continue;u32 sq=g32(p+4),ak=g32(p+8);int fl=p[13];p+=h;n-=h;
        if(fl&4){if(c->st==1?(fl&16)&&ak==c->snd:sq-c->rcv<RING)c->rst=1;return;}if(c->st==1){if((fl&18)==18&&ak==c->snd){c->rcv=sq+1;c->una=ak;c->st=2;seg(c,16,c->snd,0,0);}return;}
        if((fl&16)&&(i32)(ak-c->una)>0&&(i32)(ak-c->snd)<=0)c->una=ak;if(!n&&!(fl&1))return;
        u32 skip=c->rcv-sq;if((i32)skip>=0&&skip<=n&&!c->fin){p+=skip;n-=skip;u32 k=MIN(n,room(c));for(u32 j=0;j<k;j++)c->ring[(c->head+j)&(RING-1)]=p[j];c->head=(c->head+k)&(RING-1);c->rcv+=k;if((fl&1)&&k==n){c->rcv++;c->fin=1;}}
        seg(c,16,c->snd,0,0);return;}}
static void ip_rx(const u8*h,u32 n){if(n<20||h[0]>>4!=4)return;u32 hl=(h[0]&15)*4,tl=g16(h+2);if(hl<20||tl<hl||tl>n||fold(csum(h,hl,0))||(g16(h+6)&0x3FFF))return;u32 d=g32(h+16),s=g32(h+12);if(ip&&d!=ip&&d!=~0u)return;const u8*p=h+hl;n=tl-hl;
    if(h[9]==6){if(d!=ip)return;u8 a[8];p32(a,s);p32(a+4,d);if(!fold(csum(p,n,csum(a,8,6+n))))tcp_rx(s,p,n);}
    if(h[9]==17&&n>=8&&ud.port&&g16(p+2)==ud.port&&!ud.n){u32 l=g16(p+4);if(l<=8||l>n||l-8>sizeof ud.b)return;ud.from=s;ud.n=l-8;memcpy(ud.b,p+8,l-8);}
    if(h[9]==1&&n>=8&&n<1400&&p[0]==8&&ip&&d==ip){u8 r[1400];memcpy(r,p,n);r[0]=0;p16(r+2,0);p16(r+2,fold(csum(r,n,0)));for(int i=0;i<16;i++)if(arp[i].ok&&arp[i].ip==((s&mask)==(ip&mask)?s:gw)){ip_tx(s,1,r,n);break;}}}
void net_poll(void){static int busy;if(!kind||busy)return;busy=1;static u8 f[2048];for(int g=0,n;g<256&&(n=drv[kind].rx(f))>=0;g++){if(!n)continue;u16 t=g16(f+12);
        if(t==0x806&&n>=42&&g16(f+20)<=2){u32 s=g32(f+28);int at=-1;for(int i=0;i<16;i++)if(arp[i].ok&&arp[i].ip==s)at=i;if(at<0&&ip&&g32(f+38)==ip)at=arpn++%16;if(at>=0&&s){arp[at].ip=s;memcpy(arp[at].m,f+22,6);arp[at].ok=1;}if(g16(f+20)==1&&ip&&g32(f+38)==ip)arp_tx(2,f+22,s);}
        busy=0;if(t==0x800)ip_rx(f+14,n-14);busy=1;}busy=0;}
static int udp_wait(u32 ms){u64 e=ticks+ms;while(ticks<e){net_poll();if(ud.n)return 1;sleep_ms(3);}return 0;}
static int dhcp(void){u32 xid=rdrand64(),off=0,srv=0;for(int t=0;t<8;t++){u8 b[300];memset(b,0,300);b[0]=1;b[1]=1;b[2]=6;p32(b+4,xid);p16(b+10,0x8000);memcpy(b+28,mac,6);p32(b+236,0x63825363);u8*o=b+240;*o++=53;*o++=1;*o++=off?3:1;if(off){*o++=50;*o++=4;p32(o,off);o+=4;*o++=54;*o++=4;p32(o,srv);o+=4;}*o++=55;*o++=3;*o++=1;*o++=3;*o++=6;*o=255;
        ud.port=68;ud.n=0;u32 si=ip;ip=0;udp_tx(~0u,68,67,b,300);ip=si;u64 end=ticks+1500;while(ticks<end&&udp_wait(end-ticks)){u8*r=ud.b;if(ud.n<241||r[0]!=2||g32(r+4)!=xid||g32(r+236)!=0x63825363){ud.n=0;continue;}int ty=0;u32 mk=0xFFFFFF00,g=0,d=0,sv=ud.from;for(u32 i=240;i+1<ud.n&&r[i]!=255;){if(!r[i]){i++;continue;}u32 l=r[i+1];if(i+2+l>ud.n)break;const u8*v=r+i+2;if(r[i]==53&&l)ty=v[0];if(l>=4){if(r[i]==1)mk=g32(v);if(r[i]==3)g=g32(v);if(r[i]==6)d=g32(v);if(r[i]==54)sv=g32(v);}i+=2+l;}
            if(ty==2&&!off){off=g32(r+16);srv=sv;break;}if(ty==5&&off){ip=g32(r+16);mask=mk;gw=g;dns=d?d:g;ud.port=0;return 1;}if(ty==6)off=0;ud.n=0;}}ud.port=0;return 0;}
static int nlock;static Task*nowner;static void lock(void){while(nlock)sleep_ms(5);nlock=1;nowner=cur;} static void unlock(void){nlock=0;}
int net_up(const char**err){lock();if(!kind&&!nic()){unlock();static char m[400];if(seen)ksnprintf(m,400,"This computer's network card (number %04x:%04x) is not one TriOS knows. In VirtualBox, turn the machine off and choose Settings > Network > Adapter Type: Intel PRO/1000 MT Desktop.",seen&0xFFFF,seen>>16);else strlcpy(m,"This computer has no network card. In VirtualBox, turn the machine off, open Settings > Network, tick \"Enable Network Adapter\" and choose \"NAT\".",400);*err=m;return 0;}if(!ip&&!dhcp()){unlock();*err="The network did not give this computer an address. Check that the network cable or virtual network is connected.";return 0;}static int said;if(!said++)klog("net: address %d.%d.%d.%d\n",ip>>24,ip>>16&255,ip>>8&255,ip&255);unlock();return 1;}
int net_dns(const char*h,u32*out){u32 v=0;int k=0;const char*p=h;for(;k<4;k++){char*e;if(*p<'0'||*p>'9')break;i64 x=kstrtol(p,&e,10);if(x>255)break;v=v<<8|x;p=e;if(k<3){if(*p!='.')break;p++;}}if(k==4&&!*p){*out=v;return 1;}
    if(strlen(h)>250)return 0;lock();for(int t=0;t<4;t++){u8 b[300];u16 id=rdrand64();memset(b,0,12);p16(b,id);b[2]=1;b[5]=1;u8*o=b+12;for(p=h;*p;){const char*e=strchr(p,'.');int l=e?e-p:(int)strlen(p);if(l<1||l>63){unlock();return 0;}*o++=l;memcpy(o,p,l);o+=l;p+=l+(e!=0);}*o++=0;p16(o,1);p16(o+2,1);o+=4;
        ud.port=20000+(rdrand64()>>20)%40000;ud.n=0;udp_tx(dns,ud.port,53,b,o-b);u64 end=ticks+2000;while(ticks<end&&udp_wait(end-ticks)){u8*r=ud.b;u32 n=ud.n,i=12;if(n<12||g16(r)!=id||ud.from!=dns){ud.n=0;continue;}int an=g16(r+6),q=g16(r+4);
            #define SKIP() while(i<n){if(r[i]>=0xC0){i+=2;break;}if(!r[i]){i++;break;}i+=r[i]+1;}
            while(q--&&i<n){SKIP();i+=4;}while(an--&&i<n){SKIP();if(i+10>n)break;u32 ty=g16(r+i),l=g16(r+i+8);i+=10;if(i+l>n)break;if(ty==1&&l==4){*out=g32(r+i);ud.port=0;unlock();return 1;}i+=l;}
            if((r[3]&15)==3){ud.port=0;unlock();return 0;}break;}}ud.port=0;unlock();return 0;}
Conn*tcp_open(u32 d,u16 port){Conn*c=0;for(int i=0;i<8;i++)if(!cs[i].st){c=&cs[i];break;}if(!c)return 0;c->task=cur;c->ip=d;c->rp=port;static u16 np;c->lp=30000+(np?0:rdrand64()%20000);if(np)c->lp=np;np=c->lp+1;if(np>60000)np=30000;c->una=rdrand64();c->snd=c->una+1;c->rcv=0;c->head=c->tail=0;c->fin=c->rst=0;c->st=1;
    for(int t=0;t<5;t++){if(!seg(c,2,c->una,0,0))break;u64 e=ticks+1000+t*1000;while(ticks<e&&c->st==1&&!c->rst){net_poll();if(c->st==1)sleep_ms(3);}if(c->st==2)return c;if(c->rst)break;}c->st=0;return 0;}
int tcp_send(Conn*c,const void*b,u32 n){const u8*p=b;while(n){u32 k=MIN(n,1400),sq=c->snd;c->snd+=k;for(int t=0;;t++){if(c->rst||t==6)return -1;seg(c,24,sq,p,k);u64 e=ticks+500*(t+1);while(ticks<e&&(i32)(c->una-sq-k)<0&&!c->rst){net_poll();if((i32)(c->una-sq-k)<0)sleep_ms(2);}if((i32)(c->una-sq-k)>=0)break;}p+=k;n-=k;}return 0;}
int tcp_recv(Conn*c,void*b,u32 n,u32 ms){u64 e=ticks+ms;for(;;){net_poll();u32 h=(c->head-c->tail)&(RING-1);if(h){u32 low=room(c);h=MIN(h,n);for(u32 i=0;i<h;i++)((u8*)b)[i]=c->ring[(c->tail+i)&(RING-1)];c->tail=(c->tail+h)&(RING-1);if(low<RING/2&&room(c)>=RING/2&&!c->fin)seg(c,16,c->snd,0,0);return h;}if(c->fin)return 0;if(c->rst||ticks>=e)return -1;sleep_ms(2);}}
void tcp_close(Conn*c){if(!c||!c->st)return;if(c->st==2&&!c->rst){seg(c,c->fin?17:20,c->snd,0,0);}c->st=0;}
void net_drop(Task*t){for(int i=0;i<8;i++)if(cs[i].st&&cs[i].task==t)cs[i].st=0;if(nlock&&nowner==t){nlock=0;ud.port=0;}}
