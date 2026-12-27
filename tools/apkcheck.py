"""List what an .apk needs that TriOS does not provide. usage: python3 -I tools/apkcheck.py FILE.apk... (reads the files only, never runs them)"""
import sys,re,os,zipfile,struct,collections
src=open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','kernel','android.c')).read()
mac=dict(re.findall(r'#define (\w+) "([\w/$]+)"',src)); have=collections.defaultdict(set)
for c,n in re.findall(r'\bES?\(("[^"]+"|\w+),"([^"]+)"',src[src.index('const Nat natives[]'):]): have[c.strip('"') if c[0]=='"' else mac.get(c,c)].add(n)
sup={a:b for a,b in re.findall(r'\{"([\w/$]+)",(?:"([\w/$]+)"|0),',src[src.index('bhier[]'):src.index('// ---- strings and boxes')])}
def ok(c,n):
    while c:
        if n in have[c]: return True
        c=sup.get(c) or ('java/lang/Object' if c!='java/lang/Object' else None)
    return False
def dex(d):
    u=lambda o:struct.unpack_from('<I',d,o)[0]; h=lambda o:struct.unpack_from('<H',d,o)[0]
    def s(i):
        o=u(u(60)+4*i)
        while d[o]&128: o+=1
        o+=1; return d[o:d.index(b'\0',o)].decode('utf-8','replace')
    t=[s(u(u(68)+4*i)) for i in range(u(64))]; mine={t[u(u(100)+32*i)] for i in range(u(96))}
    return mine,[(t[h(u(92)+8*i)],s(u(u(92)+8*i+4))) for i in range(u(88))]
for f in sys.argv[1:]:
    z=zipfile.ZipFile(f); mine=set(); refs=[]
    for n in z.namelist():
        if re.fullmatch(r'classes\d*\.dex',n): a,b=dex(z.read(n)); mine|=a; refs+=b
    so=sorted({n.split('/')[1] for n in z.namelist() if re.match(r'lib/.+\.so$',n)})
    ext={(c[1:-1],n) for c,n in refs if c[0]=='L' and c not in mine}; miss=sorted(x for x in ext if not ok(*x))
    print(f'== {os.path.basename(f)}: {len(ext)} system functions referenced, {len(miss)} missing; processor code: {", ".join(so) or "none"}')
    for c,k in collections.Counter(c for c,_ in miss).most_common(25): print(f'  {c}: '+', '.join(n for q,n in miss if q==c)[:150])
