"""Convertit les donnees de TH05 (../extraction) -> src/gfx_data.* (niveaux 1 a 6 et Extra)."""
import numpy as np,sys,os
from PIL import Image
ROOT=os.path.dirname(os.path.dirname(os.path.abspath(__file__))); X=os.path.join(ROOT,'..','extraction'); sys.path.insert(0,X)
from gfx98 import bfnt,mpn,rd
import std as stdmod
B=lambda n:bfnt(rd(n))[0]
mpnT,P98=mpn(rd('ST00.MPN')); RGB=P98.astype(float)
# ---------- palettes : chaque palette MD contient les 15 couleurs PC-98 ; les emplacements 13-15 servent aux boulettes
def perm(c13,c14,c15,first=1):          # renvoie LUT[idx98]->idxMD et la liste idxMD->idx98
    if c14 is None: raise ValueError
    rest=[i for i in range(1,16) if i not in(c13,c14,c15)]; rest.remove(first); order=[0,first]+rest+[c13,c14,c15]
    lut=[0]*16
    for md,c in enumerate(order): lut[c]=md
    return np.array(lut),order
L=[perm(4,5,15),perm(6,7,15),perm(8,9,15),perm(9,13,15)]
def md(c): r,g,b=[int(round(int(v)*7/255)) for v in c]; return (b<<9)|(g<<5)|(r<<1)
pal=[md(P98[c]) for l,o in L for c in o]
assert L[1][1][10]==L[2][1][10] and pal[26]==pal[28] and pal[42]==pal[44]
for k in(1,2): L[k][0][L[k][1][12]]=10      # emplacements 10 et 12 : meme teinte sur la console ; le 12 des palettes 1 et 2 sert aux valeurs affichees : jaune (couleur 11) et blanc
pal[28]=md(P98[11]); pal[44]=0xEEE
for i in(*range(1,13),15): pal[48+i]=0xEEE      # palette 3 : tout blanc sauf 13 et 14 (petites boulettes) ; un sprite dessine avec elle devient une silhouette, comme une cible touchee dans TH05
# ---------- mise a l'echelle : moyenne ponderee puis couleur PC-98 la plus proche
W=np.array([.30,.59,.11])**.5
PEN=np.zeros(16)                      # penalite des couleurs interdites, voir propre()
def propre(im,h,w,**k):               # reduction limitee aux couleurs presentes dans l'image d'origine (pas de vert dans un tablier blanc)
    PEN[:]=1e9; PEN[np.unique(im[im>=0])]=0; r=scale(im,h,w,**k); PEN[:]=0; return r
def near(rgb): d=(((rgb[...,None,:]-RGB[None,None,1:])*W)**2).sum(-1)+PEN[1:]; return d.argmin(-1)+1
def scale(im,h,w,trans=True,cov=.45,allow0=False):
    H,Wd=im.shape; g=np.gcd(H,h); k=np.gcd(Wd,w); up=im.repeat(h//g,0).repeat(w//k,1); a=up.reshape(h,H//g,w,Wd//k).transpose(0,2,1,3).reshape(h,w,-1)
    m=(a>0) if trans else np.ones_like(a,bool); c=RGB[a]*m[...,None]; n=m.sum(-1); rgb=c.sum(2)/np.maximum(n,1)[...,None]
    if trans: r=near(rgb); r[n<cov*a.shape[-1]]=0; return r
    d=(((rgb[...,None,:]-RGB[None,None,:])*W)**2).sum(-1)+PEN; return d.argmin(-1)
def center(im,h,w): o=np.zeros((h,w),int); y=(h-im.shape[0])//2; x=(w-im.shape[1])//2; o[y:y+im.shape[0],x:x+im.shape[1]]=im; return o
def grid(h,w): y,x=np.mgrid[0:h,0:w]; return x+.5-w/2,y+.5-h/2
def spr_tiles(im): return [im[y:y+8,x:x+8] for x in range(0,im.shape[1],8) for y in range(0,im.shape[0],8)]
def words(t): return [int(''.join('%X'%v for v in r),16) for r in t]
# ---------- boulettes pre-decalees (moteur inchange)
def bullet(k):
    x,y=grid(8,8); r=np.hypot(x,y); b=np.zeros((8,8),int)
    if k==0: b[r<2.75]=13; b[r<2.0]=14; b[r<1.5]=15
    if k==1: b[r<3.7]=13; b[r<2.9]=14; b[r<2.3]=15
    if k==2: b[r<3.7]=13; b[r<2.6]=0; b[r<2.2]=15          # cerclee : anneau, vide, boule blanche
    return b
BASE=16; tiles=[]; tidx={}
def add_tile(t,tidx=tidx,tiles=tiles):
    for hf in(0,1):
        for vf in(0,1):
            u=t[:,::-1] if hf else t; u=u[::-1] if vf else u; k=u.astype(np.uint8).tobytes()
            if k in tidx: return tidx[k],hf,vf
    tidx[t.astype(np.uint8).tobytes()]=len(tiles); tiles.append(t); return len(tiles)-1,0,0
tab=[]; nk=3
for k in range(nk):
    b=bullet(k); ent=[]
    for sy in range(8):
        for sx in range(8):
            c=np.zeros((16,16),int); c[sy:sy+8,sx:sx+8]=b
            for ty,tx in((0,0),(0,8),(8,0),(8,8)): t=c[ty:ty+8,tx:tx+8]; ent.append(add_tile(t) if t.any() else None)
    tab.append(ent)
table=[0 if e is None else 0x8000|(p<<13)|(e[2]<<12)|(e[1]<<11)|(BASE+e[0]) for k in range(nk) for p in range(4) for e in tab[k]]
half=len(table)
for i in range(0,half,4):
    c=[table[i+j]!=0 for j in range(4)]; t,b,l,r=c[0]or c[1],c[2]or c[3],c[0]or c[2],c[1]or c[3]
    table+=[((1 if t and b else 0 if t else 2)*3+(1 if l and r else 0 if l else 2))*40,table[i-i%256]&0x7FFF,0,0]
open(ROOT+'/src/gfx_data_asm.h','w').write('// GENERE par gen/th05.py\n#define BTAB2 %d\n'%(half*2))
defs=[]; prev={}
def put(n,frames,p): defs.append((n,BASE+len(tiles),len(spr_tiles(frames[0])))); prev[n]=(frames,p); tiles.extend(L[p][0][t] for f in frames for t in spr_tiles(f))
# ---------- sprites residents
chars=['REIMU','MARI','MIMA','YUKA']; c16=[B(n+'16.BFT') for n in chars]
S16=lambda im:center(scale(im,12,12),16,16)
CHR=[[S16(c[i]) for i in(0,1,2,3,6)] for c in c16]; put('SHOT',CHR[0][:4],1); put('POD',CHR[0][4:],1)      # tuiles du personnage choisi, rechargees au debut du niveau
def dirs(m,alt=None): return [scale(m[b+i],8,8,cov=.3) for b in(52,68,84,116) for i in range(9)]    # 0 a 90 degres, le reste en miroir
mkx=B('ST06_16.BFT'); DIR=[[u for u in dirs(np.concatenate([np.zeros((36,16,16),int),q]))] for q in(B('MIKO16.BFT'),mkx)]
def las(i):
    x,y=grid(16,16); a=i*np.pi/16; d=np.abs(y*np.cos(a)-x*np.sin(a)); l=np.abs(x*np.cos(a)+y*np.sin(a)); r=np.zeros((16,16),int); L=8.4; r[(d<2.1)&(l<L)]=13; r[(d<1.5)&(l<L)]=14; r[(d<.8)&(l<L)]=15; return r
put('DIR',DIR[0],2); LASB=BASE+len(tiles); tiles+=[t for i in range(9) for t in spr_tiles(las(i))]; T_DIR0=defs[-1][1]
dtab=[]
for k in range(8):
    for i in range(32):
        d=i&15 if k<2 else i; t,f=((d,0) if d<=8 else (16-d,0x800) if d<=16 else (d-16,0x1800) if d<=24 else (32-d,0x1000))
        pl,base=(2,T_DIR0+k*9) if k<4 else (k-4,LASB); dtab+=[0x8000|pl<<13|f|(base+(t if k<4 else t*4)),(k>3)|(((0 if k<4 else 1)<<2)|(2 if k in(0,3) else 0 if k==1 else 1 if k==2 else k-4))<<9]
# ---------- memes boulettes en tuiles du plan A, au pas de 4 pixels : quand il n'y a plus de sprite, elles gardent leur forme. Une famille = 75 tuiles au plus
def shift4(im,T,I):
    r=[]
    for oy in(0,4):
        for ox in(0,4):
            c=np.zeros((16,16),int); c[oy:oy+8,ox:ox+8]=im
            for y,x in((0,0),(0,8),(8,0),(8,8)):
                t=c[y:y+8,x:x+8]; r.append((lambda a:0x8000|a[2]<<12|a[1]<<11|a[0])(add_tile(t,I,T)) if (t>0).sum()>1 else 0)
    return r
orient=lambda im,f:im[::-1 if f&0x1000 else 1,::-1 if f&0x800 else 1]
def quart(d): return (d,0) if d<=8 else (16-d,0x800) if d<=16 else (d-16,0x1800) if d<=24 else (32-d,0x1000)
KT=[]; KM=[]
for q in DIR:
    for k in range(4):
        T=[]; I={}; M=[]; petits=0
        for i in range(32): t,f=quart(i&15 if k<2 else i); M+=shift4(orient(q[k*9+t],f),T,I)
        while len(T)>75:                                       # une tuile de trop : la plus vide disparait
            j=min(range(len(T)),key=lambda n:(T[n]>0).sum()); T.pop(j); M=[0 if v and v&0x7FF==j else v-1 if v and v&0x7FF>j else v for v in M]
        KT.append(T+[np.zeros((8,8),int)]*(75-len(T))); KM+=[v|2<<13 if v else 0 for v in M]
LM=[]                                                         # laser 16x16 : quatre tuiles par orientation
for k in range(4):
    for i in range(32):
        t,f=quart(i); c=[0,2,1,3]; c=[c[j^(1 if f&0x800 else 0)^(2 if f&0x1000 else 0)] for j in range(4)]; LM+=[0x8000|k<<13|f|(LASB+t*4+j) for j in c]
art=lambda t:np.array([[{'.':0,'o':13,'x':14,'X':15}[c] for c in l] for l in t.split()])
FIX=[art('...XX... ..oXXo.. .xoXXox. XXXXXXXX XXXXXXXX .xoXXox. ..oXXo.. ...XX...'),art('...XX... ...XX... XXXxxXXX .XxxxxX. ..XxxX.. .XxxxxX. .XXooXX. XX....XX')]; T=[]; I={}; FM=[]     # croix et etoile
for q,im in enumerate(FIX): FM+=[v|(2,3)[q]<<13 if v else 0 for v in shift4(im,T,I)]
T_FIX=1998; FT=T; assert T_FIX+len(T)<=2048; FM=[v+T_FIX if v else 0 for v in FM]
dtab+=[v for q in(0,1) for v in [FM[q*16],0]*32]
print('boulettes orientees en tuiles :',[len({v&0x7FF for v in KM[k*512:k*512+512] if v}) for k in range(8)],'croix, etoile',len(T))
def hitbox(f):
    x,y=grid(16,16); r=np.hypot(x,y); im=np.zeros((16,16),int)
    if f==1: im[(r<8)&(r>=4.6)]=1; im[(r<7.4)&(r>=5.4)]=11
    if f==2: im[(r<6.8)&(r>=3.4)]=1; im[(r<6.2)&(r>=4.4)]=15
    im[r<3.7]=1; im[r<2.9]=7 if f<2 else 11; im[r<1.9]=15; return im
put('HITBOX',[hitbox(f) for f in range(3)],1)
mk=B('MIKO16.BFT'); put('ITEM',[S16(mk[i]) for i in(0,1,2,3,4,5,6)],1)    # P, points, reve, S, bombe, 1UP, pleine puissance
# explosions d'origine : grand anneau (MIKOD, 48x48, une image), ennemi detruit (MIKO32, 8 images dont 4 residentes), petit anneau (16x16), points des anneaux de charge
kill=[center(propre(f,20,20),24,24) for f in B('MIKO32.BFT')[:8]]; put('BOOM',[center(propre(B('MIKOD.BFT')[0],28,28),32,32)],1)
tiles.extend(L[2][0][t] for f in kill[:4] for t in spr_tiles(f)); tiles.extend(L[1][0][t] for t in spr_tiles(center(propre(mk[128],10,10,cov=.3),16,16)))
gd=np.array([[0,0,0,0,0,0,0,0]]+[[0,0,1,1,1,0,0,0]]+[[0,1,1,1,1,1,0,0]]*3+[[0,0,1,1,1,0,0,0]]+[[0]*8]*2); tiles.extend(gd*k for k in(13,9,8,3,2)); tiles.extend([np.zeros((8,8),int)]*3)
def rond5(f): im=center(propre(f,38,38,cov=.3),40,40); return [t for a in(im[:32,:32],im[:32,32:],im[32:,:32],im[32:,32:]) for t in spr_tiles(a)]      # cercle magique du premier mini-boss : 4x4, 1x4, 4x1 et 1x1 tuiles
x,y=grid(16,16); r=np.hypot(x,y); beam=np.zeros((16,16),int); beam[r<5]=13; beam[r<3.8]=15; put('BEAM',[beam],2)
x,y=grid(8,8); r=np.hypot(x,y); dot=np.zeros((8,8),int); dot[r<3]=8; dot[r<2]=9; dot[r<1.1]=15; put('DOT',[dot],2)
en=B('ST00.BFT'); put('ENEMY',[scale(f,24,24) for f in en],2)              # 28 images ; la zone sert aux portraits pendant le dialogue
# etoiles filantes du niveau 2 : une seule couleur, animee dans la palette 0
def star(f):
    x,y=grid(8,8); return np.where(np.hypot(x,y)<(1.2,1.6,2.4,3.4)[f],5,0)
put('STAR',[star(f) for f in range(4)],0)
resident=len(tiles)
# ---------- sprites charges a la volee
def crop(im,h,w): y=(im.shape[0]-h)//2; return im[y:y+h]
plr=[scale(f,36,24)[2:34] for n in chars for f in B(n+'.BFT')]
big=lambda n:[scale(f,48,48) for f in B(n)]
sara=big('ST00.BB1')
def cdg(n):
    b=rd(n); w=lambda o:b[o]|b[o+1]<<8; ps,Wd,H,cnt,lay=w(0),w(2),w(4),b[10],b[11]; o=16; r=[]
    pl=lambda o:np.unpackbits(np.frombuffer(b[o:o+ps],np.uint8)).reshape(H,Wd)[::-1].astype(int)
    for k in range(cnt):
        al=np.ones((H,Wd),int)
        if lay==1: al=pl(o); o+=ps
        im=sum(pl(o+ps*i)<<i for i in range(4)); o+=4*ps; r.append(np.where(al>0,im,-1))
    return r
def face(im):                       # 128x128 -> 64x64 ; la couleur 0 opaque devient violet fonce
    im=np.where(im==0,2,im); return scale(np.where(im<0,0,im),64,64)
kao=[[face(f) for f in cdg('KAO%d.CD2'%i)] for i in range(4)]
def face_tiles(im,p): return [L[p][0][t] for (y,x) in((0,0),(0,32),(32,0),(32,32)) for t in spr_tiles(im[y:y+32,x:x+32])]
def quad(im,p): return [L[p][0][t] for (y,x) in((0,0),(0,24),(24,0),(24,24)) for t in spr_tiles(im[y:y+24,x:x+24])]
# ---------- effets : nuages d'apparition (bleus ; la palette 1 les rend rouges), etincelles, impacts des tirs. 47 tuiles, la place d'un ancien logo
E0=len(tiles); m32=B('MIKO32.BFT')
def rond(im,n,w): y,x=np.nonzero(im); m=center(scale(im[y.min():y.max()+1,x.min():x.max()+1],n,n),w,w)>0; q=np.pad(m,1); d=q[:-2,1:-1]&q[2:,1:-1]&q[1:-1,:-2]&q[1:-1,2:]; return np.where(m&d,15,np.where(m,8,0))      # coeur blanc, bord net
CL=[rond(m32[8+i],n,w) for i,(n,w) in enumerate(((19,24),(16,16),(14,16),(10,16)))]+[rond(B('MIKO16.BFT')[112+i],n,8) for i,n in((1,8),(2,7),(3,6))]
put('CLOUD',[CL[0]],2)
for f in CL[1:]: tiles.extend(L[2][0][t] for t in spr_tiles(f))
sk=np.array(Image.open(X+'/ref/ReC98/th02/sprites/sparks.bmp').convert('L'))>127
put('SPARK',[center(scale(np.where(sk[:,8*i:8*i+8],12,0),6,6,cov=.3),8,8) for i in(0,1,2,3,7)],1)      # les images 4 a 6 repetent 1 a 3
HIT=[[propre(c[i],8,8,cov=.3) for i in range(8,16)] for c in c16]; put('HIT',HIT[0],1)
m16=B('MIKO16.BFT'); put('DECAY',[propre(m16[120+i],8,8,cov=.25) for i in range(4)],2)      # boulettes effacees : petites, puis grandes
for i in range(4): tiles.append(L[1][0][propre(m16[124+i],8,8,cov=.25)])
assert len(tiles)-E0<=47; tiles.extend([np.zeros((8,8),int)]*(47-(len(tiles)-E0)))
# ---------- niveaux
def bgidx(t): return L[0][0][t]
def sparse(im,h,w):                 # reduction pour les ciels etoiles : la moyenne effacerait les points isoles
    H,Wd=im.shape; o=np.ones((h,w),int); lum=RGB@np.array([.30,.59,.11])+RGB.max(1)*.3
    for y in range(h):
        for x in range(w):
            b=im[y*H//h:max(y*H//h+1,-(-(y+1)*H//h)),x*Wd//w:max(x*Wd//w+1,-(-(x+1)*Wd//w))].ravel(); v=b[b!=1]
            if len(v)>=2 or (len(v) and lum[v].max()>120) or (len(v) and (x*7+y*5)%4==0): o[y,x]=v[np.argmax(lum[v])]
    return o
def dialog(b,solo=False):          # solo : dialogues du niveau 4 apres la chute d'une des deux soeurs (la musique change au milieu)
    out=[]; cur=[]; i=0; side=0; face=[15,15]; lines=[]; buf=None; parts=[]; mus=0      # mus=0x40 : la musique du boss demarre a cette page ; 0x20, 0x10 : eclair blanc avant (progressif, immediat) ; visages : joueur + boss * 16, 15 = aucun
    def flush():
        nonlocal lines,buf,mus
        if buf is not None: lines.append(buf)
        buf=None; l=[q.strip() for q in lines if q.strip()]; lines=[]
        if l:
            cur.append((side|mus,face[0]|face[1]<<4,'\n'.join(l) if l[0] in('Gatekeeper','Makai Person','Witch of Death','Black Witch','White Witch','Makai Maid','The Goddess of Makai') or 'Gatekeeper' in l[0] else ' '.join(l))); mus=0
    def endpart():
        nonlocal cur; flush(); parts.append(cur); cur=[]
    i=b[0]|b[1]<<8
    while i<len(b):
        c=b[i]
        if c==0xFF:
            flush(); n=b[i+1] if i+1<len(b) else 0xFF; i+=2
            if n==0xFF: endpart(); face=[15,15]
            elif n==5 and solo: i=b.index(0,i)+1; mus=0x40
            elif n==5: i=b.index(0,i)+1; endpart(); face=[15,15]
            elif n==9: mus|=0x20 if b[i] else 0x10; i=b.index(b'\x0a',i)+2; side=1
            else: side=n
        elif c in(0,1): side=c; i+=1
        elif c==5: mus|=0 if b[i+1]==0x24 else 0x40; i=b.index(0,i)+1       # $ : silence
        elif c==2: face[side]=min(b[i+1],15); i+=2
        elif c in(0x0c,0x0e): i+=2
        elif c==0x0d:
            if buf is not None: lines.append(buf)
            buf=''; i+=1
        elif c==0x0b: 
            if buf is not None: lines.append(buf)
            buf=None; i+=1
        elif 0x81<=c<=0x9f: buf=(buf or '')+chr(ord(b[i:i+2].decode('cp932'))-0xFEE0); i+=2
        else: buf=(buf or '')+chr(c); i+=1
    return parts
def wrap(s,n=19):
    r=[]
    for para in s.split('\n'):
        l=''
        for w in para.split():
            if len(l)+len(w)+1>n: r.append(l); l=w
            else: l=(l+' '+w).strip()
        r.append(l)
    return r
VX0=72; TPC=25
def cel(v): y,xb=divmod(int(v),80); return (y//16)+((xb-VX0)//2)*TPC      # image n rangee en colonnes dans la VRAM hors champ
common=len(tiles)
def hexa():                      # fond d'Alice (Extra) : 22 hexagrammes concentriques, 11 couleurs qui tournent dans la palette 0 (emplacements 2 a 12)
    im=np.zeros((224,224),int); c=111.5
    def pt(x,y,k):
        a,b=int(np.floor(x)),int(np.floor(y))
        for u,v in((a,b),(223-a,223-b)):
            if 0<=u<224 and 0<=v<224: im[v,u]=k
    for i in range(1,23):
        R=i*8.75; k=2+(i-1)%11; w=lambda q:(c+R*np.cos(2*np.pi*(3*i+q)/256),c+R*np.sin(2*np.pi*(3*i+q)/256))
        for j in range(3):                                           # l'autre triangle vient de la symetrie centrale
            (x0,y0),(x1,y1)=w(j*256/3),w((j+1)*256/3); n=int(max(abs(x1-x0),abs(y1-y0)))+1
            for s in range(n+1): pt(x0+(x1-x0)*s/n+.5,y0+(y1-y0)*s/n+.5,k)
        for s in range(int(R*7)): pt(c+R*np.cos(s/R/7*np.pi)+.5,c+R*np.sin(s/R/7*np.pi)+.5,k)
    ti={}; tl=[]; m=np.zeros((32,32),int)
    for ty in range(28):
        for tx in range(28):
            t=im[ty*8:ty*8+8,tx*8:tx*8+8]
            if t.any(): k,h,v=add_tile(t,ti,tl); m[ty,tx]=k+1+(h<<11)+(v<<12)
    return im,tl,m
def stage(n,bkh,starry,white=0,box=0,mix=False,mpnf=None,top=0):    # top : rangees noires au-dessus de l'image ; mpnf : tuiles d'un autre niveau.
    # mix : tuiles presque noires reduites comme un ciel etoile ; sous l'image du boss, noir au lieu de la couleur 0
    # white : rangees noires au-dessus de l'image du boss
    f='ST%02d'%n; mt,pn=mpn(rd(mpnf or f+'.MPN')); RGB[0]=pn[0]; ti=dict(tidx); tl=[]; g={}
    def add(t):
        k,h,v=add_tile(t,ti,Off(tl)); return k,h,v
    class Off(list):                # numerotation a la suite des tuiles communes
        def __init__(s,l): s.l=l
        def __len__(s): return common+len(s.l)
        def append(s,t): s.l.append(t)
    small=[(np.zeros((8,8),int) if not t.any() else sparse(t,8,8)) if starry else (propre if mix else scale)(t,8,8,trans=False) if not(mix and (t==1).mean()>.9) else sparse(t,8,8) for t in mt]
    def tent(i,hf): k,h,v=add(bgidx(small[i])); return (v<<12)|((h^hf)<<11)|(BASE+k)
    m=np.frombuffer(rd(f+'.MAP')[8:],np.uint16).reshape(-1,5,32)[:,:,:24]; t,sec,spd,sc,waves,_=stdmod.load(rd(f+'.STD')); rows=[]
    for s in range(len(m)):
        for r in range(5):
            if s not in sec: rows.append([0]*32); continue
            c=[cel(v) for v in m[s,r]]; rows.append([tent(i,1) for i in(c[1],c[0])]+[tent(i,0) for i in c]+[tent(i,1) for i in(c[23],c[22])]+[0]*4)
    bk=cdg(f+'BK.CDG')[0] if n<6 else np.zeros((8,8),int); bk=np.where(bk<0,0,bk); bs=(sparse if starry else lambda *a:(propre if mix else scale)(*a,trans=False))(bk,bkh,224); bs=np.vstack([np.ones((white,224),int),bs]); bt={}; bl=[]; bmap=np.zeros((32,32),int)
    if mix: bs=np.vstack([np.ones((top,224),int),bs,np.ones((224-bkh-top,224),int)])
    if box: bs=np.ones((224,224),int); bs[32:32+box,36:36+box]=sparse(bk,box,box)    # image carree au centre d'un fond noir
    for ty in range(28 if box or mix else (white+bkh)//8):
        for tx in range(28):
            q=bgidx(bs[ty*8:ty*8+8,tx*8:tx*8+8]).astype(np.uint8); k=q.tobytes()
            if not q.any(): continue
            if k not in bt: bt[k]=len(bl); bl.append(q)
            bmap[ty,tx]=bt[k]+1
    if n==6: bs,bl,bmap=hexa()
    code=[]; off=[]
    for q in sc: off.append(len(code)); code+=list(q)
    wv=[(fr,)+e[:5] for fr,gr in waves for e in gr]
    return dict(n=n,tl=tl,rows=rows,bl=bl,bmap=bmap,code=code,off=off,wv=wv,sec=sec,spd=spd,dl=dialog(rd('_DM%02d.TX2'%n)),pal0=md(pn[0]),faces=[face(q) for q in cdg('BSS%d.CD2'%n)],small=small,bs=bs,m=m)
ST=[stage(0,128,False),stage(1,112,True),stage(2,96,False,128),stage(3,112,False,box=152),stage(4,112,False,mix=True),stage(5,112,False,mix=True,mpnf='ST04.MPN',top=64),stage(6,8,False)]
ST[0]['boss']=sara; ST[1]['boss']=big('ST01.BB1'); ST[1]['mid']=big('ST01.BMT'); ST[1]['en']=[scale(f,24,24) for f in B('ST01.BFT')]
ST[2]['boss']=big('ST02.BB1'); ST[2]['mid']=big('ST02.BMT'); ST[2]['en']=[scale(f,24,24) for f in B('ST02.BFT')]
def shield(a,b): im=scale(np.hstack([a,b]),12,76); return center(im,16,80)
bb3=B('ST02.BB3'); pup=[scale(f,24,24) for f in B('ST02.BB2')]; sh=[shield(bb3[i],bb3[i+1]) for i in(0,2,4)]     # poupees d'Alice puis bouclier (3 etapes, 4x2+4x2+2x2 tuiles)
ST[2]['extra']=[t for f in pup for t in spr_tiles(f)]+[t for f in sh for t in spr_tiles(f)]
# niveau 4 : Mai (16 images) puis Yuki (16) ; rubans du duo (9 directions x 2 couleurs), puis boules de neige et de feu des combats seuls
g=ST[3]; g['boss']=big('ST03.BB1')+big('ST03.BB2'); g['mid']=big('ST03.BMT'); g['en']=[scale(f,24,24) for f in B('ST03.BFT')]
ch=np.unpackbits(np.frombuffer(rd('LS00.BB'),np.uint8)).reshape(-1,32,32).astype(int); rub=[scale(ch[i]*c,24,24,cov=.35) for c in(9,11) for i in range(9)]; ball=[scale(f,24,24) for f in B('ST03.BB3')]
g['extra']=[t for f in rub+ball for t in spr_tiles(f)]; d=[p for i,p in enumerate(g['dl'])][:4]; e=[]
for i in range(4): e+=[d[i],[]]
for q in('_DM09.TX2','_DM08.TX2'): e+=dialog(rd(q),True)[:8]
g['dl']=e; assert len(e)==24
# niveau 5 : 9 directions d'epee (0 a 90 degres, les autres en miroir) puis 4 images de disparition ; ennemis 208-211 jamais utilises
g=ST[4]; g['boss']=[propre(f,48,48) for f in B('ST04.BB1')]; g['mid']=[propre(f,48,48) for f in B('ST04.BMT')]; g['en']=[propre(f,24,24) for f in B('ST04.BFT')[:28]]
b2=B('ST04.BB2'); epee=[propre(b2[i],24,24) for i in[*range(9),32,33,34,35]]; g['extra']=[t for f in epee for t in spr_tiles(f)]
# niveau 6 : ennemis du niveau 5 ; trainees jaunes (9 directions), puis boules (2 couleurs, 2 inutilisees, 4 images de disparition)
g5=ST[5]; g5['boss']=[propre(f,48,48) for f in B('ST05.BB1')]; g5['en']=g['en']; orb=[propre(f,24,24) for f in B('ST05.BB4')]; g5['extra']=[t for f in rub[9:]+orb for t in spr_tiles(f)]
d=g5['dl'][:4]; g5['dl']=[p for q in d for p in(q,[])]; assert len(d)==4 and all(d)
# Extra : 40 images d'ennemis (les 12 dernieres dans une zone a part), trainees jaunes, halo d'Alice (une image a la fois), pointe et corps des flammes
gx=ST[6]; gx['boss']=[propre(f,48,48) for f in B('ST06.BB1')]; gx['mid']=[propre(f,48,48) for f in B('ST06.BMT')]; gx['en']=[propre(f,24,24) for f in B('ST06.BFT')]; halo=[scale(f,48,48,cov=.2) for f in B('ST06.BB2')]
fl=B('ST06_16.BFT')[132]; gx['extra']=[t for f in rub[9:] for t in spr_tiles(f)]+[np.zeros((8,8),int)]*36+spr_tiles(fl)+[np.where(fl[:8,:8]>0,fl[:8,:8],7)]
# Shinki ailee (blanc, violet) et ville en feu : dessinees par le plan B, une seule image chargee a la fois
def plan(im,r0,c0):
    t={}; l=[]; m=[0]*1024
    for ty in range(im.shape[0]//8):
        for tx in range(im.shape[1]//8):
            q=bgidx(im[ty*8:ty*8+8,tx*8:tx*8+8]).astype(np.uint8); k=q.tobytes()
            if not q.any(): continue
            if k not in t: t[k]=len(l); l.append(q)
            m[(r0+ty)*32+c0+tx]=t[k]+1
    return l,m
aile=[propre(np.hstack(B('ST05.BB%d'%i)[:4]),72,192) for i in(2,3)]
sv=RGB[0].copy(); RGB[0]=(0x60,0,0); ville=propre(np.where(cdg('ST05BK2.CDG')[0]<0,0,cdg('ST05BK2.CDG')[0]),72,224,trans=False); RGB[0]=sv
PLANS=[plan(aile[0],0,2),plan(aile[1],0,2),plan(ville,19,0)]; print('ailes et ville',[len(l) for l,m in PLANS])
T_STAGE=BASE+common; BB=T_STAGE+max(len(g['tl']) for g in ST); total=BB+max([len(g['bl']) for g in ST]+[len(l) for l,m in PLANS])
print(f'communes {T_STAGE}/1424, decors',[len(g['tl']) for g in ST],'fonds de boss',[len(g['bl']) for g in ST],'dynamique a',total)
# ---------- interface (zone libre de la memoire video) : valeurs a deux chiffres 3x5, barres, symboles
D35=['111101101101111','010110010010111','111001111100111','111001111001111','101101111001001','111100111001111','111100111101111','111001001001001','111101111101111','111101111001111']
def pair(a,b):
    g=np.zeros((8,8),int)
    for d,x in((a,0),(b,4)):
        if d is None: continue
        for i,c in enumerate(D35[d]):
            if c=='1': g[1+i//3,x+i%3]=12
    q=np.pad(g>0,1); near=q[:-2,1:-1]|q[2:,1:-1]|q[1:-1,:-2]|q[1:-1,2:]; return np.where(g>0,g,np.where(near,1,0))
pic=lambda s:np.array([[int(c,16) for c in l] for l in s.split()])
ui=[pair(n//10,n%10) for n in range(100)]+[pair(None,n) for n in range(10)]
# ---------- ecriture
def arr(t_,n,v,f,per=16): return f'const {t_} {n}[{len(v)}] = {{\n'+''.join('  '+','.join(f%q for q in v[i:i+per])+',\n' for i in range(0,len(v),per))+'};\n'
tw=lambda T:[w for t in T for w in words(t)]
sin=[int(round(256*np.sin(2*np.pi*i/256))) for i in range(320)]
# lasers pleins : troncons de 24 pixels, un quart de tour, epaisseur 5 (bord 13, coeur 15) puis trait fin, memes calculs que beam() dans main.c
SN=lambda a:int(round(256*np.sin(a*np.pi/128))); BT=[]; BO=[]
for W5,q in[(w,q) for w in(5,1) for q in range(65)]:
    c,s=SN(q+64),SN(q); st=q>=32; big,sm=(s,c) if st else (c,s); k=(sm<<8)//big; e=((W5<<8)+(big>>1))//big; n=(((24*k)>>8)+e+7)>>3; im=np.zeros((24,n*8),int); rim=0 if e<3 else 1 if e<7 else 2
    for y in range(24): x=(y*k)>>8; im[y,x:x+e]=15; im[y,x:x+rim]=13; im[y,x+e-rim:x+e]=13 if rim else 15
    BO.append(len(BT)); BT+=spr_tiles(im if st else im.T)
print('lasers :',len(BT)*32,'octets')
G=[('u32','ui_tiles',tw(ui),'0x%08X',8),('u32','beam_tiles',tw(BT),'0x%08X',8),('u16','beam_off',BO,'%d',16),('u32','gfx_tiles',tw(tiles),'0x%08X',8),('u32','player_tiles',tw([L[1][0][t] for f in plr for t in spr_tiles(f)]),'0x%08X',8),
 ('u32','face_tiles',tw([t for k in kao for f in (k+[k[-1]])[:5] for t in face_tiles(f,1)]),'0x%08X',8),
 ('u32','chr_tiles',tw([L[1][0][t] for c in CHR for f in c for t in spr_tiles(f)]),'0x%08X',8),('u32','hit_tiles',tw([L[1][0][f] for c in HIT for f in c]),'0x%08X',8),('u32','dir_tiles',tw([L[2][0][f] for q in DIR for f in q]),'0x%08X',8),('u16','dir_tab',dtab[:512]+[0]*64+dtab[512:],'0x%04X',16),('u32','dirk_tiles',tw([L[2][0][f] for q in KT for f in q]),'0x%08X',8),('u16','dirk_map',KM,'0x%04X',16),('u16','las_map',LM,'0x%04X',16),('u32','fix_tiles',tw(FT),'0x%08X',8),('u16','fix_map',FM,'0x%04X',16),
 ('u16','bullet_tab',table,'0x%04X',12),('s16','sin_tab',sin,'%d',16),('u16','pal_data',pal,'0x%04X',16)]
for i,(l,m) in enumerate(PLANS): G+=[('u32','plan_tiles%d'%i,tw(l),'0x%08X',8),('u16','plan_map%d'%i,[BB+v-1 if v else 0 for v in m[(0,0,19)[i]*32:][:288]],'0x%04X',16)]      # neuf rangees occupees sur 32
G+=[('u32','kill_tiles',tw([L[2][0][t] for f in kill[4:] for t in spr_tiles(f)]),'0x%08X',8),('u32','rond_tiles',tw([L[2][0][t] for f in B('ST00.BMT')[4:8] for t in rond5(f)]),'0x%08X',8)]
# eclaboussure des objets (8 quarts de cercle de 32 points), puis selon le niveau : disque plein et cercle d'Alice (bords choisis selon les coins couverts) et fil du bouclier, ou quarts de disque de Shinki
def quart(n,f): yy,xx=np.mgrid[0:n*8,0:n*8]+.5; return spr_tiles(f(xx,yy))
def eclat(r,n):
    im=np.zeros((n*8,n*8),int)
    for i in range(8): t=(i*8+4)*np.pi/128; im[int(r*np.sin(t)),int(r*np.cos(t))]=15
    return spr_tiles(im)
SPL=[t for i in range(8) for t in eclat(max(1.17*(2*i+.5),1),1 if i<4 else 2 if i<7 else 3)]; assert len(SPL)==25
fil=np.zeros((8,8),int); fil[2]=14
def anneau(r): return lambda x,y:np.where((np.hypot(x,y)<r)&(np.hypot(x,y)>=r-1.1),15,0)
def plein(r): return lambda x,y:np.where(np.hypot(x,y)<r,15,0)
MIR=[]; MIO=[]                                                             # 17 images : le cercle, puis seize disques de plus en plus petits ; quarts de n x n tuiles, 5x5 decoupe en 4x4, 1x4, 4x1 et 1x1
for f in [anneau(37.3)]+[plein(37.3-(4*i+1)*7/12) for i in range(16)]:
    r=37.3 if not MIO else 37.3-(4*(len(MIO)-1)+1)*7/12; n=int(np.ceil(r/8)); yy,xx=np.mgrid[0:n*8,0:n*8]+.5; q=f(xx,yy); MIO.append(len(MIR))
    MIR+=spr_tiles(q) if n<5 else [t for a in(q[:32,:32],q[:32,32:],q[32:,:32],q[32:,32:]) for t in spr_tiles(a)]
MIO.append(len(MIR)); print('miroir',MIO)
FXS=[t for r,n in((26,4),(21.6,3),(17,3),(12.3,2)) for t in quart(n,lambda x,y:np.where(np.hypot(x,y)<r,15,0))]; assert len(FXS)==38
G+=[('u32','splash_tiles',tw(SPL),'0x%08X',8),('u32','miroir_tiles',tw(MIR+[fil]),'0x%08X',8),('u16','miroir_off',MIO,'%d',18),('u32','disque_tiles',tw(FXS),'0x%08X',8)]
G+=[('u32','aura_spr',tw([t for f in halo for t in quad(f,2)]),'0x%08X',8)]
for i,g in enumerate(ST):
    n=i+1; X8='0x%08X'; X4='0x%04X'
    G+=[('u32','bg_tiles%d'%n,tw(g['tl']),X8,8),('u32','boss_tiles%d'%n,tw(g['bl']),X8,8),('u32','boss_spr%d'%n,tw([t for f in g['boss'] for t in quad(f,2)]),X8,8),('u32','boss_face%d'%n,tw([t for f in g['faces'] for t in face_tiles(f,2)]),X8,8),
        ('u16','bg_rows%d'%n,[v for r in g['rows'] for v in r],X4,16),('u16','boss_map%d'%n,[BB+v-1 if v else 0 for v in g['bmap'].flatten().tolist()]+([(BB+v-1)^0x800 if v else 0 for r in g['bmap'].tolist() for v in r[27::-1]+[0]*4] if i==6 else []),X4,16),('u8','bg_sections%d'%n,g['sec'],'%d',20),('u8','bg_speeds%d'%n,g['spd'],'%d',21),('u8','en_code%d'%n,g['code'],'0x%02X',16),('u16','en_script%d'%n,g['off'],'%d',16)]
    if 'mid' in g: G+=[('u32','mid_spr%d'%n,tw([t for f in g['mid'] for t in quad(f,2)]),X8,8)]
    if 'extra' in g: G+=[('u32','extra_tiles%d'%n,tw([L[2][0][t] for t in g['extra']]),X8,8)]
    if 'en' in g: G+=[('u32','enemy_tiles%d'%n,tw([L[2][0][t] for f in g['en'] for t in spr_tiles(f)]),X8,8)]
with open(ROOT+'/src/gfx_data.c','w') as f:
    f.write('// GENERE par gen/th05.py - ne pas editer\n#include "gfx_data.h"\n')
    for g in G: f.write(arr(*g))
    for n,g in enumerate(ST,1):
        f.write('static const Wave waves%d[] = {\n'%n+''.join('  {%d,%d,%d,%d,%d,%d},\n'%(w[0],w[2],w[3],w[1],w[4],w[5]) for w in g['wv'])+'  {0xFFFF,0,0,0,0,0}\n};\n')
        for i,p in enumerate(g['dl']):
            f.write('static const Page dlg%d_%d[] = {\n'%(n,i))
            for s,fc,tx in p: l=[wrap(q) for q in tx.split('\n')]; assert fc&15 in(0,1,2,3,4,15) and fc>>4 in(0,1,2,3,4,5,15) and max(len(q) for r in l for q in r)<20,p; f.write('  {%d,%d,"%s"},\n'%(s,fc,'\\013'.join('\\n'.join(r) for r in l).replace('"','\\"')))
            f.write('  {0xFF,0,0}\n};\n')
        f.write('static const Page* const dialogs%d[] = {%s};\n'%(n,','.join('dlg%d_%d'%(n,i) for i in range(len(g['dl'])))))
    f.write('const StageData stages[%d] = {\n'%len(ST))
    for n,g in enumerate(ST,1): f.write(f"  {{bg_tiles{n}, boss_tiles{n}, boss_spr{n}, boss_face{n}, {'mid_spr%d'%n if 'mid' in g else '0'}, {'enemy_tiles%d'%n if 'en' in g else 'gfx_tiles + %d'%((dict((q[0],q[1]) for q in defs)['ENEMY']-BASE)*8)}, bg_rows{n}, boss_map{n}, bg_sections{n}, bg_speeds{n}, en_code{n}, en_script{n}, waves{n}, dialogs{n}, {len(g['tl'])}, {len(g['bl'])}, {len(g['en'])*9 if 'en' in g else len(en)*9}, {len(g['sec'])}, {'extra_tiles%d'%n if 'extra' in g else '0'}, {len(g.get('extra',[]))}, 0x{g['pal0']:04X}}},\n")
    f.write('};\n')
with open(ROOT+'/src/gfx_data.h','w') as f:
    f.write('// GENERE par gen/th05.py\n#pragma once\n#include <genesis.h>\ntypedef struct { u16 frame; s16 x, y; u8 script, item, sub; } Wave;\ntypedef struct { u8 side, face; const char* s; } Page;\n')
    f.write('typedef struct { const u32 *bg, *bossBg, *bossSpr, *bossFace, *midSpr, *enemy; const u16 *rows, *bossMap; const u8 *sections, *speeds, *code; const u16* script; const Wave* waves; const Page* const* dialogs; u16 nBg, nBossBg, nEnemy, nSec; const u32* extra; u16 nExtra, pal0; } StageData;\n')
    f.write(f'#define N_UI {len(ui)}\n#define T_UI 1856\n#define T_NUM T_UI\n'); f.write(f'#define GFX_NUM_TILES {len(tiles)}\n#define T_STAGE {T_STAGE}\n#define T_BOSSBG {BB}\n#define PULSE_SLOT {L[0][0][5]}\n#define EDGE1 {L[0][0][9]}\n#define EDGE2 {L[0][0][2]}\n#define EDGE1_HIT 0x{md(P98[14]):04X}\n#define EDGE2_HIT 0x{md(P98[15]):04X}\n#define N_STAGES {len(ST)}\n#define T_DYN {total}\n')
    for n,b,c in defs: f.write(f'#define T_{n} {b}\n')
    for g in G: f.write(f'extern const {g[0]} {g[1]}[{len(g[2])}];\n')
    f.write('extern const StageData stages[];\n')
print('dialogues',[[len(p) for p in g['dl']] for g in ST],'dyn',12+36,'total VRAM',total+48); assert total+48+108<=1424
# ---------- apercu
def rgbim(im): c=P98[im].copy(); return c
sheet=np.zeros((2200,560,3),np.uint8); sheet[:]=(70,40,90); cx=[0,0,0]
def blit(im):
    h,w=im.shape
    if cx[0]+w>560: cx[0]=0; cx[1]+=cx[2]+2; cx[2]=0
    r=sheet[cx[1]:cx[1]+h,cx[0]:cx[0]+w]; k=im>0; r[k]=rgbim(im)[k]; cx[0]+=w+2; cx[2]=max(cx[2],h)
for n,(fr,p) in prev.items():
    for f in fr: blit(f)
for f in plr+[k[0] for k in kao]+[q for g in ST for q in g['boss']+g.get('mid',[])+g.get('en',[])+g['faces']]+pup+sh+rub+ball+epee+aile+orb+[ville]+halo: blit(f)
yy=cx[1]+cx[2]+4; full=np.zeros((yy+440,1960,3),np.uint8); full[:yy,:560]=sheet[:yy]
for i,g in enumerate(ST):
    for j,(q,r) in enumerate([(q,r) for q in((12,9,4,3,1),(9,10,1,2,6),(0,4,8,9,16),(0,1,6,8,9),(0,2,3,7,9),(0,0,0,0,0),(0,3,5,9,16))[i] for r in range(5)]):
        for c in range(24): full[yy+j*8:yy+j*8+8,i*280+c*8:i*280+c*8+8]=rgbim(g['small'][cel(g['m'][q,r,c])])
    full[yy+204:yy+204+len(g['bs']),i*280:i*280+224]=rgbim(g['bs'])
Image.fromarray(full).resize((3920,2*len(full)),0).save(ROOT+'/gen/preview.png')
