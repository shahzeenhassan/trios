"""List what an .apk needs that TriOS does not provide.
usage: python3 -I tools/apkcheck.py FILE.apk|FILE.dex ...   (reads the files only, never runs them)
TriOS provides a function when the C core has it (kernel/android.c), when TriOS's own Java library
(kernel/framework.dex) defines it, or when an add-on class trios.x.* adds it to a class of the C core."""
import sys,re,os,zipfile,struct,collections
here=os.path.dirname(os.path.abspath(__file__))
src=open(os.path.join(here,'..','kernel','android.c')).read()
mac=dict(re.findall(r'#define (\w+) "([\w/$]+)"',src)); have=collections.defaultdict(set)
for c,n in re.findall(r'\bES?\(("[^"]+"|\w+),"([^"]+)"',src[src.index('const Nat natives[]'):]): have[c.strip('"') if c[0]=='"' else mac.get(c,c)].add(n)
sup={a:b for a,b in re.findall(r'\{"([\w/$]+)",(?:"([\w/$]+)"|0),',src[src.index('bhier[]'):src.index('// ---- strings and boxes')])}
def uleb(d,o):
    r=s=0
    while True:
        b=d[o];o+=1;r|=(b&127)<<s;s+=7
        if b<128:return r,o
def dex(d):
    u=lambda o:struct.unpack_from('<I',d,o)[0]; h=lambda o:struct.unpack_from('<H',d,o)[0]
    def s(i):
        o=u(u(60)+4*i);_,o=uleb(d,o);return d[o:d.index(b'\0',o)].decode('utf-8','replace')
    t=[s(u(u(68)+4*i)) for i in range(u(64))]
    mids=[(t[h(u(92)+8*i)],s(u(u(92)+8*i+4))) for i in range(u(88))]
    cls={}
    for i in range(u(96)):
        o=u(100)+32*i;name=t[u(o)];sp=u(o+8);sup_=t[sp][1:-1] if sp!=0xFFFFFFFF else None
        io=u(o+12);ifs=[t[h(io+4+2*k)][1:-1] for k in range(u(io))] if io else []
        ms=set();co=u(o+24)
        if co:
            p=co;sf,p=uleb(d,p);inf,p=uleb(d,p);dm,p=uleb(d,p);vm,p=uleb(d,p)
            for _ in range(sf+inf):_,p=uleb(d,p);_,p=uleb(d,p)
            for cnt in(dm,vm):
                idx=0
                for _ in range(cnt):
                    x,p=uleb(d,p);idx+=x;_,p=uleb(d,p);_,p=uleb(d,p);ms.add(mids[idx][1])
        cls[name[1:-1]]=(sup_,ifs,ms)
    return cls,[(c,n) for c,n in mids]
fw,_=dex(open(os.path.join(here,'..','kernel','framework.dex'),'rb').read())
def ext(c):return 'trios/x/'+c.replace('/','_').replace('$','_')
def ok(c,n,seen=None):
    seen=seen or set()
    while c and c not in seen:
        seen.add(c)
        if c in fw and not c.startswith('trios/x/'):
            sp,ifs,ms=fw[c]
            if n in ms:return True
            if any(ok(i,n,seen) for i in ifs):return True
            c=sp;continue
        if n in have[c]:return True
        e=ext(c)
        if e in fw and n in fw[e][2]:return True
        c=sup.get(c) or ('java/lang/Object' if c!='java/lang/Object' else None)
    return False
def known(c):return c in fw or c in sup or c in have
if __name__=='__main__':
  for f in sys.argv[1:]:
    mine={};refs=[];so=[]
    if f.endswith('.dex'):mine,refs=dex(open(f,'rb').read())
    else:
        z=zipfile.ZipFile(f)
        for n in z.namelist():
            if re.fullmatch(r'classes\d*\.dex',n):a,b=dex(z.read(n));mine.update(a);refs+=b
        so=sorted({n.split('/')[1] for n in z.namelist() if re.match(r'lib/.+\.so$',n)})
    if f.endswith('framework.dex'):mine={}
    exts={(c[1:-1],n) for c,n in refs if c[0]=='L' and c[1:-1] not in mine}
    if f.endswith('framework.dex'):exts={(c,n) for c,n in exts if not(c in fw and n in fw[c][2])}
    miss=sorted(x for x in exts if not ok(*x))
    print(f'== {os.path.basename(f)}: {len(exts)} system functions referenced, {len(miss)} missing; processor code: {", ".join(so) or "none"}')
    nocls=sorted({c for c,_ in miss if not known(c)})
    if nocls:print('  classes TriOS lacks:',', '.join(x.replace('/','.') for x in nocls)[:2000])
    for c,k in collections.Counter(c for c,_ in miss if known(c)).most_common(40):print(f'  {c}: '+', '.join(n for q,n in miss if q==c)[:220])
