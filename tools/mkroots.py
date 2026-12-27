"""Pack Mozilla's trusted root certificates (package ca-certificates) into kernel/roots.bin: count, then (subject length, key length, subject, public key) each."""
import sys,glob,ssl,struct
def tlv(b,o):
    l=b[o+1]; h=2
    if l&128: n=l&127; l=int.from_bytes(b[o+2:o+2+n],'big'); h=2+n
    return o+h,o+h+l
out=[]
for f in sorted(glob.glob('/usr/share/ca-certificates/mozilla/*.crt'))+sys.argv[2:]:
    d=ssl.PEM_cert_to_DER_cert(open(f).read()); c,_=tlv(d,0); p,_=tlv(d,c)
    fields=[]
    while len(fields)<7:
        s,e=tlv(d,p); fields.append(d[p:e]); p=e
    out.append((fields[5],fields[6]))
b=struct.pack('<I',len(out))
for s,k in out: b+=struct.pack('<HH',len(s),len(k))+s+k
open(sys.argv[1],'wb').write(b); print(len(out),'roots',len(b),'bytes')
