"""Generique (STFxx.CDG, STF00.BFT, STF01.BFT) a la moitie exacte de l'original -> src/generique_data.h
Palette de STF00.BFT (octets bleu, rouge, vert) ; textes poses au pixel pres ; trames d'apparition : signes 98 a 9F de gaiji.bmp."""
import os,sys
ROOT=os.path.dirname(os.path.dirname(os.path.abspath(__file__))); sys.path[:0]=[ROOT+'/../extraction',ROOT+'/gen']
import numpy as np; from PIL import Image; from gfx98 import bfnt,rd; from pmd import Song
def cdg(n):
    b=rd(n,'D1'); w=lambda o:b[o]|b[o+1]<<8; ps,w_,h=w(0),w(2),w(4); return sum(np.unpackbits(np.frombuffer(b[16+(k+1)*ps:16+(k+2)*ps],np.uint8)).reshape(h,w_)[::-1].astype(int)<<k for k in range(4))
orb,p,_=bfnt(rd('STF00.BFT','D1')); part=bfnt(rd('STF01.BFT','D1'))[0]; P=np.array([(int(c[1])>>4,int(c[2])>>4,int(c[0])>>4) for c in p],float)
half=lambda a:a.reshape(a.shape[0]//2,2,a.shape[1]//2,2,-1).mean((1,3)); md=lambda c:int(round(c[2]*7/15))<<9|int(round(c[1]*7/15))<<5|int(round(c[0]*7/15))<<1
# ---------- textes : rampe du noir au blanc
C=[(464,192),(528,240),(464,200),(464,176),(464,224)]+[(176,200)]*5+[(176,368)]; R=np.array([P[1],P[7],(P[7]+P[8])/2,P[8],P[9],P[10],P[11],P[12],P[13],P[15]]); st=[]; ix={}; tx=[]; mp=[]
for i,(cx,cy) in enumerate(C):
    a=cdg('STF%02d.CDG'%i); h,w=a.shape; x0,y0=(cx-w//2)//2,(cy-h//2)//2+12; a=half(P[a]); assert x0%8==0
    q=((a[:,:,None]-R[None,None])**2).sum(3).argmin(2)+1; o=np.ones(((y0%8+h//2+7)//8*8,(w//2+7)//8*8),int); o[y0%8:y0%8+h//2,:w//2]=q; o=o[:,:320-x0]
    ys=np.nonzero((o>1).any(1))[0]; r0=ys[0]//8; o=o[r0*8:(ys[-1]//8+1)*8]; H,W=o.shape[0]//8,o.shape[1]//8; tx.append((W,H,x0//8,y0//8+r0,len(mp)))
    for y in range(H):
        for x in range(W):
            t=o[y*8:y*8+8,x*8:x*8+8]; k=t.tobytes()
            if (t==1).all(): mp.append(-1); continue
            if k not in ix: ix[k]=len(st); st.append(t)
            mp.append(ix[k])
# ---------- dessins : 1 noir, 2-9 trainee, 10 blanc, 11 rose, 12 espace
Q=np.array([P[6],P[7],P[8],P[9],P[10],P[11],P[12],P[13],P[15],P[14]]); near=lambda c:2+((Q-c)**2).sum(-1).argmin(-1)
def red(im,seuil):                                    # moitie : couleur la plus proche de la moyenne des points pleins
    n=im.shape[0]//2; r=np.zeros((n,n),int)
    for y in range(n):
        for x in range(n):
            q=im[y*2:y*2+2,x*2:x*2+2].ravel(); q=q[q>0]
            if len(q)>=seuil: c=P[q].mean(0); r[y,x]=1 if c.sum()<8 else near(c)
    return r
t4=lambda im:[im[y:y+8,x:x+8] for x in range(0,im.shape[1],8) for y in range(0,im.shape[0],8)]      # ordre des tuiles d'un sprite
yy,xx=np.mgrid[0:16,0:16]-7.5
disc=lambda r,c:np.where(yy**2+xx**2<=r*r+.3,c,0); spr=[np.full((8,8),1),np.full((8,8),12)]
for f in orb: spr+=t4(red(f,2))
for k in range(8): spr+=t4(disc(1+k,10))
for k in range(8): spr+=t4(disc(8,2+k))
petit=[]
for f in part:
    a=np.zeros((8,8),int); f=f.astype(int); ys,xs=np.nonzero(f); r=np.zeros((4,4),int); w=(P[f]*(f>0)[...,None]).reshape(4,2,4,2,3).sum((1,3))/4
    for y in range(4):
        for x in range(4):
            if w[y,x].max()>=2.5: r[y,x]=near(np.maximum(w[y,x],P[7]))
    petit.append(r)
for r in petit[:6]: a=np.zeros((8,8),int); a[2:6,2:6]=r; spr.append(a)
rng=np.random.RandomState(5)
for g in range(4):                                    # etoiles : trois par dessin de 32x32 ; 0-1 grandes, 2-3 petites
    a=np.zeros((32,32),int)
    for k in range(3): x,y=rng.randint(0,28),k*10+rng.randint(0,8); a[y:y+4,x:x+4]=petit[6+g//2]
    spr+=t4(a)
G=np.asarray(Image.open(ROOT+'/../extraction/ref/ReC98/th05/sprites/gaiji.bmp').convert('L'))>127; cel=lambda i:G[i//16*16:i//16*16+8,i%16*16:i%16*16+8]
mask=[[int(''.join('F' if v else '0' for v in l),16) for l in cel(0x9F-v)] for v in range(7)]
s=Song(os.path.join(ROOT,'..','extraction','data','D1','STAFF.M2')).run(); bars=[int(round(s.time[k*s.bar]*60)) for k in(30,48,76,92,120,172,188,204,220,236)]
pal=[0,0]+[md(c) for c in Q]+[0x0200]+[0]*3; tp=[0,0]+[md(c) for c in R[1:]]+[0]*4+[md(P[13])]; assert len(pal)==len(tp)==16
hx=lambda T:','.join('0x%08X'%int(''.join('%X'%v for v in l),16) for t in T for l in t)
with open(ROOT+'/src/generique_data.h','w') as h:
    h.write('// GENERE par gen/generique.py\ntypedef struct { u8 w, h, x, y; u16 map; } GenText;\n#define N_GENSPR %d\n#define GEN_TX %d\n'%(len(spr),max(w*h_ for w,h_,*_ in tx)))
    h.write('static const u32 gen_spr[] = {%s};\nstatic const u32 gen_tiles[] = {%s};\nstatic const s16 gen_map[] = {%s};\nstatic const u32 gen_mask[7][8] = {%s};\n'%(hx(spr),hx(st),','.join(map(str,mp)),','.join('{'+','.join('0x%08X'%v for v in m)+'}' for m in mask)))
    h.write('static const GenText gen_text[%d] = {%s};\nstatic const u16 gen_bars[10] = {%s};\nstatic const u16 gen_pal[32] = {%s};\n'%(len(tx),','.join('{%d,%d,%d,%d,%d}'%t for t in tx),','.join(map(str,bars)),','.join('0x%04X'%v for v in pal+tp)))
print('generique :',len(spr),'tuiles de sprites,',len(st),'de texte, plus grand',max(w*h_ for w,h_,*_ in tx),bars)
if len(sys.argv)>1:
    K=np.array([[0,0,40]]+[[0,0,0]]+[list(c*17) for c in Q]+[[0,0,60]]+[[0]*3]*3); n=len(spr); im=np.zeros((8*((n+31)//32),256),int)
    for i,t in enumerate(spr): im[i//32*8:i//32*8+8,i%32*8:i%32*8+8]=t
    Image.fromarray(K[im].astype(np.uint8)).resize((1024,im.shape[0]*4),0).save(sys.argv[1])
