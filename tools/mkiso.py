"""usage: mkiso.py boot.bin kernel.bin OUT.iso FILES_OR_FOLDERS...
Build trios.iso: one file that boots from CD (El Torito) and, written raw, from USB sticks and hard disks."""
import sys,struct,os
boot,kernel,out,files=sys.argv[1],sys.argv[2],sys.argv[3],sys.argv[4:]
files=[q for f in files for q in ([os.path.join(f,x) for x in sorted(os.listdir(f))] if os.path.isdir(f) else [f]) if os.path.isfile(q)]
if len(files)>200: sys.exit('too many files (200 at most)')
B=2048
def pad(b): return b+bytes(-len(b)%B)
def both(n,f): return struct.pack('<'+f,n)+struct.pack('>'+f,n)
# file archive: header, table of (name, offset, size), page-aligned contents
off=(16+80*len(files)+4095)&~4095; tab=b''; body=b''
for f in files:
    d=open(f,'rb').read(); n=os.path.basename(f).encode()[:63]
    tab+=n.ljust(64,b'\0')+struct.pack('<QQ',off+len(body),len(d)); body+=d+bytes(-len(d)%4096)
arc=pad((b'TRIOARC1'+struct.pack('<II',len(files),0)+tab).ljust(off,b'\0')+body)
kern=pad(open(kernel,'rb').read()); bt=bytearray(open(boot,'rb').read())
BOOT=24; K=BOOT+4; A=K+len(kern)//B; END=A+len(arc)//B
struct.pack_into('<IIII',bt,516,K,len(kern)//B,A,len(arc)//B)
def rec(name,lba,size,d): 
    r=struct.pack('<BB',0,0)+both(lba,'I')+both(size,'I')+bytes([126,1,1,0,0,0,0])+bytes([2 if d else 0,0,0])+both(1,'H')+bytes([len(name)])+name
    if len(r)%2: r+=b'\0'
    return bytes([len(r)])+r[1:]
root=pad(rec(b'\0',20,B,1)+rec(b'\1',20,B,1)+rec(b'ARCHIVE.BIN;1',A,len(arc),0)+rec(b'KERNEL.BIN;1',K,len(kern),0))
pvd=(b'\1CD001\1\0'+b'TRIOS'.ljust(32)+b'TRIOS'.ljust(32)+bytes(8)+both(END,'I')+bytes(32)+both(1,'H')*2+both(B,'H')+both(10,'I')+struct.pack('<II',21,0)+struct.pack('>II',22,0)+rec(b'\0',20,B,1)+b' '*(128*4+37*3)+b'0'*16+b'\0'+b'0'*16+b'\0'+b'0'*16+b'\0'+b'0'*16+b'\0'+b'\1\0').ljust(B,b'\0')
brvd=(b'\0CD001\1'+b'EL TORITO SPECIFICATION'.ljust(64,b'\0')+struct.pack('<I',19)).ljust(B,b'\0')
val=bytearray(struct.pack('<BBH24sHBB',1,0,0,b'TriOS',0,0x55,0xAA)); s=-sum(struct.unpack('<16H',val))&0xFFFF; struct.pack_into('<H',val,28,s)
cat=pad(bytes(val)+struct.pack('<BBHBBHI',0x88,0,0,0,0,16,BOOT)+bytes(20))
img=bytes(bt).ljust(16*B,b'\0')+pvd+brvd+b'\xffCD001\1'.ljust(B,b'\0')+cat+root
img+=pad(struct.pack('<BBIH',1,0,20,1)+b'\0\0')+pad(struct.pack('>BBIH',1,0,20,1)+b'\0\0')+bytes(B)+bytes(bt).ljust(4*B,b'\0')+kern+arc
assert len(img)==END*B; open(out,'wb').write(img); print(out,len(img)//1024,'KB,',len(files),'files')
