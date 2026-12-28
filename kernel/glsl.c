// TriOS's own compiler for OpenGL ES shaders (GLSL ES 1.00): preprocessor, parser, and code for TriOS's shader interpreter.
// User functions are expanded where they are called (GLSL ES has no recursion). Integers are kept as floats.
#include "glsl.h"
enum{O_MOV,O_ADD,O_SUB,O_MUL,O_DIV,O_MOD,O_MIN,O_MAX,O_POW,O_ATAN2,O_STEP,O_LT,O_LE,O_GT,O_GE,O_EQ,O_NE,O_AND,O_OR,O_XOR,
 O_NEG,O_ABS,O_SIGN,O_FLOOR,O_CEIL,O_FRACT,O_SQRT,O_RSQ,O_EXP,O_LOG,O_EXP2,O_LOG2,O_SIN,O_COS,O_TAN,O_ASIN,O_ACOS,O_ATAN,O_NOT,O_TRUNC,O_RCP,O_RADIANS,O_DEGREES,
 O_MIX,O_CLAMP,O_SSTEP,O_MAD,O_SEL,O_DOT,O_LEN,O_NORM,O_CROSS,O_TEX,O_TEXCUBE,O_TEXPROJ,O_JMP,O_JZ,O_DISCARD,O_END,O_LDI,O_STI,O_ALLEQ,O_ANYNE,O_ANY,O_ALL,O_DIST,O_REFLECT,O_ZERO};
#define SWZ(a,b,c,d) ((a)|((b)<<2)|((c)<<4)|((d)<<6))
#define XYZW SWZ(0,1,2,3)
#define XXXX 0
// ---------------- preprocessor ----------------
typedef struct{char name[64];char*val;}Mac;
typedef struct{Mac m[128];int n;char*out;int on,cap;char err[200];}Pp;
static void pout(Pp*p,const char*s,int n){if(p->on+n+2>p->cap){p->cap=(p->on+n+2)*2;char*o=kmalloc(p->cap);if(p->out)memcpy(o,p->out,p->on);kfree(p->out);p->out=o;}memcpy(p->out+p->on,s,n);p->on+=n;p->out[p->on]=0;}
static int idch(int c){return (c>='a'&&c<='z')||(c>='A'&&c<='Z')||c=='_'||(c>='0'&&c<='9');}
static Mac*mfind(Pp*p,const char*s,int n){for(int i=0;i<p->n;i++)if((int)strlen(p->m[i].name)==n&&!strncmp(p->m[i].name,s,n))return &p->m[i];return 0;}
static void expand(Pp*p,const char*s,int n,int depth){const char*e=s+n;while(s<e){if(idch(*s)&&!(*s>='0'&&*s<='9')){const char*b=s;while(s<e&&idch(*s))s++;Mac*m=mfind(p,b,s-b);if(m&&depth<8)expand(p,m->val,strlen(m->val),depth+1);else pout(p,b,s-b);}else if(*s>='0'&&*s<='9'){const char*b=s;while(s<e&&(idch(*s)||*s=='.'))s++;pout(p,b,s-b);}else{pout(p,s,1);s++;}}}
// #if expressions: numbers, defined(X), ! && || == != < > <= >= ( )
static const char*ps_;static Pp*pp_;
static void skipws(void){while(*ps_==' '||*ps_=='\t')ps_++;}
static long pexpr(int prec);
static long pprim(void){skipws();if(*ps_=='('){ps_++;long v=pexpr(0);skipws();if(*ps_==')')ps_++;return v;}if(*ps_=='!'){ps_++;return !pprim();}if(*ps_=='-'){ps_++;return -pprim();}
    if(*ps_>='0'&&*ps_<='9'){long v=0;while(*ps_>='0'&&*ps_<='9')v=v*10+*ps_++-'0';return v;}if(idch(*ps_)){const char*b=ps_;while(idch(*ps_))ps_++;int n=ps_-b;if(n==7&&!strncmp(b,"defined",7)){skipws();int par=*ps_=='(';if(par)ps_++;skipws();const char*c=ps_;while(idch(*ps_))ps_++;Mac*m=mfind(pp_,c,ps_-c);skipws();if(par&&*ps_==')')ps_++;return m!=0;}
        Mac*m=mfind(pp_,b,n);if(m){const char*k=ps_;ps_=m->val;long v=pexpr(0);ps_=k;return v;}return 0;}return 0;}
static long pexpr(int prec){long a=pprim();for(;;){skipws();int p;const char*o=ps_;int l=2;if(!strncmp(o,"||",2))p=1;else if(!strncmp(o,"&&",2))p=2;else if(!strncmp(o,"==",2)||!strncmp(o,"!=",2))p=3;else if(!strncmp(o,"<=",2)||!strncmp(o,">=",2))p=4;else if(*o=='<'||*o=='>'){p=4;l=1;}else if(*o=='+'||*o=='-'){p=5;l=1;}else if(*o=='*'||*o=='/'){p=6;l=1;}else return a;if(p<=prec)return a;ps_+=l;long b=pexpr(p);
        if(l==2){if(o[0]=='|')a=a||b;else if(o[0]=='&')a=a&&b;else if(o[0]=='=')a=a==b;else if(o[0]=='!')a=a!=b;else if(o[0]=='<')a=a<=b;else a=a>=b;}else if(*o=='<')a=a<b;else if(*o=='>')a=a>b;else if(*o=='+')a+=b;else if(*o=='-')a-=b;else if(*o=='*')a*=b;else a=b?a/b:0;}}
static char*preprocess(const char*src,int stage,char*err){Pp*p=kzalloc(sizeof(Pp));pp_=p;strlcpy(p->m[p->n].name,"GL_ES",64);p->m[p->n++].val="1";strlcpy(p->m[p->n].name,"__VERSION__",64);p->m[p->n++].val="100";strlcpy(p->m[p->n].name,"GL_FRAGMENT_PRECISION_HIGH",64);p->m[p->n++].val="1";(void)stage;
    int act[64],taken[64],lv=0;act[0]=1;taken[0]=1;const char*s=src;
    // comments first
    char*c=kmalloc(strlen(src)+2);int k=0;for(const char*q=src;*q;){if(q[0]=='/'&&q[1]=='/'){while(*q&&*q!='\n')q++;}else if(q[0]=='/'&&q[1]=='*'){q+=2;while(*q&&!(q[0]=='*'&&q[1]=='/')){if(*q=='\n')c[k++]='\n';q++;}if(*q)q+=2;c[k++]=' ';}else if(q[0]=='\\'&&q[1]=='\n')q+=2;else c[k++]=*q++;}c[k]=0;s=c;
    while(*s){const char*e=s;while(*e&&*e!='\n')e++;const char*t=s;while(t<e&&(*t==' '||*t=='\t'))t++;int on=act[lv];
        if(*t=='#'){t++;while(t<e&&(*t==' '||*t=='\t'))t++;const char*d=t;while(t<e&&idch(*t))t++;int dl=t-d;while(t<e&&(*t==' '||*t=='\t'))t++;char line[512];int ll=e-t<511?e-t:511;memcpy(line,t,ll);line[ll]=0;
            if(dl==5&&!strncmp(d,"ifdef",5)){const char*b=line;int n=0;while(idch(b[n]))n++;int v=mfind(p,b,n)!=0;lv++;act[lv]=on&&v;taken[lv]=v;}
            else if(dl==6&&!strncmp(d,"ifndef",6)){const char*b=line;int n=0;while(idch(b[n]))n++;int v=mfind(p,b,n)==0;lv++;act[lv]=on&&v;taken[lv]=v;}
            else if(dl==2&&!strncmp(d,"if",2)){ps_=line;int v=pexpr(0)!=0;lv++;act[lv]=on&&v;taken[lv]=v;}
            else if(dl==4&&!strncmp(d,"elif",4)){ps_=line;int v=!taken[lv]&&pexpr(0)!=0;act[lv]=act[lv-1]&&v;if(v)taken[lv]=1;}
            else if(dl==4&&!strncmp(d,"else",4)){act[lv]=act[lv-1]&&!taken[lv];taken[lv]=1;}
            else if(dl==5&&!strncmp(d,"endif",5)){if(lv>0)lv--;}
            else if(on&&dl==6&&!strncmp(d,"define",6)){const char*b=line;int n=0;while(idch(b[n]))n++;if(p->n<128&&n<64){Mac*m=mfind(p,b,n);if(!m){m=&p->m[p->n++];memcpy(m->name,b,n);m->name[n]=0;}const char*v=b+n;if(*v=='('){while(*v&&*v!=')')v++;if(*v)v++;}while(*v==' '||*v=='\t')v++;m->val=kmalloc(strlen(v)+1);memcpy(m->val,v,strlen(v)+1);}}
            else if(on&&dl==5&&!strncmp(d,"undef",5)){int n=0;while(idch(line[n]))n++;Mac*m=mfind(p,line,n);if(m)m->name[0]=0;}
            else if(on&&dl==5&&!strncmp(d,"error",5)){ksnprintf(err,200,"#error %s",line);}
            pout(p,"\n",1);}
        else{if(on)expand(p,s,e-s,0);pout(p,"\n",1);}
        s=*e?e+1:e;}
    char*o=p->out?p->out:kzalloc(1);kfree(c);kfree(p);return o;}
// ---------------- lexer ----------------
enum{K_END,K_ID,K_NUM,K_INT,K_OP};
typedef struct{int k;char s[64];double v;int line;}Tok;
typedef struct{Tok*t;int n,p;char*err;int line;}Lx;
static int lex(const char*s,Lx*x){int cap=1024;x->t=kmalloc(cap*sizeof(Tok));x->n=0;int line=1;static const char*ops[]={"<<=",">>=","++","--","+=","-=","*=","/=","==","!=","<=",">=","&&","||","^^","<<",">>",0};
    while(*s){if(*s=='\n'){line++;s++;continue;}if(*s<=' '){s++;continue;}if(x->n+2>=cap){cap*=2;Tok*n=kmalloc(cap*sizeof(Tok));memcpy(n,x->t,x->n*sizeof(Tok));kfree(x->t);x->t=n;}Tok*t=&x->t[x->n++];memset(t,0,sizeof*t);t->line=line;
        if(idch(*s)&&!(*s>='0'&&*s<='9')){int n=0;while(idch(*s)){if(n<63)t->s[n++]=*s;s++;}t->k=K_ID;continue;}
        if((*s>='0'&&*s<='9')||(*s=='.'&&s[1]>='0'&&s[1]<='9')){const char*b=s;int fl=0;if(s[0]=='0'&&(s[1]|32)=='x'){s+=2;long v=0;while(idch(*s)){int d=*s>='a'?*s-'a'+10:*s>='A'?*s-'A'+10:*s-'0';v=v*16+d;s++;}t->k=K_INT;t->v=v;continue;}
            double v=0;while(*s>='0'&&*s<='9')v=v*10+(*s++-'0');if(*s=='.'){fl=1;s++;double f=0.1;while(*s>='0'&&*s<='9'){v+=(*s++-'0')*f;f/=10;}}if((*s|32)=='e'){fl=1;s++;int sg=1;if(*s=='-'){sg=-1;s++;}else if(*s=='+')s++;int e=0;while(*s>='0'&&*s<='9')e=e*10+(*s++-'0');while(e--)v=sg>0?v*10:v/10;}if((*s|32)=='f')s++;
            (void)b;t->k=fl?K_NUM:K_INT;t->v=v;continue;}
        t->k=K_OP;int done=0;for(int i=0;ops[i];i++){int l=strlen(ops[i]);if(!strncmp(s,ops[i],l)){memcpy(t->s,s,l);s+=l;done=1;break;}}if(!done){t->s[0]=*s++;}}
    x->t[x->n].k=K_END;x->t[x->n].line=line;return 1;}
// ---------------- syntax tree ----------------
enum{N_NUM,N_ID,N_BIN,N_UN,N_POST,N_ASSIGN,N_CALL,N_FIELD,N_INDEX,N_COND,N_SEQ,
 S_DECL,S_EXPR,S_IF,S_FOR,S_WHILE,S_DO,S_BREAK,S_CONT,S_RET,S_DISCARD,S_BLOCK,S_NOP};
typedef struct Node{int k;char op[4];char name[64];double v;int isint;Ty ty;struct Node*a,*b,*c,*d,*next;int line,qual,loc;}Node;
typedef struct Fn{char name[64];Ty ret;Ty pt[16];int pq[16];char pn[16][64];int np;Node*body;struct Fn*next;}Fn;
typedef struct{Lx x;Fn*fns;Node*globals;Node**gtail;char*err;int failed;void*arena;int layout,stage;}Ps;
static Node*nn(Ps*p,int k){Node*n=kzalloc(sizeof(Node));n->k=k;n->line=p->x.t[p->x.p].line;return n;}
static Tok*ctok(Ps*p){return &p->x.t[p->x.p];}
static int isop(Ps*p,const char*o){Tok*t=ctok(p);return t->k==K_OP&&!strcmp(t->s,o);}
static int isid(Ps*p,const char*o){Tok*t=ctok(p);return t->k==K_ID&&!strcmp(t->s,o);}
static void fail(Ps*p,const char*m){if(!p->failed){p->failed=1;ksnprintf(p->err,400,"ERROR: 0:%d: %s near '%s'",ctok(p)->line,m,ctok(p)->s);}}
static int acc(Ps*p,const char*o){if(isop(p,o)){p->x.p++;return 1;}return 0;}
static void expect(Ps*p,const char*o){if(!acc(p,o)){char m[40];ksnprintf(m,40,"expected '%s'",o);fail(p,m);}}
static int typeof_(const char*s,Ty*t){static const struct{const char*n;u8 t,n2,c;}T[]={{"void",T_VOID,0,1},{"float",T_FLOAT,1,1},{"int",T_INT,1,1},{"bool",T_BOOL,1,1},{"vec2",T_FLOAT,2,1},{"vec3",T_FLOAT,3,1},{"vec4",T_FLOAT,4,1},{"ivec2",T_INT,2,1},{"ivec3",T_INT,3,1},{"ivec4",T_INT,4,1},{"bvec2",T_BOOL,2,1},{"bvec3",T_BOOL,3,1},{"bvec4",T_BOOL,4,1},{"mat2",T_FLOAT,2,2},{"mat3",T_FLOAT,3,3},{"mat4",T_FLOAT,4,4},{"sampler2D",T_S2D,1,1},{"samplerCube",T_SCUBE,1,1},{"samplerExternalOES",T_S2D,1,1},{0,0,0,0}};
    for(int i=0;T[i].n;i++)if(!strcmp(T[i].n,s)){t->t=T[i].t;t->n=T[i].n2;t->cols=T[i].c;t->arr=0;return 1;}return 0;}
static int isprec(const char*s){return !strcmp(s,"lowp")||!strcmp(s,"mediump")||!strcmp(s,"highp");}
static Node*expr(Ps*p);static Node*assign(Ps*p);
static Node*primary(Ps*p){Tok*t=ctok(p);
    if(t->k==K_NUM||t->k==K_INT){Node*n=nn(p,N_NUM);n->v=t->v;n->isint=t->k==K_INT;p->x.p++;return n;}
    if(t->k==K_ID&&(!strcmp(t->s,"true")||!strcmp(t->s,"false"))){Node*n=nn(p,N_NUM);n->v=t->s[0]=='t';n->isint=2;p->x.p++;return n;}
    if(t->k==K_ID){Node*n;Ty ty;if(typeof_(t->s,&ty)){n=nn(p,N_CALL);strlcpy(n->name,t->s,64);p->x.p++;}else{n=nn(p,N_ID);strlcpy(n->name,t->s,64);p->x.p++;}
        if(isop(p,"(")){n->k=N_CALL;p->x.p++;Node**tl=&n->a;if(!isop(p,")")){if(isid(p,"void")&&p->x.t[p->x.p+1].k==K_OP&&!strcmp(p->x.t[p->x.p+1].s,")"))p->x.p++;else do{*tl=assign(p);tl=&(*tl)->next;}while(acc(p,","));}expect(p,")");}return n;}
    if(acc(p,"(")){Node*n=expr(p);expect(p,")");return n;}fail(p,"syntax error");p->x.p++;return nn(p,N_NUM);}
static Node*postfix(Ps*p){Node*n=primary(p);for(;;){if(acc(p,".")){Node*f=nn(p,N_FIELD);f->a=n;strlcpy(f->name,ctok(p)->s,64);p->x.p++;n=f;}else if(acc(p,"[")){Node*f=nn(p,N_INDEX);f->a=n;f->b=expr(p);expect(p,"]");n=f;}else if(isop(p,"++")||isop(p,"--")){Node*f=nn(p,N_POST);strlcpy(f->op,ctok(p)->s,4);p->x.p++;f->a=n;n=f;}else return n;}}
static Node*unary(Ps*p){if(isop(p,"-")||isop(p,"+")||isop(p,"!")||isop(p,"++")||isop(p,"--")||isop(p,"~")){Node*n=nn(p,N_UN);strlcpy(n->op,ctok(p)->s,4);p->x.p++;n->a=unary(p);return n;}return postfix(p);}
static int prec(Ps*p){Tok*t=ctok(p);if(t->k!=K_OP)return 0;const char*s=t->s;if(!strcmp(s,"||"))return 1;if(!strcmp(s,"^^"))return 2;if(!strcmp(s,"&&"))return 3;if(!strcmp(s,"==")||!strcmp(s,"!="))return 6;if(!strcmp(s,"<")||!strcmp(s,">")||!strcmp(s,"<=")||!strcmp(s,">="))return 7;if(!strcmp(s,"+")||!strcmp(s,"-"))return 9;if(!strcmp(s,"*")||!strcmp(s,"/")||!strcmp(s,"%"))return 10;return 0;}
static Node*binary(Ps*p,int mp){Node*a=unary(p);for(;;){int pr=prec(p);if(!pr||pr<=mp)return a;Node*n=nn(p,N_BIN);strlcpy(n->op,ctok(p)->s,4);p->x.p++;n->a=a;n->b=binary(p,pr);a=n;}}
static Node*cond(Ps*p){Node*c=binary(p,0);if(acc(p,"?")){Node*n=nn(p,N_COND);n->a=c;n->b=expr(p);expect(p,":");n->c=assign(p);return n;}return c;}
static Node*assign(Ps*p){Node*a=cond(p);Tok*t=ctok(p);if(t->k==K_OP&&(!strcmp(t->s,"=")||!strcmp(t->s,"+=")||!strcmp(t->s,"-=")||!strcmp(t->s,"*=")||!strcmp(t->s,"/="))){Node*n=nn(p,N_ASSIGN);strlcpy(n->op,t->s,4);p->x.p++;n->a=a;n->b=assign(p);return n;}return a;}
static Node*expr(Ps*p){Node*a=assign(p);while(acc(p,",")){Node*n=nn(p,N_SEQ);n->a=a;n->b=assign(p);a=n;}return a;}
static int qualifiers(Ps*p,int*q){int any=0;for(;;){Tok*t=ctok(p);if(t->k!=K_ID)break;if(!strcmp(t->s,"const")){*q|=1;}else if(!strcmp(t->s,"attribute")){*q|=2;}else if(!strcmp(t->s,"uniform")){*q|=4;}else if(!strcmp(t->s,"varying")){*q|=8;}else if(!strcmp(t->s,"in")){*q|=16;}else if(!strcmp(t->s,"out")){*q|=32;}else if(!strcmp(t->s,"inout")){*q|=48;}else if(!strcmp(t->s,"layout")&&p->x.t[p->x.p+1].k==K_OP&&!strcmp(p->x.t[p->x.p+1].s,"(")){p->x.p+=2;while(ctok(p)->k!=K_END&&!isop(p,")")){if(isid(p,"location")&&p->x.t[p->x.p+1].k==K_OP&&!strcmp(p->x.t[p->x.p+1].s,"=")){p->x.p+=2;p->layout=(int)ctok(p)->v;}p->x.p++;}p->x.p++;any=1;continue;}else if(!strcmp(t->s,"invariant")||isprec(t->s)||!strcmp(t->s,"flat")||!strcmp(t->s,"smooth")||!strcmp(t->s,"centroid")){}else break;p->x.p++;any=1;}return any;}
static int istype(Ps*p){Ty t;return ctok(p)->k==K_ID&&typeof_(ctok(p)->s,&t);}
static int constint(Node*n){if(n->k==N_NUM)return (int)n->v;if(n->k==N_BIN&&n->a&&n->b){int a=constint(n->a),b=constint(n->b);switch(n->op[0]){case '+':return a+b;case '-':return a-b;case '*':return a*b;case '/':return b?a/b:0;}}return 0;}
static Node*decl(Ps*p,int q){Node*d=nn(p,S_DECL);d->qual=q;Ty ty;typeof_(ctok(p)->s,&ty);p->x.p++;d->ty=ty;Node**tl=&d->a;do{Node*v=nn(p,N_ID);strlcpy(v->name,ctok(p)->s,64);p->x.p++;v->ty=ty;if(acc(p,"[")){v->ty.arr=isop(p,"]")?1:constint(expr(p));expect(p,"]");}if(acc(p,"="))v->a=assign(p);*tl=v;tl=&v->next;}while(acc(p,","));return d;}
static Node*stmt(Ps*p);
static Node*block(Ps*p){Node*b=nn(p,S_BLOCK);Node**tl=&b->a;while(!isop(p,"}")&&ctok(p)->k!=K_END&&!p->failed){Node*s=stmt(p);*tl=s;tl=&s->next;}expect(p,"}");return b;}
static Node*stmt(Ps*p){if(acc(p,"{"))return block(p);if(acc(p,";"))return nn(p,S_NOP);
    if(isid(p,"if")){p->x.p++;Node*n=nn(p,S_IF);expect(p,"(");n->a=expr(p);expect(p,")");n->b=stmt(p);if(isid(p,"else")){p->x.p++;n->c=stmt(p);}return n;}
    if(isid(p,"for")){p->x.p++;Node*n=nn(p,S_FOR);expect(p,"(");if(!acc(p,";")){int q=0;qualifiers(p,&q);if(istype(p))n->a=decl(p,q);else{n->a=nn(p,S_EXPR);n->a->a=expr(p);}expect(p,";");}if(!isop(p,";"))n->b=expr(p);expect(p,";");if(!isop(p,")"))n->c=expr(p);expect(p,")");n->d=stmt(p);return n;}
    if(isid(p,"while")){p->x.p++;Node*n=nn(p,S_WHILE);expect(p,"(");n->a=expr(p);expect(p,")");n->b=stmt(p);return n;}
    if(isid(p,"do")){p->x.p++;Node*n=nn(p,S_DO);n->b=stmt(p);if(isid(p,"while"))p->x.p++;expect(p,"(");n->a=expr(p);expect(p,")");expect(p,";");return n;}
    if(isid(p,"break")){p->x.p++;expect(p,";");return nn(p,S_BREAK);}if(isid(p,"continue")){p->x.p++;expect(p,";");return nn(p,S_CONT);}if(isid(p,"discard")){p->x.p++;expect(p,";");return nn(p,S_DISCARD);}
    if(isid(p,"return")){p->x.p++;Node*n=nn(p,S_RET);if(!isop(p,";"))n->a=expr(p);expect(p,";");return n;}
    int q=0;int save=p->x.p;qualifiers(p,&q);if(istype(p)&&p->x.t[p->x.p+1].k==K_ID){Node*d=decl(p,q);expect(p,";");return d;}p->x.p=save;
    Node*n=nn(p,S_EXPR);n->a=expr(p);expect(p,";");return n;}
static void unit(Ps*p){while(ctok(p)->k!=K_END&&!p->failed){if(isid(p,"precision")){while(!isop(p,";")&&ctok(p)->k!=K_END)p->x.p++;expect(p,";");continue;}if(acc(p,";"))continue;
    if(isid(p,"struct")){fail(p,"structures are not supported by TriOS yet");return;}
    int q=0;p->layout=-1;qualifiers(p,&q);if(q&48){int io=q&48;q&=~48;q|=io==16?(p->stage==0?2:8):(p->stage==0?8:64);}if(!istype(p)){fail(p,"expected a type");return;}
    if(p->x.t[p->x.p+1].k==K_ID&&p->x.t[p->x.p+2].k==K_OP&&!strcmp(p->x.t[p->x.p+2].s,"(")){Fn*f=kzalloc(sizeof(Fn));typeof_(ctok(p)->s,&f->ret);p->x.p++;strlcpy(f->name,ctok(p)->s,64);p->x.p++;expect(p,"(");
        if(isid(p,"void")&&p->x.t[p->x.p+1].k==K_OP&&!strcmp(p->x.t[p->x.p+1].s,")"))p->x.p++;
        while(!isop(p,")")&&!p->failed){int pq=0;qualifiers(p,&pq);if(!istype(p)){fail(p,"expected a parameter type");return;}typeof_(ctok(p)->s,&f->pt[f->np]);p->x.p++;qualifiers(p,&pq);if(ctok(p)->k==K_ID){strlcpy(f->pn[f->np],ctok(p)->s,64);p->x.p++;}if(acc(p,"[")){f->pt[f->np].arr=constint(expr(p));expect(p,"]");}f->pq[f->np]=pq;if(f->np<15)f->np++;acc(p,",");}
        expect(p,")");if(acc(p,";")){kfree(f);continue;}expect(p,"{");f->body=block(p);f->next=p->fns;p->fns=f;continue;}
    Node*d=decl(p,q);d->loc=p->layout;expect(p,";");*p->gtail=d;p->gtail=&d->next;}}
// ---------------- code generation ----------------
typedef struct{Ty ty;int reg;u8 swz;int lv;int dyn;u8 dswz;}Val;  // a value: register and swizzle; dyn >= 0: an array element picked by a register at run time
typedef struct Sym{char name[64];Ty ty;int reg;struct Sym*next;int scope;}Sym;
typedef struct{Ps*p;Shader*s;Ins*code;int n,cap;int regtop,maxreg;Sym*syms;int scope;float cst[256][4];int ncst;int brk[32][64],nbrk[32],cnt[32][64],ncnt[32],loop;int ret[16][64],nret[16],retreg[16],fdepth;int nuni_regs;}Cg;
static int vsize(Ty t){int e=t.cols;return t.arr?e*t.arr:e;}
static int emit(Cg*g,int op,int d,int mask,int a,u8 sa,int b,u8 sb,int c,u8 sc,int n){if(g->n+2>g->cap){g->cap=g->cap?g->cap*2:256;Ins*x=kmalloc(g->cap*sizeof(Ins));if(g->code)memcpy(x,g->code,g->n*sizeof(Ins));kfree(g->code);g->code=x;}Ins*i=&g->code[g->n];memset(i,0,sizeof*i);i->op=op;i->d=d;i->mask=mask;i->a=a;i->sa=sa;i->b=b;i->sb=sb;i->c=c;i->sc=sc;i->n=n;return g->n++;}
static int alloc(Cg*g,int n){int r=g->regtop;g->regtop+=n;if(g->regtop>g->maxreg)g->maxreg=g->regtop;return r;}
static void err(Cg*g,const char*m){if(!g->p->failed){g->p->failed=1;ksnprintf(g->p->err,400,"ERROR: %s",m);}}
static int cnst(Cg*g,float a,float b,float c,float d){for(int i=0;i<g->ncst;i++)if(g->cst[i][0]==a&&g->cst[i][1]==b&&g->cst[i][2]==c&&g->cst[i][3]==d)return 0x8000|i;if(g->ncst>=256){err(g,"too many constants");return 0x8000;}g->cst[g->ncst][0]=a;g->cst[g->ncst][1]=b;g->cst[g->ncst][2]=c;g->cst[g->ncst][3]=d;return 0x8000|g->ncst++;}
static Val vreg(Ty t,int r,u8 swz){Val v;memset(&v,0,sizeof v);v.ty=t;v.reg=r;v.swz=swz;v.dyn=-1;return v;}
static Ty TY(int t,int n,int c){Ty x={(u8)t,(u8)n,(u8)c,0};return x;}
static Val vconst(Cg*g,float x){return vreg(TY(T_FLOAT,1,1),cnst(g,x,x,x,x),XXXX);}
static u8 swsub(u8 base,int i){return (base>>(2*i))&3;}
static u8 swcomp(u8 base,u8 sel){u8 r=0;for(int i=0;i<4;i++)r|=swsub(base,swsub(sel,i))<<(2*i);return r;}
static u8 swbroad(Val v){if(v.ty.n==1)return swcomp(v.swz,XXXX);return v.swz;}
static Val sym(Cg*g,const char*n){for(Sym*s=g->syms;s;s=s->next)if(!strcmp(s->name,n))return vreg(s->ty,s->reg,XYZW);Val v=vreg(TY(T_VOID,0,0),0,0);v.lv=-1;char m[120];ksnprintf(m,120,"'%s' : undeclared identifier",n);err(g,m);return v;}
static void addsym(Cg*g,const char*n,Ty t,int r){Sym*s=kzalloc(sizeof(Sym));strlcpy(s->name,n,64);s->ty=t;s->reg=r;s->scope=g->scope;s->next=g->syms;g->syms=s;}
static void popscope(Cg*g){while(g->syms&&g->syms->scope>=g->scope){Sym*s=g->syms;g->syms=s->next;kfree(s);}g->scope--;}
// a value made concrete in a fresh register (needed for array elements picked at run time and for results)
static Val load(Cg*g,Val v){if(v.dyn<0)return v;int n=v.ty.cols;int r=alloc(g,n);for(int k=0;k<n;k++)emit(g,O_LDI,r+k,15,v.reg+k,XYZW,v.dyn,v.dswz,0,0,v.ty.cols);Val o=vreg(v.ty,r,v.swz);return o;}
static Val tmp(Cg*g,Ty t){return vreg(t,alloc(g,t.cols*(t.arr?t.arr:1)),XYZW);}
static int maskn(int n){return (1<<n)-1;}
static void store(Cg*g,Val dst,Val src){src=load(g,src);if(dst.ty.cols>1){for(int k=0;k<dst.ty.cols;k++){if(dst.dyn>=0)emit(g,O_STI,dst.reg+k,15,src.reg+k,XYZW,dst.dyn,dst.dswz,0,0,dst.ty.cols);else emit(g,O_MOV,dst.reg+k,maskn(dst.ty.n),src.reg+k,src.swz,0,0,0,0,0);}return;}
    // write through the destination swizzle: dst.xz = src  ->  mask x,z; source components 0,1 land on x,z
    int mask=0;u8 sw=0;for(int i=0;i<dst.ty.n;i++){int c=swsub(dst.swz,i);mask|=1<<c;sw|=swsub(swbroad(src),i)<<(2*c);}
    if(dst.dyn>=0){int t=alloc(g,1);emit(g,O_LDI,t,15,dst.reg,XYZW,dst.dyn,dst.dswz,0,0,1);emit(g,O_MOV,t,mask,src.reg,sw,0,0,0,0,0);emit(g,O_STI,dst.reg,15,t,XYZW,dst.dyn,dst.dswz,0,0,1);return;}
    emit(g,O_MOV,dst.reg,mask,src.reg,sw,0,0,0,0,0);}
static Val gen(Cg*g,Node*n);
static Val op2(Cg*g,int op,Val a,Val b,Ty rt){a=load(g,a);b=load(g,b);Val r=tmp(g,rt);for(int k=0;k<rt.cols;k++){int ka=a.ty.cols>1?k:0,kb=b.ty.cols>1?k:0;emit(g,op,r.reg+k,maskn(rt.n),a.reg+ka,swbroad(a),b.reg+kb,swbroad(b),0,0,0);}return r;}
static Val op1(Cg*g,int op,Val a){a=load(g,a);Val r=tmp(g,a.ty);for(int k=0;k<a.ty.cols;k++)emit(g,op,r.reg+k,maskn(a.ty.n),a.reg+k,a.ty.cols>1?XYZW:swbroad(a),0,0,0,0,0);return r;}
static Val op3(Cg*g,int op,Val a,Val b,Val c,Ty rt){a=load(g,a);b=load(g,b);c=load(g,c);Val r=tmp(g,rt);emit(g,op,r.reg,maskn(rt.n),a.reg,swbroad(a),b.reg,swbroad(b),c.reg,swbroad(c),0);return r;}
static Ty widest(Ty a,Ty b){if(a.cols>1)return a;if(b.cols>1)return b;return a.n>=b.n?a:b;}
static Val matmul(Cg*g,Val a,Val b){a=load(g,a);b=load(g,b);
    if(a.ty.cols>1&&b.ty.cols==1&&b.ty.n>1){int n=a.ty.n;Val r=tmp(g,TY(T_FLOAT,n,1));for(int k=0;k<a.ty.cols;k++){u8 s=swcomp(b.swz,(u8)(k*0x55));if(k==0)emit(g,O_MUL,r.reg,maskn(n),a.reg,XYZW,b.reg,s,0,0,0);else emit(g,O_MAD,r.reg,maskn(n),a.reg+k,XYZW,b.reg,s,r.reg,XYZW,0);}return r;}
    if(b.ty.cols>1&&a.ty.cols==1&&a.ty.n>1){int n=b.ty.cols;Val r=tmp(g,TY(T_FLOAT,n,1));for(int k=0;k<n;k++)emit(g,O_DOT,r.reg,1<<k,a.reg,a.swz,b.reg+k,XYZW,0,0,a.ty.n);return r;}
    if(a.ty.cols>1&&b.ty.cols>1){Val r=tmp(g,TY(T_FLOAT,a.ty.n,b.ty.cols));for(int j=0;j<b.ty.cols;j++)for(int k=0;k<a.ty.cols;k++){u8 s=(u8)(k*0x55);if(k==0)emit(g,O_MUL,r.reg+j,maskn(a.ty.n),a.reg,XYZW,b.reg+j,s,0,0,0);else emit(g,O_MAD,r.reg+j,maskn(a.ty.n),a.reg+k,XYZW,b.reg+j,s,r.reg+j,XYZW,0);}return r;}
    return op2(g,O_MUL,a,b,widest(a.ty,b.ty));}
static Val construct(Cg*g,Ty t,Node*args){Val r=tmp(g,t);int total=t.n*t.cols;Val av[16];int na=0;for(Node*a=args;a&&na<16;a=a->next)av[na++]=load(g,gen(g,a));
    if(t.cols>1){if(na==1&&av[0].ty.cols==1&&av[0].ty.n==1){for(int k=0;k<t.cols;k++){emit(g,O_MOV,r.reg+k,maskn(t.n),cnst(g,0,0,0,0),XYZW,0,0,0,0,0);emit(g,O_MOV,r.reg+k,1<<k,av[0].reg,swbroad(av[0]),0,0,0,0,0);}return r;}
        if(na==1&&av[0].ty.cols>1){for(int k=0;k<t.cols;k++){emit(g,O_MOV,r.reg+k,maskn(t.n),cnst(g,k==0,k==1,k==2,k==3),XYZW,0,0,0,0,0);if(k<av[0].ty.cols)emit(g,O_MOV,r.reg+k,maskn(t.n<av[0].ty.n?t.n:av[0].ty.n),av[0].reg+k,XYZW,0,0,0,0,0);}return r;}}
    if(na==1&&av[0].ty.n==1&&av[0].ty.cols==1&&t.cols==1){int op=t.t==T_INT&&av[0].ty.t==T_FLOAT?O_TRUNC:t.t==T_BOOL&&av[0].ty.t!=T_BOOL?O_NE:O_MOV;if(op==O_NE)emit(g,O_NE,r.reg,maskn(t.n),av[0].reg,swbroad(av[0]),cnst(g,0,0,0,0),XXXX,0,0,0);else emit(g,op,r.reg,maskn(t.n),av[0].reg,swbroad(av[0]),0,0,0,0,0);return r;}
    int pos=0;for(int i=0;i<na&&pos<total;i++){Val a=av[i];int cnt=a.ty.n*a.ty.cols;for(int c=0;c<cnt&&pos<total;c++,pos++){int col=pos/t.n,row=pos%t.n;int scol=c/a.ty.n,srow=c%a.ty.n;int op=t.t==T_INT&&a.ty.t==T_FLOAT?O_TRUNC:O_MOV;emit(g,op,r.reg+col,1<<row,a.reg+scol,(u8)(swsub(a.ty.cols>1?XYZW:a.swz,srow)*0x55),0,0,0,0,0);}}
    if(t.t==T_BOOL&&pos)for(int k=0;k<t.cols;k++)emit(g,O_NE,r.reg+k,maskn(t.n),r.reg+k,XYZW,cnst(g,0,0,0,0),XXXX,0,0,0);return r;}
static Val call(Cg*g,Node*n);
static Val lvalue(Cg*g,Node*n){Val v=gen(g,n);if(!v.lv)err(g,"l-value required");return v;}
static Val gen(Cg*g,Node*n){Val z=vreg(TY(T_FLOAT,1,1),0,0);if(!n||g->p->failed)return z;
    switch(n->k){
    case N_NUM:{Val v=vconst(g,(float)n->v);if(n->isint==1)v.ty.t=T_INT;if(n->isint==2)v.ty.t=T_BOOL;return v;}
    case N_ID:{Val v=sym(g,n->name);v.lv=1;return v;}
    case N_FIELD:{Val b=gen(g,n->a);int k=strlen(n->name);if(k>4){err(g,"bad field");return z;}u8 sel=0;for(int i=0;i<k;i++){const char*s=strchr("xyzw",n->name[i]);if(!s)s=strchr("rgba",n->name[i])?strchr("rgba",n->name[i])-strchr("rgba",'r')+"xyzw":0;if(!s)s=strchr("stpq",n->name[i])?strchr("stpq",n->name[i])-strchr("stpq",'s')+"xyzw":0;if(!s){err(g,"bad swizzle");return z;}sel|=(s-"xyzw")<<(2*i);}for(int i=k;i<4;i++)sel|=swsub(sel,k-1)<<(2*i);
        Val v=b;v.swz=swcomp(b.ty.n==1?XXXX:b.swz,sel);v.ty.n=k;return v;}
    case N_INDEX:{Val b=gen(g,n->a);Node*ix=n->b;int isc=ix->k==N_NUM;int i=isc?(int)ix->v:0;
        if(b.ty.arr){Ty et=b.ty;et.arr=0;if(isc){Val v=vreg(et,b.reg+i*et.cols,XYZW);v.lv=b.lv;return v;}Val iv=load(g,gen(g,ix));Val v=vreg(et,b.reg,XYZW);v.lv=b.lv;v.dyn=iv.reg;v.dswz=swbroad(iv);return v;}
        if(b.ty.cols>1){Ty et=TY(b.ty.t,b.ty.n,1);if(isc){Val v=vreg(et,b.reg+i,XYZW);v.lv=b.lv;return v;}Val iv=load(g,gen(g,ix));Val v=vreg(et,b.reg,XYZW);v.lv=b.lv;v.dyn=iv.reg;v.dswz=swbroad(iv);return v;}
        if(isc){Val v=b;v.swz=(u8)(swsub(b.swz,i)*0x55);v.ty.n=1;return v;}
        {Val iv=load(g,gen(g,ix));b=load(g,b);Val r=tmp(g,TY(b.ty.t,1,1));emit(g,O_MOV,r.reg,1,b.reg,(u8)(swsub(b.swz,0)*0x55),0,0,0,0,0);for(int k=1;k<b.ty.n;k++){Val e=tmp(g,TY(T_FLOAT,1,1));emit(g,O_EQ,e.reg,1,iv.reg,swbroad(iv),cnst(g,k,k,k,k),XXXX,0,0,0);emit(g,O_SEL,r.reg,1,b.reg,(u8)(swsub(b.swz,k)*0x55),r.reg,XXXX,e.reg,XXXX,0);}return r;}}
    case N_UN:{if(!strcmp(n->op,"++")||!strcmp(n->op,"--")){Val v=lvalue(g,n->a);Val r=op2(g,n->op[0]=='+'?O_ADD:O_SUB,v,vconst(g,1),v.ty);store(g,v,r);return r;}Val a=gen(g,n->a);if(n->op[0]=='-')return op1(g,O_NEG,a);if(n->op[0]=='!')return op1(g,O_NOT,a);return load(g,a);}
    case N_POST:{Val v=lvalue(g,n->a);Val old=load(g,v);Val keep=tmp(g,v.ty);store(g,keep,old);Val r=op2(g,n->op[0]=='+'?O_ADD:O_SUB,v,vconst(g,1),v.ty);store(g,v,r);return keep;}
    case N_BIN:{Val a=gen(g,n->a),b=gen(g,n->b);const char*o=n->op;Ty rt=widest(a.ty,b.ty);if(a.ty.t==T_INT&&b.ty.t==T_INT)rt.t=T_INT;
        if(!strcmp(o,"*"))return matmul(g,a,b);if(!strcmp(o,"+"))return op2(g,O_ADD,a,b,rt);if(!strcmp(o,"-"))return op2(g,O_SUB,a,b,rt);if(!strcmp(o,"/")){Val r=op2(g,O_DIV,a,b,rt);if(rt.t==T_INT)r=op1(g,O_TRUNC,r);return r;}if(!strcmp(o,"%"))return op2(g,O_MOD,a,b,rt);
        Ty bt=TY(T_BOOL,1,1);if(!strcmp(o,"<"))return op2(g,O_LT,a,b,bt);if(!strcmp(o,">"))return op2(g,O_GT,a,b,bt);if(!strcmp(o,"<="))return op2(g,O_LE,a,b,bt);if(!strcmp(o,">="))return op2(g,O_GE,a,b,bt);
        if(!strcmp(o,"==")||!strcmp(o,"!=")){a=load(g,a);b=load(g,b);int eq=o[0]=='=';if(a.ty.n==1&&a.ty.cols==1)return op2(g,eq?O_EQ:O_NE,a,b,bt);Val r=tmp(g,bt);emit(g,eq?O_ALLEQ:O_ANYNE,r.reg,1,a.reg,a.swz,b.reg,b.swz,0,0,a.ty.n);for(int k=1;k<a.ty.cols;k++){Val t=tmp(g,bt);emit(g,eq?O_ALLEQ:O_ANYNE,t.reg,1,a.reg+k,XYZW,b.reg+k,XYZW,0,0,a.ty.n);emit(g,eq?O_AND:O_OR,r.reg,1,r.reg,XXXX,t.reg,XXXX,0,0,0);}return r;}
        if(!strcmp(o,"&&"))return op2(g,O_AND,a,b,bt);if(!strcmp(o,"||"))return op2(g,O_OR,a,b,bt);if(!strcmp(o,"^^"))return op2(g,O_XOR,a,b,bt);err(g,"unknown operator");return z;}
    case N_COND:{Val c=gen(g,n->a),a=gen(g,n->b),b=gen(g,n->c);a=load(g,a);b=load(g,b);c=load(g,c);Val r=tmp(g,a.ty);for(int k=0;k<a.ty.cols;k++)emit(g,O_SEL,r.reg+k,maskn(a.ty.n),a.reg+k,a.ty.cols>1?XYZW:swbroad(a),b.reg+k,b.ty.cols>1?XYZW:swbroad(b),c.reg,swcomp(c.swz,XXXX),0);return r;}
    case N_SEQ:gen(g,n->a);return gen(g,n->b);
    case N_ASSIGN:{Val d=lvalue(g,n->a);Val s=gen(g,n->b);if(n->op[0]!='='){const char*o=n->op;if(o[0]=='*')s=matmul(g,d,s);else s=op2(g,o[0]=='+'?O_ADD:o[0]=='-'?O_SUB:O_DIV,d,s,d.ty);}store(g,d,s);Val r=d;r.lv=0;return r;}
    case N_CALL:return call(g,n);}
    return z;}
static void stmt_(Cg*g,Node*n);
static Fn*findfn(Cg*g,const char*name,Val*av,int na){Fn*best=0;for(Fn*f=g->p->fns;f;f=f->next){if(strcmp(f->name,name)||f->np!=na)continue;int ok=1;for(int i=0;i<na;i++)if(f->pt[i].n!=av[i].ty.n||f->pt[i].cols!=av[i].ty.cols||(f->pt[i].t==T_S2D)!=(av[i].ty.t==T_S2D))ok=0;if(ok)return f;if(!best)best=f;}return best;}
static Val call(Cg*g,Node*n){Val z=vreg(TY(T_FLOAT,1,1),0,0);Ty ct;const char*nm=n->name;
    if(typeof_(nm,&ct))return construct(g,ct,n->a);
    Val av[16];Node*an[16];int na=0;for(Node*a=n->a;a&&na<16;a=a->next){an[na]=a;av[na++]=gen(g,a);}
    Fn*f=findfn(g,nm,av,na);
    if(f){// expand the function here
        int base=g->regtop;g->scope++;Val pr[16];for(int i=0;i<f->np;i++){Ty t=f->pt[i];pr[i]=tmp(g,t);if(f->pq[i]!=32)store(g,pr[i],av[i]);addsym(g,f->pn[i],t,pr[i].reg);}
        Val rv=f->ret.t==T_VOID?z:tmp(g,f->ret);g->fdepth++;int fd=g->fdepth;if(fd>=16){err(g,"functions nested too deeply");return z;}g->nret[fd]=0;g->retreg[fd]=rv.reg;
        Node*body=f->body;stmt_(g,body);for(int i=0;i<g->nret[fd];i++)g->code[g->ret[fd][i]].a=g->n;g->fdepth--;
        for(int i=0;i<f->np;i++)if(f->pq[i]&32){Val d=lvalue(g,an[i]);store(g,d,pr[i]);}popscope(g);(void)base;Val r=rv;r.ty=f->ret;return r;}
    Val a=na>0?av[0]:z,b=na>1?av[1]:z,c=na>2?av[2]:z;Ty ta=a.ty;Ty f1=TY(T_FLOAT,1,1);
    static const struct{const char*n;int op;}U[]={{"abs",O_ABS},{"sign",O_SIGN},{"floor",O_FLOOR},{"ceil",O_CEIL},{"fract",O_FRACT},{"sqrt",O_SQRT},{"inversesqrt",O_RSQ},{"exp",O_EXP},{"log",O_LOG},{"exp2",O_EXP2},{"log2",O_LOG2},{"sin",O_SIN},{"cos",O_COS},{"tan",O_TAN},{"asin",O_ASIN},{"acos",O_ACOS},{"radians",O_RADIANS},{"degrees",O_DEGREES},{"not",O_NOT},{0,0}};
    for(int i=0;U[i].n;i++)if(!strcmp(nm,U[i].n))return op1(g,U[i].op,a);
    if(!strcmp(nm,"atan"))return na==2?op2(g,O_ATAN2,a,b,widest(a.ty,b.ty)):op1(g,O_ATAN,a);
    static const struct{const char*n;int op;}Bn[]={{"pow",O_POW},{"mod",O_MOD},{"min",O_MIN},{"max",O_MAX},{"step",O_STEP},{0,0}};
    for(int i=0;Bn[i].n;i++)if(!strcmp(nm,Bn[i].n)){Ty rt=widest(a.ty,b.ty);return op2(g,Bn[i].op,a,b,rt);}
    static const struct{const char*n;int op;}Cm[]={{"lessThan",O_LT},{"lessThanEqual",O_LE},{"greaterThan",O_GT},{"greaterThanEqual",O_GE},{"equal",O_EQ},{"notEqual",O_NE},{0,0}};
    for(int i=0;Cm[i].n;i++)if(!strcmp(nm,Cm[i].n))return op2(g,Cm[i].op,a,b,TY(T_BOOL,a.ty.n,1));
    if(!strcmp(nm,"mix"))return op3(g,O_MIX,a,b,c,widest(a.ty,b.ty));if(!strcmp(nm,"clamp"))return op3(g,O_CLAMP,a,b,c,ta);if(!strcmp(nm,"smoothstep"))return op3(g,O_SSTEP,a,b,c,widest(c.ty,a.ty));
    if(!strcmp(nm,"dot")){a=load(g,a);b=load(g,b);Val r=tmp(g,f1);emit(g,O_DOT,r.reg,1,a.reg,a.swz,b.reg,b.swz,0,0,a.ty.n);return r;}
    if(!strcmp(nm,"length")){a=load(g,a);Val r=tmp(g,f1);emit(g,O_LEN,r.reg,1,a.reg,a.swz,0,0,0,0,a.ty.n);return r;}
    if(!strcmp(nm,"distance")){Val d=op2(g,O_SUB,a,b,a.ty);Val r=tmp(g,f1);emit(g,O_LEN,r.reg,1,d.reg,XYZW,0,0,0,0,a.ty.n);return r;}
    if(!strcmp(nm,"normalize")){a=load(g,a);Val r=tmp(g,ta);emit(g,O_NORM,r.reg,maskn(ta.n),a.reg,a.swz,0,0,0,0,ta.n);return r;}
    if(!strcmp(nm,"cross")){a=load(g,a);b=load(g,b);Val r=tmp(g,ta);emit(g,O_CROSS,r.reg,7,a.reg,a.swz,b.reg,b.swz,0,0,3);return r;}
    if(!strcmp(nm,"reflect")){a=load(g,a);b=load(g,b);Val r=tmp(g,ta);emit(g,O_REFLECT,r.reg,maskn(ta.n),a.reg,a.swz,b.reg,b.swz,0,0,ta.n);return r;}
    if(!strcmp(nm,"faceforward")){Val d=tmp(g,f1);b=load(g,b);c=load(g,c);emit(g,O_DOT,d.reg,1,c.reg,c.swz,b.reg,b.swz,0,0,ta.n);Val l=op2(g,O_LT,d,vconst(g,0),TY(T_BOOL,1,1));Val ng=op1(g,O_NEG,a);return op3(g,O_SEL,a,ng,l,ta);}
    if(!strcmp(nm,"any")||!strcmp(nm,"all")){a=load(g,a);Val r=tmp(g,TY(T_BOOL,1,1));emit(g,nm[1]=='n'?O_ANY:O_ALL,r.reg,1,a.reg,a.swz,0,0,0,0,a.ty.n);return r;}
    if(!strcmp(nm,"texture2D")||!strcmp(nm,"texture2DLod")||!strcmp(nm,"texture2DProj")||!strcmp(nm,"textureCube")||!strcmp(nm,"texture2DProjLod")||!strcmp(nm,"textureCubeLod")||!strcmp(nm,"texture")){a=load(g,a);b=load(g,b);Val bias=na>2?load(g,c):vconst(g,0);Val r=tmp(g,TY(T_FLOAT,4,1));int op=strstr(nm,"Cube")?O_TEXCUBE:strstr(nm,"Proj")?O_TEXPROJ:O_TEX;emit(g,op,r.reg,15,a.reg,swbroad(a),b.reg,b.swz,bias.reg,swbroad(bias),b.ty.n);return r;}
    if(!strcmp(nm,"dFdx")||!strcmp(nm,"dFdy")||!strcmp(nm,"fwidth")){Val r=tmp(g,ta);emit(g,O_MOV,r.reg,maskn(ta.n),cnst(g,0,0,0,0),XYZW,0,0,0,0,0);return r;}
    if(!strcmp(nm,"matrixCompMult")){Val r=tmp(g,ta);a=load(g,a);b=load(g,b);for(int k=0;k<ta.cols;k++)emit(g,O_MUL,r.reg+k,maskn(ta.n),a.reg+k,XYZW,b.reg+k,XYZW,0,0,0);return r;}
    char m[120];ksnprintf(m,120,"no matching overloaded function found: %s",nm);err(g,m);return z;}
static void declare(Cg*g,Node*d){for(Node*v=d->a;v;v=v->next){Ty t=v->ty;Val r=tmp(g,t);if(v->a){Val s=gen(g,v->a);store(g,vreg(t,r.reg,XYZW),s);}else if(!(d->qual&1)){}addsym(g,v->name,t,r.reg);}}
static void stmt_(Cg*g,Node*n){if(!n||g->p->failed)return;int top=g->regtop;
    switch(n->k){
    case S_BLOCK:g->scope++;for(Node*s=n->a;s;s=s->next)stmt_(g,s);popscope(g);g->regtop=g->regtop;return;
    case S_DECL:declare(g,n);return;
    case S_EXPR:gen(g,n->a);g->regtop=top;return;
    case S_IF:{Val c=load(g,gen(g,n->a));int j=emit(g,O_JZ,0,0,c.reg,swcomp(c.swz,XXXX),0,0,0,0,0);g->regtop=top;stmt_(g,n->b);if(n->c){int k=emit(g,O_JMP,0,0,0,0,0,0,0,0,0);g->code[j].d=g->n;stmt_(g,n->c);g->code[k].d=g->n;}else g->code[j].d=g->n;g->regtop=top>g->regtop?top:g->regtop;return;}
    case S_FOR:case S_WHILE:case S_DO:{g->scope++;int lp=++g->loop;if(lp>=32){err(g,"loops nested too deeply");return;}g->nbrk[lp]=g->ncnt[lp]=0;if(n->k==S_FOR&&n->a){if(n->a->k==S_DECL)declare(g,n->a);else gen(g,n->a->a);}
        int start=g->n,j=-1;Node*cn=n->k==S_FOR?n->b:n->a;if(cn&&n->k!=S_DO){int t2=g->regtop;Val c=load(g,gen(g,cn));j=emit(g,O_JZ,0,0,c.reg,swcomp(c.swz,XXXX),0,0,0,0,0);g->regtop=t2;}
        stmt_(g,n->k==S_FOR?n->d:n->b);int cont=g->n;for(int i=0;i<g->ncnt[lp];i++)g->code[g->cnt[lp][i]].d=cont;
        if(n->k==S_FOR&&n->c){int t2=g->regtop;gen(g,n->c);g->regtop=t2;}if(n->k==S_DO){int t2=g->regtop;Val c=load(g,gen(g,cn));int k=emit(g,O_JZ,0,0,c.reg,swcomp(c.swz,XXXX),0,0,0,0,0);emit(g,O_JMP,start,0,0,0,0,0,0,0,0);g->code[k].d=g->n;g->regtop=t2;}else emit(g,O_JMP,start,0,0,0,0,0,0,0,0);
        if(j>=0)g->code[j].d=g->n;for(int i=0;i<g->nbrk[lp];i++)g->code[g->brk[lp][i]].d=g->n;g->loop--;popscope(g);return;}
    case S_BREAK:if(g->loop&&g->nbrk[g->loop]<64)g->brk[g->loop][g->nbrk[g->loop]++]=emit(g,O_JMP,0,0,0,0,0,0,0,0,0);return;
    case S_CONT:if(g->loop&&g->ncnt[g->loop]<64)g->cnt[g->loop][g->ncnt[g->loop]++]=emit(g,O_JMP,0,0,0,0,0,0,0,0,0);return;
    case S_DISCARD:emit(g,O_DISCARD,0,0,0,0,0,0,0,0,0);g->s->discards=1;return;
    case S_RET:{int fd=g->fdepth;if(fd==0){emit(g,O_END,0,0,0,0,0,0,0,0,0);return;}if(n->a){Val v=gen(g,n->a);Val d=vreg(v.ty,g->retreg[fd],XYZW);store(g,d,v);}if(g->nret[fd]<64){int k=emit(g,O_JMP,0,0,0,0,0,0,0,0,0);g->ret[fd][g->nret[fd]++]=k;}return;}
    default:return;}}
// jumps patched above keep their target in d (JMP) or d (JZ); O_JMP built for returns keeps it in a: normalise
static void fixjumps(Cg*g){for(int i=0;i<g->n;i++){Ins*x=&g->code[i];if(x->op==O_JMP&&x->a&&!x->d){x->d=x->a;x->a=0;}}}
int glsl_compile(int stage,const char*src,Shader*s){memset(s,0,sizeof*s);s->stage=stage;char perr[200]="";char*txt=preprocess(src,stage,perr);if(perr[0]){strlcpy(s->log,perr,512);kfree(txt);return 0;}
    Ps*p=kzalloc(sizeof(Ps));char*errb=kzalloc(400);p->err=errb;p->stage=stage;p->gtail=&p->globals;lex(txt,&p->x);kfree(txt);unit(p);
    Cg*g=kzalloc(sizeof(Cg));g->p=p;g->s=s;
    // registers: uniforms first, then inputs, outputs, globals, then the rest
    int r=0;for(Node*d=p->globals;d;d=d->next)if(d->qual&4)for(Node*v=d->a;v;v=v->next){if(s->nuni<64){Var*u=&s->uni[s->nuni++];strlcpy(u->name,v->name,64);u->ty=v->ty;u->reg=r;}addsym(g,v->name,v->ty,r);r+=vsize(v->ty);}
    int inq=stage==0?2:8;for(Node*d=p->globals;d;d=d->next)if(d->qual&inq)for(Node*v=d->a;v;v=v->next){if(s->nin<32){Var*u=&s->in[s->nin++];strlcpy(u->name,v->name,64);u->ty=v->ty;u->reg=r;u->loc=d->loc>=0&&v==d->a?d->loc:-1;}addsym(g,v->name,v->ty,r);r+=vsize(v->ty);}
    if(stage==0){for(Node*d=p->globals;d;d=d->next)if(d->qual&8)for(Node*v=d->a;v;v=v->next){if(s->nout<32){Var*u=&s->out[s->nout++];strlcpy(u->name,v->name,64);u->ty=v->ty;u->reg=r;}addsym(g,v->name,v->ty,r);r+=vsize(v->ty);}
        s->pos_reg=r;addsym(g,"gl_Position",TY(T_FLOAT,4,1),r++);s->psize_reg=r;addsym(g,"gl_PointSize",TY(T_FLOAT,1,1),r++);}
    else{s->fragcolor_reg=r;addsym(g,"gl_FragColor",TY(T_FLOAT,4,1),r);Ty fd=TY(T_FLOAT,4,1);fd.arr=1;addsym(g,"gl_FragData",fd,r);for(Node*d=p->globals;d;d=d->next)if(d->qual&64)for(Node*v=d->a;v;v=v->next)addsym(g,v->name,v->ty.arr?fd:TY(T_FLOAT,4,1),r);r++;s->fragcoord_reg=r;addsym(g,"gl_FragCoord",TY(T_FLOAT,4,1),r++);s->frontfacing_reg=r;addsym(g,"gl_FrontFacing",TY(T_BOOL,1,1),r++);s->pointcoord_reg=r;addsym(g,"gl_PointCoord",TY(T_FLOAT,2,1),r++);}
    g->regtop=g->maxreg=r;g->scope=1;
    // global variables with initial values, then main()
    for(Node*d=p->globals;d;d=d->next)if(!(d->qual&(2|4|8|64)))declare(g,d);
    Fn*m=0;for(Fn*f=p->fns;f;f=f->next)if(!strcmp(f->name,"main"))m=f;if(!m&&!p->failed){p->failed=1;strlcpy(p->err,"ERROR: Missing main()",400);}
    if(m&&!p->failed){g->scope++;stmt_(g,m->body);}emit(g,O_END,0,0,0,0,0,0,0,0,0);fixjumps(g);
    int ok=!p->failed;if(ok){s->ok=1;s->code=g->code;s->ncode=g->n;s->nconst=g->ncst;s->consts=kmalloc((g->ncst+1)*16);memcpy(s->consts,g->cst,g->ncst*16);s->constbase=g->maxreg;s->nregs=g->maxreg+g->ncst+1;
        // constant operands are numbered from 0x8000: move them to the end of the register file
        for(int i=0;i<s->ncode;i++){Ins*x=&s->code[i];if(x->op==O_JMP||x->op==O_JZ){if(x->op==O_JZ&&(x->a&0x8000))x->a=s->constbase+(x->a&0x7FFF);continue;}if(x->a&0x8000)x->a=s->constbase+(x->a&0x7FFF);if(x->b&0x8000)x->b=s->constbase+(x->b&0x7FFF);if(x->c&0x8000)x->c=s->constbase+(x->c&0x7FFF);}
        strlcpy(s->log,"",512);}else{strlcpy(s->log,p->err,512);kfree(g->code);}
    while(g->syms){Sym*x=g->syms;g->syms=x->next;kfree(x);}kfree(g);kfree(p->x.t);kfree(errb);kfree(p);return ok;}
// ---------------- running compiled code ----------------
static float fl_floor(float x){float t=(float)(int)x;if(x>-8388608.0f&&x<8388608.0f)return t>x?t-1:t;return x;}
#ifdef ARM_HOST_TEST
#define M_SQRT(x) sqrtf(x)
#define M_SIN(x) sinf(x)
#define M_COS(x) cosf(x)
#define M_EXP(x) expf(x)
#define M_LOG(x) logf(x)
#define M_POW(x,y) powf(x,y)
#define M_ATAN2(y,x) atan2f(y,x)
#else
#define M_SQRT(x) (float)ksqrt(x)
#define M_SIN(x) (float)ksin(x)
#define M_COS(x) (float)kcos(x)
#define M_EXP(x) (float)kexp(x)
#define M_LOG(x) (float)klogn(x)
#define M_POW(x,y) (float)kpow(x,y)
#define M_ATAN2(y,x) (float)katan2(y,x)
#endif
static float fpow(float a,float b){if(a<=0)return a==0?(b>0?0:1):M_POW(a,b);return M_POW(a,b);}
int glsl_run(const Shader*s,Run*rn){float(*R)[4]=rn->r;const Ins*code=s->code;int pc=0;
    for(int guard=0;guard<200000;guard++){const Ins*i=&code[pc++];float a[4],b[4],c[4],o[4];int op=i->op;
        if(op==O_END)return 1;if(op==O_JMP){pc=i->d;continue;}if(op==O_JZ){if(R[i->a][i->sa&3]==0)pc=i->d;continue;}if(op==O_DISCARD)return 0;
        const float*ra=R[i->a],*rb=R[i->b],*rc=R[i->c];for(int k=0;k<4;k++){a[k]=ra[(i->sa>>(2*k))&3];b[k]=rb[(i->sb>>(2*k))&3];c[k]=rc[(i->sc>>(2*k))&3];}
        switch(op){
        case O_MOV:for(int k=0;k<4;k++)o[k]=a[k];break;case O_ADD:for(int k=0;k<4;k++)o[k]=a[k]+b[k];break;case O_SUB:for(int k=0;k<4;k++)o[k]=a[k]-b[k];break;case O_MUL:for(int k=0;k<4;k++)o[k]=a[k]*b[k];break;case O_DIV:for(int k=0;k<4;k++)o[k]=a[k]/b[k];break;
        case O_MOD:for(int k=0;k<4;k++)o[k]=a[k]-b[k]*fl_floor(a[k]/b[k]);break;case O_MIN:for(int k=0;k<4;k++)o[k]=b[k]<a[k]?b[k]:a[k];break;case O_MAX:for(int k=0;k<4;k++)o[k]=b[k]>a[k]?b[k]:a[k];break;
        case O_POW:for(int k=0;k<4;k++)o[k]=fpow(a[k],b[k]);break;case O_ATAN2:for(int k=0;k<4;k++)o[k]=M_ATAN2(a[k],b[k]);break;case O_STEP:for(int k=0;k<4;k++)o[k]=b[k]<a[k]?0:1;break;
        case O_LT:for(int k=0;k<4;k++)o[k]=a[k]<b[k];break;case O_LE:for(int k=0;k<4;k++)o[k]=a[k]<=b[k];break;case O_GT:for(int k=0;k<4;k++)o[k]=a[k]>b[k];break;case O_GE:for(int k=0;k<4;k++)o[k]=a[k]>=b[k];break;case O_EQ:for(int k=0;k<4;k++)o[k]=a[k]==b[k];break;case O_NE:for(int k=0;k<4;k++)o[k]=a[k]!=b[k];break;
        case O_AND:for(int k=0;k<4;k++)o[k]=a[k]!=0&&b[k]!=0;break;case O_OR:for(int k=0;k<4;k++)o[k]=a[k]!=0||b[k]!=0;break;case O_XOR:for(int k=0;k<4;k++)o[k]=(a[k]!=0)!=(b[k]!=0);break;
        case O_NEG:for(int k=0;k<4;k++)o[k]=-a[k];break;case O_ABS:for(int k=0;k<4;k++)o[k]=a[k]<0?-a[k]:a[k];break;case O_SIGN:for(int k=0;k<4;k++)o[k]=a[k]>0?1:a[k]<0?-1:0;break;case O_FLOOR:for(int k=0;k<4;k++)o[k]=fl_floor(a[k]);break;case O_CEIL:for(int k=0;k<4;k++)o[k]=-fl_floor(-a[k]);break;case O_FRACT:for(int k=0;k<4;k++)o[k]=a[k]-fl_floor(a[k]);break;
        case O_SQRT:for(int k=0;k<4;k++)o[k]=a[k]>0?M_SQRT(a[k]):0;break;case O_RSQ:for(int k=0;k<4;k++)o[k]=1/M_SQRT(a[k]);break;case O_EXP:for(int k=0;k<4;k++)o[k]=M_EXP(a[k]);break;case O_LOG:for(int k=0;k<4;k++)o[k]=M_LOG(a[k]);break;case O_EXP2:for(int k=0;k<4;k++)o[k]=fpow(2,a[k]);break;case O_LOG2:for(int k=0;k<4;k++)o[k]=M_LOG(a[k])*1.4426950408889634f;break;
        case O_SIN:for(int k=0;k<4;k++)o[k]=M_SIN(a[k]);break;case O_COS:for(int k=0;k<4;k++)o[k]=M_COS(a[k]);break;case O_TAN:for(int k=0;k<4;k++)o[k]=M_SIN(a[k])/M_COS(a[k]);break;case O_ASIN:for(int k=0;k<4;k++)o[k]=M_ATAN2(a[k],M_SQRT(1-a[k]*a[k]));break;case O_ACOS:for(int k=0;k<4;k++)o[k]=M_ATAN2(M_SQRT(1-a[k]*a[k]),a[k]);break;case O_ATAN:for(int k=0;k<4;k++)o[k]=M_ATAN2(a[k],1);break;
        case O_NOT:for(int k=0;k<4;k++)o[k]=a[k]==0;break;case O_TRUNC:for(int k=0;k<4;k++)o[k]=(float)(int)a[k];break;case O_RCP:for(int k=0;k<4;k++)o[k]=1/a[k];break;case O_RADIANS:for(int k=0;k<4;k++)o[k]=a[k]*0.017453292519943295f;break;case O_DEGREES:for(int k=0;k<4;k++)o[k]=a[k]*57.29577951308232f;break;
        case O_MIX:for(int k=0;k<4;k++)o[k]=a[k]+(b[k]-a[k])*c[k];break;case O_CLAMP:for(int k=0;k<4;k++){float v=a[k]<b[k]?b[k]:a[k];o[k]=v>c[k]?c[k]:v;}break;
        case O_SSTEP:for(int k=0;k<4;k++){float t=(c[k]-a[k])/(b[k]-a[k]);t=t<0?0:t>1?1:t;o[k]=t*t*(3-2*t);}break;case O_MAD:for(int k=0;k<4;k++)o[k]=a[k]*b[k]+c[k];break;case O_SEL:for(int k=0;k<4;k++)o[k]=c[k]!=0?a[k]:b[k];break;
        case O_DOT:{float d=0;for(int k=0;k<i->n;k++)d+=a[k]*b[k];for(int k=0;k<4;k++)o[k]=d;break;}case O_LEN:{float d=0;for(int k=0;k<i->n;k++)d+=a[k]*a[k];d=M_SQRT(d);for(int k=0;k<4;k++)o[k]=d;break;}
        case O_NORM:{float d=0;for(int k=0;k<i->n;k++)d+=a[k]*a[k];d=d>0?1/M_SQRT(d):0;for(int k=0;k<4;k++)o[k]=a[k]*d;break;}
        case O_CROSS:o[0]=a[1]*b[2]-a[2]*b[1];o[1]=a[2]*b[0]-a[0]*b[2];o[2]=a[0]*b[1]-a[1]*b[0];o[3]=0;break;
        case O_REFLECT:{float d=0;for(int k=0;k<i->n;k++)d+=a[k]*b[k];for(int k=0;k<4;k++)o[k]=a[k]-2*d*b[k];break;}
        case O_TEX:case O_TEXCUBE:case O_TEXPROJ:{float co[4]={b[0],b[1],b[2],b[3]};if(op==O_TEXPROJ){float w=i->n==3?b[2]:b[3];co[0]/=w;co[1]/=w;}if(!rn->tex||!rn->tex(rn->tex_ctx,(int)a[0],op==O_TEXCUBE,co,c[0],o)){o[0]=o[1]=o[2]=0;o[3]=1;}break;}
        case O_LDI:{int k=(int)(b[0]+0.5f);if(k<0)k=0;const float*src=R[i->a+k*i->n];for(int q=0;q<4;q++)o[q]=src[q];break;}
        case O_STI:{int k=(int)(b[0]+0.5f);if(k<0)k=0;float*dst=R[i->d+k*i->n];for(int q=0;q<4;q++)if(i->mask>>q&1)dst[q]=a[q];continue;}
        case O_ALLEQ:{int e=1;for(int k=0;k<i->n;k++)if(a[k]!=b[k])e=0;o[0]=o[1]=o[2]=o[3]=e;break;}case O_ANYNE:{int e=0;for(int k=0;k<i->n;k++)if(a[k]!=b[k])e=1;o[0]=o[1]=o[2]=o[3]=e;break;}
        case O_ANY:{int e=0;for(int k=0;k<i->n;k++)if(a[k]!=0)e=1;o[0]=o[1]=o[2]=o[3]=e;break;}case O_ALL:{int e=1;for(int k=0;k<i->n;k++)if(a[k]==0)e=0;o[0]=o[1]=o[2]=o[3]=e;break;}
        default:o[0]=o[1]=o[2]=o[3]=0;}
        float*d=R[i->d];int m=i->mask;if(m&1)d[0]=o[0];if(m&2)d[1]=o[1];if(m&4)d[2]=o[2];if(m&8)d[3]=o[3];}
    return 1;}
