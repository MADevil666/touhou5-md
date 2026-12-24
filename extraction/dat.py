"""Extrait les archives de TH05 : python dat.py <dossier sourcepc98> <sortie>"""
import os,sys
src,out=sys.argv[1:3]
def unrle(b,n):                      # deux octets egaux sont suivis du nombre de repetitions supplementaires
    o=bytearray(b[:1]); i=1; prev=b[0]
    while i<len(b) and len(o)<n:
        c=b[i]; i+=1; o.append(c)
        if c==prev and i<len(b):
            o+=bytes([c])*b[i]; i+=1
            if i<len(b) and len(o)<n and NEXT: c=b[i]; i+=1; o.append(c)
        prev=c
    return bytes(o[:n]),i
NEXT=len(sys.argv)>3
for f in sorted(os.listdir(src)):
    if not f.upper().endswith('.DAT'): continue
    b=open(os.path.join(src,f),'rb').read(); size=b[0]|b[1]<<8; n=b[4]|b[5]<<8; key=b[6]
    d=bytearray(b[16:16+size])
    for i in range(len(d)): d[i]^=key; key=(key-d[i])&255
    tag='D'+('MUS' if 'MUSIC' in f else ('old' if f[0]=='$' else '')+f[-5]); os.makedirs(os.path.join(out,tag),exist_ok=True); bad=0; names=[]
    for i in range(n):
        e=d[i*32:i*32+32]; w=lambda o:e[o]|e[o+1]<<8
        nm=bytes(e[3:16]).split(b'\0')[0].decode('ascii','replace')
        if not nm: continue
        assert '/' not in nm and '\\' not in nm and '..' not in nm and ':' not in nm
        p=b[(w(20)|w(22)<<16):][:w(16)]; p=bytes(c^e[2] for c in p)
        if w(0)==0x9595:
            r,u=unrle(p,w(18))
            if len(r)!=w(18) or u!=len(p): bad+=1
        else: r=p
        open(os.path.join(out,tag,nm),'wb').write(r); names.append('%s:%d'%(nm,len(r)))
    print(ascii(f),tag,n,'fichiers, RLE douteux:',bad); print('  ',' '.join(names))
