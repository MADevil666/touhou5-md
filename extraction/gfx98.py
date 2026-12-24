"""Decodage des formats graphiques PC-98 de TH05 : BFNT, MPN, CDG."""
import numpy as np,os
from PIL import Image
D=os.path.dirname(os.path.abspath(__file__))+'/data/D2/'
def rd(n,d='D2'): return open(D.replace('D2',d)+n,'rb').read()
def bfnt(b):
    assert b[:4]==b'BFNT'; w=lambda o:b[o]|b[o+1]<<8
    col=b[5]; W,H,s,e=w(8),w(10),w(12),w(14); ext,hd=w(28),w(30); o=32+ext
    pal=None
    if col&0x80: pal=np.frombuffer(b[o:o+48],np.uint8).reshape(16,3); o+=48
    n=e-s+1; sz=W*H//2; d=np.frombuffer(b[o:o+n*sz],np.uint8); n=len(d)//sz; d=d[:n*sz]
    px=np.empty(len(d)*2,np.uint8); px[0::2]=d>>4; px[1::2]=d&15
    return px.reshape(n,H,W),pal,(col,W,H,s,e,ext,hd,len(b)-o-n*sz)
def planar(d,W,H):
    p=np.unpackbits(np.frombuffer(d,np.uint8)).reshape(4,H,W); return p[0]|p[1]<<1|p[2]<<2|p[3]<<3
def mpn(b):
    n=b[4]+1; pal=np.frombuffer(b[6:54],np.uint8).reshape(16,3)
    return np.stack([planar(b[54+i*128:182+i*128],16,16) for i in range(n)]),pal
def pi(b):
    """Image .PI (16 couleurs) -> (H,W), palette 16x3."""
    o=b.index(0x1A)+1; o=b.index(0,o)+1; mode=b[o]; o+=4+4; n=b[o]<<8|b[o+1]; o+=2+n; W=b[o]<<8|b[o+1]; H=b[o+2]<<8|b[o+3]; o+=4
    pal=None
    if not mode&0x80: pal=np.frombuffer(b[o:o+48],np.uint8).reshape(16,3); o+=48
    v=int.from_bytes(b[o:]+bytes(8),'big'); nb=(len(b)-o+8)*8; bits=bin(v)[2:].zfill(nb); p=0
    T=[[(a-i)&15 for i in range(16)] for a in range(16)]; N=W*H; px=bytearray(N+W*2+64); q=W*2      # deux lignes fictives au-dessus
    def col(prev):
        nonlocal p
        if bits[p]=='1': i=int(bits[p+1]); p+=2
        elif bits[p+1]=='0': i=2+int(bits[p+2]); p+=3
        elif bits[p+2]=='0': i=4+int(bits[p+3:p+5],2); p+=5
        else: i=8+int(bits[p+3:p+6],2); p+=6
        t=T[prev]; c=t.pop(i); t.insert(0,c); return c
    a=col(0); c=col(a)
    for i in range(W): px[2*i]=a; px[2*i+1]=c
    end=W*2+N; last=-1; px[q-2]=a; px[q-1]=c
    while q<end:
        if bits[p]=='0': k=int(bits[p+1]); p+=2
        elif bits[p+1]=='0': k=2; p+=2
        else: k=3+int(bits[p+2]); p+=3
        if k==last or False:
            while True:
                px[q]=col(px[q-1]); px[q+1]=col(px[q]); q+=2; p+=1
                if bits[p-1]=='0' or q>=end: break
            last=-1; continue
        last=k; z=0
        while bits[p]=='1': z+=1; p+=1
        p+=1; l=(1<<z)+(int(bits[p:p+z],2) if z else 0); p+=z
        d=(2 if px[q-1]==px[q-2] else 4) if k==0 else (W,2*W,W-1,W+1)[k-1]
        for _ in range(2*l):
            if q>=end: break
            px[q]=px[q-d]; q+=1
    return np.frombuffer(bytes(px[W*2:W*2+N]),np.uint8).reshape(H,W),pal
