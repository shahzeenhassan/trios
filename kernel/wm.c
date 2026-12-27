// Desktop: compositor, windows, taskbar, icons, consoles, dialogs.
#include "kernel.h"
int sw,sh,mouse_x,mouse_y,mouse_b; static u32 *fb,*back,*wall; static int fbp; static Surf S;
static Win *zlist; static int dirty=1; static Win*drag; static int dx0,dy0; static Win*grab; static int menu;
#define BAR 38
#define TITLE 28
#define INK 0x1B2430
#define PAPER 0xF4F5F2
#define EDGE 0x8C96A3
typedef struct{int type,a,b,c;}In; static In inq[256]; static volatile int ih,it;
static void push(In e){if((ih+1)%256!=it){inq[ih]=e;ih=(ih+1)%256;}}
void wm_input_mouse(int dx,int dy,int b,int wh){if(wh)push((In){3,wh,0,0});mouse_x=MIN(MAX(mouse_x+dx,0),sw-1);mouse_y=MIN(MAX(mouse_y+dy,0),sh-1);push((In){1,mouse_x,mouse_y,b});}
void wm_input_key(int sc,int down,int ext){push((In){2,sc,down,ext});}

// ---- windows
static void unlink(Win*w){for(Win**p=&zlist;*p;p=&(*p)->next)if(*p==w){*p=w->next;break;}w->next=0;}
static void raise(Win*w){unlink(w);Win**p=&zlist;while(*p)p=&(*p)->next;*p=w;dirty=1;}
static Win*top(void){Win*w=0;for(Win*p=zlist;p;p=p->next)if(!p->hidden)w=p;return w;}
static int rx0=1<<30,ry0=1<<30,rx1,ry1; // damaged area, used when only window contents changed
void win_dirty(Win*w){if(w){rx0=MIN(rx0,w->x-1);ry0=MIN(ry0,w->y-TITLE-1);rx1=MAX(rx1,w->x+w->w+4);ry1=MAX(ry1,w->y+w->h+5);if(!dirty)dirty=2;}else dirty=1;wake(&tasks[1]);}
Win *win_create(const char*t,int w,int h,u32 accent){
    static int cas;w=MIN(MAX(w,60),sw-4);h=MIN(MAX(h,20),sh-BAR-TITLE-4);
    Win*n=kzalloc(sizeof*n);n->used=1;n->w=w;n->h=h;strlcpy(n->title,t,80);n->buf=kmalloc(w*h*4);n->task=cur;n->accent=accent;g_init(&n->s,n->buf,w,h);g_fill(&n->s,0,0,w,h,PAPER);
    int c=(cas++%6)*24-60;n->x=MAX(2,MIN((sw-w)/2+c+40,sw-w-2));n->y=MAX(TITLE+2,MIN((sh-BAR-h)/2+c+30,sh-BAR-h-2));raise(n);win_dirty(n);return n;}
void win_resize(Win*w,int W,int H){W=MIN(MAX(W,60),sw-4);H=MIN(MAX(H,20),sh-BAR-TITLE-4);if(W==w->w&&H==w->h)return;kfree(w->buf);w->w=W;w->h=H;w->buf=kmalloc(W*H*4);g_init(&w->s,w->buf,W,H);g_fill(&w->s,0,0,W,H,PAPER);w->x=MAX(2,MIN(w->x,sw-W-2));w->y=MAX(TITLE+2,MIN(w->y,sh-BAR-H-2));win_dirty(w);}
static void detach(Win*w){unlink(w);if(drag==w)drag=0;if(grab==w)grab=0;dirty=1;wake(&tasks[1]);}
void win_close(Win*w){if(!w||!w->used)return;detach(w);w->used=0;if(cur->con==w)cur->con=0;kfree(w->buf);kfree(w);}
void wm_drop_task(Task*t){net_drop(t);for(Win*w=zlist,*n;w;w=n){n=w->next;if(w->task==t)detach(w);}t->con=0;}
static void post(Win*w,Event e){int n=(w->qh+1)%64;if(e.type==EV_MOVE&&w->qh!=w->qt){Event*l=&w->q[(w->qh+63)%64];if(l->type==EV_MOVE){*l=e;wake(w->task);return;}}if(n!=w->qt){w->q[w->qh]=e;w->qh=n;}wake(w->task);}
int win_poll(Win*w,Event*e){if(w->qh==w->qt)return 0;*e=w->q[w->qt];w->qt=(w->qt+1)%64;return 1;}
int win_wait(Win*w,Event*e,u64 d){while(!win_poll(w,e)){if(ticks>=d)return 0;wait_until(d);}return 1;}

// ---- icons
enum{K_NONE,K_EXE,K_APK,K_DMG,K_TXT,K_APP,K_DIR,K_WEB};
static const struct{const char*tag;u32 c;}kinds[]={{"",0},{"EXE",0x2F6FB7},{"APK",0x3C8D4F},{"DMG",0x6B7280},{"TXT",0xB08A3C},{"APP",0x8A4FA3},{"DIR",0x4C7A8C},{"WWW",0xC9822B}};
static int kind_of(File*f){const char*e=strrchr(f->name,'.');if(!e)return K_TXT;return !stricmp(e,".exe")?K_EXE:!stricmp(e,".apk")?K_APK:!stricmp(e,".dmg")?K_DMG:!stricmp(e,".web")||!stricmp(e,".html")||!stricmp(e,".htm")?K_WEB:K_TXT;}
void icon_draw(Surf*s,int x,int y,int k,const char*name,u32 ink,int sel){ // 92x88 cell
    if(sel)g_round(s,x,y,92,88,8,0x3D5A73);
    g_round(s,x+22,y+6,48,48,k==K_EXE?4:k==K_APK?14:k==K_DMG?24:8,kinds[k].c);
    int w=g_textw(kinds[k].tag,F_BOLD,-1);g_text(s,x+46-w/2,y+22,kinds[k].tag,0xFFFFFF,F_BOLD);
    char b[40];strlcpy(b,name,40);while(g_textw(b,F_UI,-1)>98&&strlen(b)>4){int l=strlen(b);strlcpy(b+l-4,"...",4);if(l<=5)break;}
    g_text(s,x+46-g_textw(b,F_UI,-1)/2,y+62,b,ink,F_UI);}
static int icon_sel=-1;static u64 icon_t;
static int icon_pos(int n,int*x,int*y){int rows=(sh-BAR-30)/96;*x=18+n/rows*100;*y=18+n%rows*96;return 1;}
static int vis(int i){return files[i].used&&files[i].name[0]!='~';} // "~" files belong to apps
static File*icon_at(int mx,int my,int*idx){int n=0;for(int i=0;i<256;i++)if(vis(i)){int x,y;icon_pos(n,&x,&y);if(mx>=x&&mx<x+92&&my>=y&&my<y+88){*idx=n;return &files[i];}n++;}*idx=-1;return 0;}

// ---- compositor
static const char*mitems[]={"About TriOS","Close front app","Restart","Shut down"};
#define MW 180
#define MH (LEN(mitems)*30+12)
static void mkwall(void){Surf w;g_init(&w,wall,sw,sh);for(int y=0;y<sh;y++){int t=y*255/sh;u32 c=(0x14+(0x3A-0x14)*t/255)<<16|(0x26+(0x5C-0x26)*t/255)<<8|(0x36+(0x66-0x36)*t/255);for(int x=0;x<sw;x++)wall[y*sw+x]=c;}
    g_ring(&w,sw/2-70,sh/2+20,120,120,14,0x2F6FB7);g_ring(&w,sw/2+70,sh/2+20,120,120,14,0x9AA3AF);g_ring(&w,sw/2,sh/2-100,120,120,14,0x3C8D4F);
    const char*t="TriOS";g_text(&w,sw/2-g_textw(t,F_HUGE,-1)/2,sh/2+190,t,0xE6EDF0,F_HUGE);}
static void compose(void){
    for(int j=S.cy0;j<S.cy1;j++)memcpy(back+j*sw+S.cx0,wall+j*sw+S.cx0,(S.cx1-S.cx0)*4);int n=0;
    for(int i=0;i<256;i++)if(vis(i)){int x,y;icon_pos(n,&x,&y);icon_draw(&S,x,y,kind_of(&files[i]),strcmp(files[i].name,"Browser.web")?files[i].name:"Browser",0xFFFFFF,n==icon_sel);n++;}
    Win*tw=top();
    for(Win*w=zlist;w;w=w->next){if(w->hidden)continue;int f=w==tw;
        g_fill(&S,w->x+3,w->y-TITLE+4,w->w,w->h+TITLE,0x101820);
        g_fill(&S,w->x-1,w->y-TITLE-1,w->w+2,w->h+TITLE+2,EDGE);
        g_fill(&S,w->x,w->y-TITLE,w->w,TITLE,f?INK:0x66707D);g_fill(&S,w->x,w->y-TITLE,5,TITLE,w->accent);
        Surf t=g_sub(&S,w->x,w->y-TITLE,w->w-34,TITLE);g_text(&t,14,5,w->title,0xFFFFFF,F_BOLD);
        int cx=w->x+w->w-17,cy=w->y-TITLE/2;g_line(&S,cx-5,cy-5,cx+5,cy+5,2,0xFFFFFF);g_line(&S,cx-5,cy+5,cx+5,cy-5,2,0xFFFFFF);
        g_blit(&S,w->x,w->y,w->buf,w->w,w->h,w->w);}
    int y=sh-BAR;g_fill(&S,0,y,sw,BAR,INK);g_round(&S,6,y+5,76,28,6,menu?0x3D5A73:0x2C3B4D);g_text(&S,24,y+10,"TriOS",0xFFFFFF,F_BOLD);
    int x=92;for(int i=1;i<32;i++)for(Win*w=zlist;w;w=w->next)if(w->task->id==i&&x<sw-300){g_round(&S,x,y+5,150,28,6,w==tw?0x3D5A73:0x253242);g_fill(&S,x+8,y+13,4,12,w->accent);Surf t=g_sub(&S,x+18,y,126,BAR);g_text(&t,0,10,w->title,0xFFFFFF,F_UI);x+=156;}
    char b[64];int Y,M,D,wd;i64 t=unix_time();civil(t,&Y,&M,&D,&wd);ksnprintf(b,64,"%04d-%02d-%02d   %02d:%02d",Y,M,D,(int)(t/3600%24),(int)(t/60%60));g_text(&S,sw-14-g_textw(b,F_UI,-1),y+10,b,0xE6EDF0,F_UI);
    if(menu){int my=y-MH-4;g_fill(&S,5,my-1,MW+2,MH+2,EDGE);g_fill(&S,6,my,MW,MH,PAPER);for(int i=0;i<LEN(mitems);i++){if(mouse_x>=6&&mouse_x<6+MW&&mouse_y>=my+6+i*30&&mouse_y<my+36+i*30)g_fill(&S,6,my+6+i*30,MW,30,0xCFDBE4);g_text(&S,20,my+12+i*30,mitems[i],INK,F_UI);}}
}
static const char*arrow[]={"X","XX","X.X","X..X","X...X","X....X","X.....X","X......X","X.......X","X........X","X.....XXXXX","X..X..X","X.X X..X","XX  X..X","X    X..X","     X..X","      XX"};
static int px=-1,py;
static int fb24;
static void blit_rect(int x,int y,int w,int h){w=MAX(0,MIN(w,sw-x));for(int j=MAX(y,0);j<MIN(y+h,sh);j++){if(!fb24){memcpy((u8*)fb+j*fbp+x*4,back+j*sw+x,w*4);continue;}u8*d=(u8*)fb+j*fbp+x*3;u32*q=back+j*sw+x;for(int i=0;i<w;i++,d+=3){d[0]=q[i];d[1]=q[i]>>8;d[2]=q[i]>>16;}}}
static void cursor(void){if(px>=0)blit_rect(px,py,12,18);px=mouse_x;py=mouse_y;for(int j=0;j<LEN(arrow);j++)for(int i=0;arrow[j][i];i++)if(px+i<sw&&py+j<sh&&arrow[j][i]!=' '){u32 c=arrow[j][i]=='X'?0x101820:0xFFFFFF;u8*d=(u8*)fb+(py+j)*fbp;if(fb24){d+=(px+i)*3;d[0]=c;d[1]=c>>8;d[2]=c>>16;}else((u32*)d)[px+i]=c;}}

// ---- keyboard map (set 1, US)
static const char kl[]="\0\x1b""1234567890-=\b\tqwertyuiop[]\r\0asdfghjkl;'`\0\\zxcvbnm,./\0*\0 ",ku[]="\0\x1b!@#$%^&*()_+\b\tQWERTYUIOP{}\r\0ASDFGHJKL:\"~\0|ZXCVBNM<>?\0*\0 ";
static int shift,ctrl,caps;
static void key(int sc,int down,int ext){
    if(sc==0x2A||sc==0x36){if(!ext)shift=down;}if(sc==0x1D)ctrl=down;if(sc==0x3A&&down)caps^=1;
    int ch=0,vk=0;static const u8 nav[]={0x24,0x26,0x21,0,0x25,0,0x27,0,0x23,0x28,0x22,0x2D,0x2E};
    if(sc<0x3A){ch=(shift?ku:kl)[sc];if(caps&&((ch|32)>='a'&&(ch|32)<='z'))ch^=32;int c=kl[sc];vk=c>='a'&&c<='z'?c-32:c>='0'&&c<='9'?c:c==' '||c=='\b'||c=='\t'||c=='\r'||c==27?c:0;
        if(!vk&&c){static const char p[]=";=,-./`[\\]'";static const u8 v[]={0xBA,0xBB,0xBC,0xBD,0xBE,0xBF,0xC0,0xDB,0xDC,0xDD,0xDE};for(int i=0;i<11;i++)if(p[i]==c)vk=v[i];}}
    else if(sc>=0x3B&&sc<=0x44)vk=0x70+sc-0x3B;else if(sc==0x57||sc==0x58)vk=0x7A+sc-0x57;
    else if(sc>=0x47&&sc<=0x53){static const char np[]="789-456+1230.";if(sc==0x4A){ch='-';vk=0x6D;}else if(sc==0x4E){ch='+';vk=0x6B;}else if(ext)vk=nav[sc-0x47];else{ch=np[sc-0x47];vk=ch=='.'?0x6E:0x60+ch-'0';}}
    if(sc==0x1D)vk=0x11;if(sc==0x2A||sc==0x36)vk=0x10;if(sc==0x38)vk=0x12;
    if(ctrl&&(ch|32)>='a'&&(ch|32)<='z')ch&=31;
    Win*w=top();if(w&&(vk||ch))post(w,(Event){down?EV_KEY:EV_KEYUP,shift,ctrl,down?ch:0,vk});}
static void about(void*a){(void)a;char b[500];ksnprintf(b,500,"TriOS 3.0\n\nA hobby operating system written from scratch: its own boot loader, kernel, desktop, and loaders for Windows .exe, Android .apk and macOS .dmg files.\n\nMemory in use: %lld KB kernel, %lld MB free for apps\nUp for %lld seconds",heap_used()/1024,pages_free()/256,ticks/1000);msgbox("About TriOS",b,0);}
static void reboot(void){outb(0x64,0xFE);struct{u16 l;u64 b;}PACKED z={0,0};asm volatile("lidt %0; int3"::"m"(z));}
static void poweroff(void){outw(0x604,0x2000);outw(0x4004,0x3400);outw(0xB004,0x2000);g_init(&S,back,sw,sh);g_fill(&S,0,0,sw,sh,0);const char*t="It is now safe to turn off your computer.";g_text(&S,(sw-g_textw(t,F_BIG,-1))/2,sh/2,t,0xFFFFFF,F_BIG);blit_rect(0,0,sw,sh);for(;;)asm("cli;hlt");}
static void ask_close(Win*w){if(w->closing||(w->con&&w->task->app)){Task*t=w->task;if(t!=cur&&t->app)task_kill(t);return;}w->closing=1;post(w,(Event){EV_CLOSE});}
static void mouse(int x,int y,int b){
    static int ob,ox,oy;int moved=x!=ox||y!=oy,dn=b&~ob,up=ob&~b;ob=b;ox=x;oy=y;
    if(drag){if(b&1){drag->x=MIN(MAX(x-dx0,40-drag->w),sw-40);drag->y=MIN(MAX(y-dy0,TITLE),sh-BAR-4);dirty=1;return;}drag=0;}
    if(menu){dirty|=moved;if(dn&1){int my=sh-BAR-MH-4,i=(y-my-6)/30;int in=x>=6&&x<6+MW&&y>=my+6&&i<LEN(mitems);menu=0;dirty=1;if(in){if(i==0)task_new("About",about,0,1);if(i==1){Win*w=top();if(w&&w->task->app)task_kill(w->task);}if(i==2)reboot();if(i==3)poweroff();}return;}return;}
    if(dn&1&&y>=sh-BAR){if(x<84){menu=1;dirty=1;return;}int k=(x-92)/156,q=0;for(int i=1;i<32;i++)for(Win*w=zlist;w;w=w->next)if(w->task->id==i&&q++==k){raise(w);return;}return;}
    Win*w=0;for(Win*p=zlist;p;p=p->next)if(!p->hidden&&x>=p->x&&x<p->x+p->w&&y>=p->y-TITLE&&y<p->y+p->h)w=p;
    if(grab)w=grab;
    if(dn&&w&&!grab){if(w!=top())raise(w);if(y<w->y){if(x>=w->x+w->w-32)ask_close(w);else{drag=w;dx0=x-w->x;dy0=y-w->y;}return;}grab=w;}
    if(dn&1&&!w){int i;File*f=icon_at(x,y,&i);if(f&&i==icon_sel&&ticks-icon_t<600){launch(f);icon_t=0;}else icon_t=ticks;icon_sel=i;dirty=1;return;}
    if(!w||(y<w->y&&!grab))return;
    if(dn)post(w,(Event){EV_DOWN,x-w->x,y-w->y,dn&1?1:2,0});if(up)post(w,(Event){EV_UP,x-w->x,y-w->y,up&1?1:2,0});
    if(moved&&!dn&&!up)post(w,(Event){EV_MOVE,x-w->x,y-w->y,b,0});
    if(!b)grab=0;}
extern void reap(void);
void wm_init(u32*f,int pitch,int w,int h,int bpp){fb24=bpp==24;fb=f;fbp=pitch;sw=w;sh=h;back=kmalloc(w*h*4);wall=kmalloc(w*h*4);g_init(&S,back,w,h);mkwall();mouse_x=w/2;mouse_y=h/2;}
void wm_task(void*a){(void)a;i64 min=0;for(;;){
    reap();while(it!=ih){In e=inq[it];it=(it+1)%256;if(e.type==1)mouse(e.a,e.b,e.c);else if(e.type==3){Win*w=top();if(w)post(w,(Event){EV_WHEEL,mouse_x-w->x,mouse_y-w->y,e.a,0});}else key(e.a,e.b,e.c);}
    i64 m=unix_time()/60;if(m!=min){min=m;dirty=1;}
    if(dirty){int full=dirty==1;S.cx0=full?0:MAX(rx0,0);S.cy0=full?0:MAX(ry0,0);S.cx1=full?sw:MIN(rx1,sw);S.cy1=full?sh:MIN(ry1,sh);dirty=0;rx0=ry0=1<<30;rx1=ry1=0;compose();if(px>=0)blit_rect(px,py,12,18);blit_rect(S.cx0,S.cy0,S.cx1-S.cx0,S.cy1-S.cy0);px=-1;}
    if(px!=mouse_x||py!=mouse_y)cursor();
    u64 next=ticks+12;while(ticks<next)wait_until(next);if(it==ih&&!dirty)wait_until(ticks+400);}}

// ---- shared widgets
void button_draw(Surf*s,int x,int y,int w,int h,const char*t,int st){ // st: 1 pressed, 2 primary, 4 disabled
    u32 bg=st&2?(st&1?0x1F4E84:0x2F6FB7):(st&1?0xC3CCD4:0xE2E6E9),ink=st&4?0x9AA3AF:st&2?0xFFFFFF:INK;g_round(s,x,y,w,h,5,st&2?bg:0xA4AEB8);if(!(st&2))g_round(s,x+1,y+1,w-2,h-2,4,bg);
    g_text(s,x+(w-g_textw(t,F_UI,-1))/2,y+(h-17)/2,t,ink,F_UI);}
int msgbox(const char*title,const char*text,int kind){
    int w=380,tl=g_wrap(0,0,0,w-48,text,0,F_UI,0),h=MIN(tl,560)+84;Win*m=win_create(title,w,h,0xB5533C);
    const char*l[]={kind==4?"Yes":"OK",kind==4?"No":"Cancel"};int n=kind?2:1,pr=-1,r=-1;Event e;
    for(;;){g_fill(&m->s,0,0,w,h,PAPER);g_wrap(&m->s,24,20,w-48,text,INK,F_UI,0);for(int i=0;i<n;i++)button_draw(&m->s,w-24-(n-i)*98+8,h-48,90,30,l[i],(i==0?2:0)|(pr==i));win_dirty(m);
        if(r>=0)break;win_wait(m,&e,~0ull);int hit=-1;for(int i=0;i<n;i++){int bx=w-24-(n-i)*98+8;if(e.x>=bx&&e.x<bx+90&&e.y>=h-48&&e.y<h-18)hit=i;}
        if(e.type==EV_DOWN)pr=hit;if(e.type==EV_UP){if(hit>=0&&hit==pr)r=hit;pr=-1;}if(e.type==EV_CLOSE)r=n-1;if(e.type==EV_KEY&&e.ch=='\r')r=0;if(e.type==EV_KEY&&e.ch==27)r=n-1;}
    win_close(m);return r==0;}

// ---- console windows
#define CC 80
#define CR 25
struct Con{int x,y,fg,bg,esc,np,par[8];};
static const u32 pal[16]={0x12181F,0x3465A4,0x4E9A06,0x06989A,0xCC3333,0x9A5FA8,0xC4A000,0xD3D7CF,0x555753,0x729FCF,0x8AE234,0x34E2E2,0xEF5350,0xCE93D8,0xFCE94F,0xFFFFFF};
static void con_cursor(Win*w,int on){Con*c=w->con;g_fill(&w->s,6+c->x*8,6+c->y*17+14,8,2,on?0xD3D7CF:pal[c->bg]);}
Win*con_get(void){if(!cur->con){Win*w=win_create(cur->name,CC*8+12,CR*17+12,cur->os_kind==2?0x9AA3AF:cur->os_kind==1?0x2F6FB7:0xB08A3C);w->con=kzalloc(sizeof(Con));w->con->fg=7;g_fill(&w->s,0,0,w->w,w->h,pal[0]);cur->con=w;}return cur->con;}
void con_clear(void){Win*w=con_get();g_fill(&w->s,0,0,w->w,w->h,pal[w->con->bg]);w->con->x=w->con->y=0;win_dirty(w);}
void con_goto(int x,int y){Con*c=con_get()->con;con_cursor(cur->con,0);c->x=MIN(MAX(x,0),CC-1);c->y=MIN(MAX(y,0),CR-1);}
void con_color(int a){Con*c=con_get()->con;c->fg=a&15;c->bg=a>>4&15;}
void con_size(int*w,int*h){*w=CC;*h=CR;}
static void nl(Win*w){Con*c=w->con;c->x=0;if(++c->y>=CR){c->y=CR-1;memmove(w->buf+6*w->w,w->buf+(6+17)*w->w,w->w*17*(CR-1)*4);g_fill(&w->s,0,6+17*(CR-1),w->w,17,pal[c->bg]);}}
static void sgr(Con*c){static const u8 m[]={0,4,2,6,1,5,3,7};for(int i=0;i<=c->np&&i<8;i++){int p=c->par[i];if(!p){c->fg=7;c->bg=0;}else if(p==1)c->fg|=8;else if(p>=30&&p<38)c->fg=m[p-30]|(c->fg&8);else if(p>=40&&p<48)c->bg=m[p-40];else if(p>=90&&p<98)c->fg=m[p-90]|8;else if(p==39)c->fg=7;else if(p==49)c->bg=0;}}
void con_write(const char*s,int n){Win*w=con_get();Con*c=w->con;const char*e=s+n;con_cursor(w,0);
    while(s<e){int ch;if((u8)*s>=0xC0&&s+1<e)ch=utf8_dec(&s);else ch=(u8)*s++;
        if(c->esc==1){c->esc=ch=='['?2:0;c->np=0;memset(c->par,0,sizeof c->par);continue;}
        if(c->esc==2){if(ch>='0'&&ch<='9'){if(c->np<8)c->par[c->np]=c->par[c->np]*10+ch-'0';}else if(ch==';')c->np++;else if(ch!='?'){c->esc=0;int p=c->par[0],q=MAX(p,1);
            if(ch=='m')sgr(c);if(ch=='J'){g_fill(&w->s,0,0,w->w,w->h,pal[c->bg]);if(p==2)c->x=c->y=0;}if(ch=='K')g_fill(&w->s,6+c->x*8,6+c->y*17,(CC-c->x)*8,17,pal[c->bg]);
            if(ch=='H'||ch=='f'){c->y=MIN(q,CR)-1;c->x=MIN(MAX(c->par[1],1),CC)-1;}if(ch=='A')c->y=MAX(0,c->y-q);if(ch=='B')c->y=MIN(CR-1,c->y+q);if(ch=='C')c->x=MIN(CC-1,c->x+q);if(ch=='D')c->x=MAX(0,c->x-q);}continue;}
        if(ch==27){c->esc=1;continue;}if(ch=='\n'){nl(w);continue;}if(ch=='\r'){c->x=0;continue;}if(ch=='\b'){if(c->x)c->x--;continue;}if(ch=='\t'){c->x=(c->x+8)&~7;if(c->x>=CC)nl(w);continue;}if(ch<32)continue;
        if(c->x>=CC)nl(w);g_fill(&w->s,6+c->x*8,6+c->y*17,8,17,pal[c->bg]);g_char(&w->s,6+c->x*8,6+c->y*17,ch,pal[c->fg],F_MONO);c->x++;}
    if(c->x<CC)con_cursor(w,1);for(const char*p=e-n;p<e;p++)klog("%c",*p);win_dirty(w);}
int con_getch(int block){Win*w=con_get();Event e;for(;;){if(!block){if(!win_poll(w,&e))return -1;}else win_wait(w,&e,~0ull);if(e.type==EV_KEY){if(e.ch==3)task_exit();if(e.ch)return e.ch;if(e.vk>=0x21&&e.vk<=0x2E)return 0x100|e.vk;}}}
int con_readline(char*b,int cap){int n=0;for(;;){int c=con_getch(1);if(c=='\r'){con_write("\n",1);if(n<cap)b[n++]='\n';return n;}if(c==26||c==4){return n;}if(c=='\b'){if(n){n--;con_write("\b \b",3);}continue;}if(c>=32&&c<256&&n<cap-1){char x=c;b[n++]=x;con_write(&x,1);}}}
void con_finish(int code){Win*w=con_get();char b[100];int n=ksnprintf(b,100,"%s\x1b[90m[Finished with exit code %d. Close this window.]\x1b[0m",w->con->x?"\n":"",code);con_write(b,n);for(;;)con_getch(1);}
static void view_text(void*a){File*f=a;con_get();con_write((char*)f->data,MIN(f->size,20000));for(;;)con_getch(1);}
void launch(File*f){char n[48];strlcpy(n,f->name,48);
    void(*fn)(void*)=view_text;if(f->size>64&&!memcmp(f->data,"MZ",2))fn=run_exe;else if(f->size>64&&!memcmp(f->data,"PK\3\4",4))fn=run_apk;
    else if(f->size>512&&!memcmp(f->data+f->size-512,"koly",4))fn=open_dmg;else if(kind_of(f)==K_DMG)fn=open_dmg;
    if(kind_of(f)==K_WEB){int home=!stricmp(f->name,"Browser.web");task_new("Browser",run_browser,home?0:f,1);return;}
    task_new(n,fn,f,1);}
