"""Bombes de TH05 : illustrations plein ecran BB0-BB3.CDG, volets BB0.BB, etoiles, rayons, disques et coeurs -> src/bomb_data.c/.h
python gen/bombs.py [apercu.png]"""
import numpy as np,sys,os
from PIL import Image
ROOT=os.path.dirname(os.path.dirname(os.path.abspath(__file__))); sys.path.insert(0,ROOT+'/../extraction')
from gfx98 import rd,mpn,bfnt
P98=mpn(rd('ST00.MPN'))[1]; RGB=P98.astype(float); W=np.array([.30,.59,.11])**.5
rest=[i for i in range(2,16) if i not in(4,5,15)]; ORD=[0,1]+rest+[4,5,15]; LUT=np.zeros(16,int)      # palette 0 du jeu, comme perm(4,5,15) dans th05.py
for m,c in enumerate(ORD): LUT[c]=m
def cdg(n):
    b=rd(n); w=lambda o:b[o]|b[o+1]<<8; ps,Wd,H=w(0),w(2),w(4); return sum(np.unpackbits(np.frombuffer(b[16+ps*i:16+ps*(i+1)],np.uint8)).reshape(H,Wd)[::-1].astype(int)<<i for i in range(4))
def mat(n,N):
    m=np.zeros((n,N)); s=N/n
    for i in range(n):
        for j in range(int(i*s),min(N,int(np.ceil((i+1)*s)))): m[i,j]=min(j+1,(i+1)*s)-max(j,i*s)
    return m/m.sum(1,keepdims=True)
def scale(im,h,w,pen):
    a=np.einsum('ij,jkc->ikc',mat(h,im.shape[0]),np.einsum('ij,kjc->kic',mat(w,im.shape[1]),RGB[im])); return (((a[:,:,None]-RGB[None,None,1:])*W)**2).sum(-1).__add__(pen[1:]).argmin(-1)+1
POS=[(48,0,15),(80,0,1),(32,48,1),(64,0,14)]; MAXT=464; out=[]; prev=[]
def tiles(im):
    T=[]; idx={}; mp=np.zeros((28,28),int)
    for y in range(28):
        for x in range(28):
            t=im[y*8:y*8+8,x*8:x*8+8]
            if (t==t[0,0]).all(): mp[y,x]=-1-LUT[t[0,0]]; continue        # tuile systeme unie
            for hf in(0,1):
                for vf in(0,1):
                    u=t[:,::-1] if hf else t; u=u[::-1] if vf else u; k=u.astype(np.uint8).tobytes()
                    if k in idx: mp[y,x]=idx[k]|hf<<11|vf<<12; break
                else: continue
                break
            else: idx[t.astype(np.uint8).tobytes()]=len(T); mp[y,x]=len(T); T.append(t.copy())
    return T,mp
def isole(im):                                                             # efface les points isoles des semis (poudre)
    p=np.pad(im,1,'edge'); n=[p[1+a:p.shape[0]-1+a,1+b:p.shape[1]-1+b] for a in(-1,0,1) for b in(-1,0,1) if a or b]; same=sum((q==im).astype(int) for q in n)
    maj=np.array([[np.bincount([int(q[y,x]) for q in n]).argmax() for x in range(im.shape[1])] for y in range(im.shape[0])]); return np.where(same==0,maj,im)
for k,(x,y,fond) in enumerate(POS):
    im=cdg(f'BB{k}.CDG'); c=np.full((384,384),fond,int); c[8+y:8+y+im.shape[0],x:x+im.shape[1]]=im
    if k==2:                                                               # colonne blanche bordee de rouge, au-dessus et au-dessous de l'image
        for a,b in((0,56),(328,384)): c[a:b,176:208]=15; c[a:b,177]=c[a:b,206]=7; c[a:b,176]=c[a:b,207]=6
    else: c[:8]=c[8]; c[376:]=c[375]
    pen=np.full(16,1e9); pen[np.unique(c)]=0; s=scale(c,224,224,pen); n=0
    while True:
        T,mp=tiles(s)
        if len(T)<=MAXT: break
        n+=1; s0=s; s=isole(s)
        if (s==s0).all():                                                  # encore trop : les tuiles les plus proches d'une couleur unie deviennent unies
            g=[]
            for ty in range(28):
                for tx in range(28):
                    t=s[ty*8:ty*8+8,tx*8:tx*8+8]; b=np.bincount(t.ravel(),minlength=16)
                    if b.max()<64: g.append(((((RGB[t]-RGB[b.argmax()])*W)**2).sum(),ty,tx,int(b.argmax())))
            for _,ty,tx,v in sorted(g)[:max(1,(len(T)-MAXT)//2)]: s[ty*8:ty*8+8,tx*8:tx*8+8]=v
    print('bombe',k,len(T),'tuiles, passes',n); out.append((T,mp)); prev.append(P98[s])
def word(t): return [int(''.join('%X'%v for v in r),16) for r in t]
def quad(im): return [im[y:y+8,x:x+8] for x in range(0,im.shape[1],8) for y in range(0,im.shape[0],8)]
shape=lambda n:(mat(32,64)@(bfnt(rd(n))[0][0]>0).astype(float)@mat(32,64).T)>.45
star=shape('BOMB0.BFT'); heart=shape('BOMB3.BFT'); c=lambda v:int(LUT[v])
ov=[quad(np.where(star,c(7),0))+quad(np.where(star,c(6),0)),[],[],quad(np.where(heart,c(15),0))]
for h in(7,6,5,4,3,2):                                                     # rayon de Marisa : bleu, bleu clair, coeur blanc ; 16x32
    r=[c(15) if d<h-2 else c(9) if d<h-1 else c(8) if d<h else 0 for d in(int(abs(x-7.5)) for x in range(16))]; ov[1]+=quad(np.array([r]*32))
yy,xx=np.mgrid[0:32,0:32]-15.5; d=np.hypot(xx,yy)
for r in(14,8): ov[1]+=quad(np.where(d<r,c(15),0))
def trait(x0,y0,x1,y1):                                                    # cercles de Reimu : morceau d'arc entre deux bords d'une case, 4 positions par bord ; le reste par miroir
    im=np.zeros((8,8),int); n=24
    for t in range(n+1): im[min(7,int(y0+(y1-y0)*t/n)),min(7,int(x0+(x1-x0)*t/n))]=c(9)
    return im
for a in range(4):
    for b in range(4): ov[0].append(trait(2*a+1,0,0,2*b+1))                # haut -> gauche
for a in range(4):
    for b in range(4): ov[0].append(trait(2*a+1,0,2*b+1,8))                # haut -> bas
for a in range(4):
    for b in range(4): ov[0].append(trait(0,2*a+1,8,2*b+1))                # gauche -> droite
yy,xx=np.mgrid[0:8,0:8]                                                    # Mima : bord d'un disque selon les coins couverts (haut gauche, haut droit, bas gauche, bas droit)
for m in range(1,15):
    v=[(m>>i)&1 for i in range(4)]; u,w=(xx+.5)/8,(yy+.5)/8; f=(v[0]*(1-u)+v[1]*u)*(1-w)+(v[2]*(1-u)+v[3]*u)*w; ov[2].append(np.where(f>.5,c(15),0))
bb=np.unpackbits(np.frombuffer(rd('BB0.BB'),np.uint8).reshape(16,32,4),axis=2)[:,:23,:24]; msk=[sum(int(bb[k,min(22,y*24//28),x*24//28])<<(31-x) for x in range(28)) for k in range(16) for y in range(28)]
G=[('u32',f'bomb_tiles{k}',[w for t in T for w in word(LUT[t])]) for k,(T,m) in enumerate(out)]+[('u16',f'bomb_map{k}',[0x10000+int(v) if v<0 else int(v) for v in np.pad(m,((0,4),(0,4)),constant_values=-1-c(1)).ravel()]) for k,(T,m) in enumerate(out)]+[('u32',f'bomb_fx{k}',[w for t in q for w in word(t)]) for k,q in enumerate(ov)]+[('u32','bomb_mask',msk)]
BASE=654
def fin(n,d):
    if not n.startswith('bomb_map'): return d
    return [(0x10000-v-1) if v>=0x8000 and v>0x1FFF else (v&0x1800)|(BASE+(v&0x7FF)) for v in d]
RG=[]; RO=[]                                                                # cercles de Reimu : 17 rayons, centre sur un coin de case ; cases du quart bas-droit (colonne, rangee, tuile), le reste par miroir
for t in range(17):
    r=(4+8*t)*7/12; RO.append(len(RG)//3); q=lambda v:min(3,max(0,int(v)>>1)); at=lambda v:(r*r-v*v)**.5 if v<r else None
    for j in range(int(r)//8+1):
        for i in range(int(r)//8+1):
            x0,y0=i*8,j*8; T=at(y0); D=at(y0+8); L=at(x0); Q=at(x0+8); T,D=[None if v is None or not x0<=v<x0+8 else q(v-x0) for v in(T,D)]; L,Q=[None if v is None or not y0<=v<y0+8 else q(v-y0) for v in(L,Q)]
            if T is None and Q is None: continue
            if T is not None: k=T*4+L if L is not None else 16+T*4+(D or 0)
            else: k=32+L*4+Q if L is not None else 0x1800|(3-(D or 0))*4+3-Q
            RG+=[i,j,k]
RO.append(len(RG)//3); G+=[('u16','bomb_ring',RG),('u16','bomb_ring_off',RO)]
with open(ROOT+'/src/bomb_data.c','w') as f:
    f.write('// GENERE par gen/bombs.py\n#include "bomb_data.h"\n')
    for t,n,d in G: d=fin(n,d); f.write(f'const {t} {n}[{len(d)}] = {{\n'+'\n'.join(' '+','.join(('0x%08X' if t=='u32' else '%d' if t=='u8' else '0x%04X')%v for v in d[i:i+12])+',' for i in range(0,len(d),12))+'\n};\n')
with open(ROOT+'/src/bomb_data.h','w') as f:
    f.write('// GENERE par gen/bombs.py\n#pragma once\n#include <genesis.h>\n'+''.join(f'extern const {t} {n}[{len(d)}];\n' for t,n,d in G))
print('effets',[len(q) for q in ov])
if len(sys.argv)>1: Image.fromarray(np.hstack(prev).astype(np.uint8)).resize((1792,448),0).save(sys.argv[1])
