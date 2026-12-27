"""Make a .dmg (UDIF container holding an HFS+ volume) from a folder. usage: mkdmg.py FOLDER LABEL OUT.dmg [zlib|bzip2|raw] [--img raw.img]"""
import sys,os,struct,zlib,bz2,base64
src,label,out=sys.argv[1:4]; mode=sys.argv[4] if len(sys.argv)>4 else 'zlib'
BS=4096; NOW=3800000000
nodes=[]; nid=16; files=folders=0
def u(s): return s.encode('utf-16-be')
def key(p,n): b=struct.pack('>IH',p,len(n))+u(n); return struct.pack('>H',len(b))+b
def even(b): return b+b'\0'*(len(b)%2)
def perm(m): return struct.pack('>IIBBHI',0,0,0,0,m,1)
def walk(d,cid):
    global nid,files,folders; n=0
    for f in sorted(os.listdir(d)):
        p=os.path.join(d,f); n+=1; me=nid; nid+=1
        if os.path.isdir(p): folders+=1; nodes.append(('d',cid,f,me,walk(p,me)))
        else: files+=1; nodes.append(('f',cid,f,me,p))
    return n
rootn=walk(src,2); nodes.append(('d',1,label,2,rootn))
# layout: header, bitmap, extents tree, catalogue tree, file data, trailing header
count=sum((os.path.getsize(x[4])+BS-1)//BS for x in nodes if x[0]=='f'); est=len(nodes)*2//10+8
alloc_blocks=1; ext0=2; cat0=3; catn=est; data0=cat0+catn; total=data0+count+2
def fork(size,start,n): return struct.pack('>QII',size,BS if size else 0,n)+struct.pack('>II',start,n if size else 0)+bytes(56)
recs=[]; data=b''; at=data0
for k,pa,name,me,x in nodes:
    if k=='d':
        r=struct.pack('>hHIIIIIII',1,0,x,me,NOW,NOW,NOW,NOW,0)+perm(0o40755)+bytes(32)+struct.pack('>II',0,0); t=3
    else:
        d=open(x,'rb').read(); n=(len(d)+BS-1)//BS; data+=d+bytes(-len(d)%BS)
        r=struct.pack('>hHIIIIIII',2,2,0,me,NOW,NOW,NOW,NOW,0)+perm(0o100755)+bytes(32)+struct.pack('>II',0,0)+fork(len(d),at if n else 0,n)+fork(0,0,0); at+=n; t=4
    recs.append(((pa,name.lower()),key(pa,name),r)); recs.append(((me,''),key(me,''),struct.pack('>hhIH',t,0,pa,len(name))+u(name)))
recs.sort(key=lambda r:r[0])
def node(kind,height,items,f=0,b=0):
    o=struct.pack('>IIbBHH',f,b,kind,height,len(items),0); offs=[]
    for i in items: offs.append(len(o)); o+=i
    offs.append(len(o)); assert len(o)+2*len(offs)<=BS
    return o.ljust(BS-2*len(offs),b'\0')+b''.join(struct.pack('>H',x) for x in reversed(offs))
def tree(recs,tot,maxkey,cmp,attr):
    levels=[]; cur=[(k,even(k)+even(r)) for _,k,r in recs]; nodes_=[]; nxt=1; kind,h=-1,1; first=last=root=0
    while cur:
        groups=[[]]; size=14
        for k,b in cur:
            if size+len(b)+2*(len(groups[-1])+2)>BS: groups.append([]); size=14
            groups[-1].append((k,b)); size+=len(b)
        ids=list(range(nxt,nxt+len(groups))); nxt+=len(groups)
        for i,g in enumerate(groups): nodes_.append(node(kind,h,[b for _,b in g],ids[i+1] if i+1<len(ids) else 0,ids[i-1] if i else 0))
        if h==1: first,last=ids[0],ids[-1]
        if len(groups)==1: root=ids[0]; break
        cur=[(g[0][0],even(g[0][0])+struct.pack('>I',i)) for g,i in zip(groups,ids)]; kind=0; h+=1
    used=len(nodes_)+1; assert used<=tot
    hdr=struct.pack('>HIIIIHHIIHIBBI',h if recs else 0,root,len(recs),first,last,BS,maxkey,tot,tot-used,0,BS,0,cmp,attr)+bytes(64)
    bm=bytearray(BS-8-248)
    for i in range(used): bm[i//8]|=0x80>>i%8
    o=struct.pack('>IIbBHH',0,0,1,0,3,0)+hdr+bytes(128)+bytes(bm)+struct.pack('>HHHH',BS-8,248,120,14)
    return (o+b''.join(nodes_)).ljust(tot*BS,b'\0')
bm=bytearray(BS)
for i in list(range(0,data0+count))+[total-1]: bm[i//8]|=0x80>>i%8
vh=struct.pack('>2sHI4sIIIIIIIIIIIIIIIQ',b'H+',4,0x100,b'10.0',0,NOW,NOW,0,NOW,files,folders,BS,total,total-(data0+count)-1,data0,65536,65536,nid,1,1)+bytes(32)+fork(BS,1,1)+fork(BS,ext0,1)+fork(catn*BS,cat0,catn)+fork(0,0,0)+fork(0,0,0)
img=bytes(1024)+vh.ljust(BS-1024,b'\0')+bytes(bm)+tree([],1,10,0,2)+tree(recs,catn,516,0xCF,6)+data
img=img.ljust(total*BS-1024,b'\0')+vh.ljust(1024,b'\0')
if '--img' in sys.argv: open(sys.argv[sys.argv.index('--img')+1],'wb').write(img)
# UDIF: 256 KB chunks, block table in a property list, "koly" trailer
body=b''; ent=b''; n=0; C=512*512; T={'zlib':0x80000005,'bzip2':0x80000006,'raw':1}[mode]
for o in range(0,len(img),C):
    c=img[o:o+C]
    if not any(c): t,z=2,b''
    else: t,z=T,{'zlib':lambda b:zlib.compress(b,9),'bzip2':bz2.compress,'raw':bytes}[mode](c)
    ent+=struct.pack('>IIQQQQ',t,0,o//512,len(c)//512,len(body),len(z)); body+=z; n+=1
sec=len(img)//512; ent+=struct.pack('>IIQQQQ',0xFFFFFFFF,0,sec,0,len(body),0); n+=1
ck=struct.pack('>III',2,32,zlib.crc32(img)&0xFFFFFFFF)+bytes(124)
mish=struct.pack('>4sIQQQII',b'mish',1,0,sec,0,520,0)+bytes(24)+ck+struct.pack('>I',n)+ent
xml=('<?xml version="1.0" encoding="UTF-8"?>\n<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">\n<plist version="1.0"><dict><key>resource-fork</key><dict><key>blkx</key><array><dict><key>Attributes</key><string>0x0050</string><key>Data</key><data>\n'+base64.encodebytes(mish).decode()+'</data><key>ID</key><string>0</string><key>Name</key><string>whole disk (Apple_HFS : 0)</string></dict></array></dict></dict></plist>\n').encode()
dck=struct.pack('>III',2,32,zlib.crc32(body)&0xFFFFFFFF)+bytes(124)
koly=struct.pack('>4sIIIQQQQQII',b'koly',4,512,1,0,0,len(body),0,0,1,1)+bytes(16)+dck+struct.pack('>QQ',len(body),len(xml))+bytes(120)+ck+struct.pack('>IQ',1,sec)
open(out,'wb').write(body+xml+koly.ljust(512,b'\0')); print(out,len(body)+len(xml)+512,'bytes,',files,'files,',mode)
