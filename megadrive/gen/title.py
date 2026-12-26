"""Intro ZUN Soft, ecran-titre, menu, selection du personnage et salle de musique -> src/title_data.* ; couleurs pleines (voir nuances.py)."""
import sys; sys.dont_write_bytecode=True
import os,re
ROOT=os.path.dirname(os.path.dirname(os.path.abspath(__file__))); sys.path[:0]=[os.path.join(ROOT,'gen'),os.path.join(ROOT,'..','extraction')]
from nuances import *; from gfx98 import *; from PIL import Image
words=lambda t:[int(''.join('%X'%v for v in r),16) for r in t]
def cdg(f):
    b=rd(f,'D1'); u=lambda o:b[o]|b[o+1]<<8; ps,w,h,n,l=u(0),u(2),u(4),b[10],b[11]; o=16; r=[]
    for i in range(n):
        a=c=None
        if l in(1,2): a=np.unpackbits(np.frombuffer(b[o:o+ps],np.uint8)).reshape(h,w)[::-1]; o+=ps
        if l in(0,1): c=planar(b[o:o+4*ps],w,h)[::-1]; o+=4*ps
        r.append((a,c))
    return r
class Bank:
    def __init__(s): s.t=[]; s.i={}
    def add(s,t):
        k=t.astype(np.uint8).tobytes()
        if k not in s.i: s.i[k]=len(s.t); s.t.append(t)
        return s.i[k]
def amap(b,im,a): return [b.add(im[y*8:y*8+8,x*8:x*8+8])|int(a[y,x])<<13 for y in range(im.shape[0]//8) for x in range(im.shape[1]//8)]
def near(x,pals,mask=None):                                    # palettes deja fixees
    H,W=x.shape[0]//8,x.shape[1]//8; T=x.reshape(H,8,W,8,3).transpose(0,2,1,3,4)@MET.T; e=[(((T[...,None,:]-p[1:]@MET.T)**2).sum(-1)) for p in pals]
    a=np.stack([q.min(-1).sum((2,3)) for q in e]).argmin(0); im=np.zeros((H*8,W*8),int)
    for y in range(H):
        for x_ in range(W): im[y*8:y*8+8,x_*8:x_*8+8]=e[a[y,x_]][y,x_].argmin(-1)+1
    if mask is not None: im[~mask]=0
    return im,a
def grain(x,amp=9,seuil=7):                                    # demi-paliers : damier tres leger, seulement la ou la teinte varie lentement
    p=np.pad(x,((3,3),(3,3),(0,0)),'edge'); v=np.stack([p[3+dy:p.shape[0]-3+dy,3+dx:p.shape[1]-3+dx] for dy in(-3,0,3) for dx in(-3,0,3)]); flat=(v.max(0)-v.min(0)).max(2)<seuil
    flat&=(x@MET[0])<110; yy,xx=np.indices(flat.shape); return x+np.where(flat,np.where((yy+xx)&1,amp,-amp),0)[...,None]
def flou(x,m,s):                                               # flou gaussien limite au masque
    r=int(s*2.5); k=np.exp(-np.arange(-r,r+1)**2/(2*s*s)); f=lambda q:np.apply_along_axis(lambda v:np.convolve(np.pad(v,r,'edge'),k,'valid'),0,np.apply_along_axis(lambda v:np.convolve(np.pad(v,r,'edge'),k,'valid'),1,q)); w=f(m.astype(float)); return np.stack([f(x[...,c]*m)/np.maximum(w,1e-6) for c in range(3)],2)
PAL=lambda p:[md(c) for c in p]
# ---------- ZUN Soft
im,p=pi(rd('ZUN00.PI','D1')); z=Bank(); qi,qa,qp=quant(lisse(INV(reduce(LIN(p)[im],224,320))),1,fixed=[(0,0,0)]); zmap=amap(z,qi,qa); zpal=[PAL(qp[0])]
fire=[]
for names in(('ZUN02','ZUN04'),('ZUN01','ZUN03')):
    c=[]
    for n,(h,w,sz) in zip(names,((9,8,16),(18,16,24))):
        f,_,_=bfnt(rd(n+'.BFT','D1')); fp=p      # palette de ZUN00.PI : celle des .BFT est la meme, ses octets dans l'ordre B, R, G
        for q in f:
            cov=reduce((q>0).astype(float)[...,None],h,w)[...,0]; col=INV(reduce(LIN(fp)[q]*(q>0)[...,None],h,w)/np.maximum(cov,.01)[...,None]); o=np.zeros((sz,sz,3)); m=np.zeros((sz,sz),bool); y0,x0=(sz-h)//2,(sz-w)//2; o[y0:y0+h,x0:x0+w]=col; m[y0:y0+h,x0:x0+w]=cov>.4; c.append((o,m,sz))
    big=np.zeros((24,24*len(c),3)); bm=np.zeros(big.shape[:2],bool)
    for i,(o,m,sz) in enumerate(c): big[:sz,i*24:i*24+sz]=o; bm[:sz,i*24:i*24+sz]=m
    qi,_,qp=quant(big,1,mask=bm,fixed=[tuple(int(v) for v in p[15])]); zpal.append(PAL(qp[0])); fire+=[qi[y:y+8,i*24+x:i*24+x+8] for i,(o,m,sz) in enumerate(c) for x in range(0,sz,8) for y in range(0,sz,8)]
# ---------- titre : trois palettes, l'indice 1 est partout la couleur du fond de la sphere qui roule
im,p=pi(rd('OP1.PI','JP/D1' if os.path.exists(ROOT+'/../extraction/data/JP/D1/OP1.PI') else 'D1')); x=lisse(INV(reduce(LIN(p)[im],224,320))); fond=CUBE[((CUBE-p[1])**2).sum(1).argmin()]
w=np.ones((224,320),np.float32); w[100:222,10:150]=2; w[155:216,236:292]=2; w[(x[...,0]>170)&(x[...,0]-x[...,2]>28)&(x[...,1]-x[...,2]>4)&(x[...,0]-x[...,1]<75)]*=6      # Reimu, sphere, peau
rang=np.zeros((28,40),bool); rang[27]=True                      # mode shadow : cases sombres = priorite basse ; la rangee du texte d'aide reste claire
qi,qa,qs,qp,_=quantSH(grain(x,4),3,[fond],seuil=150,poids=w,normal=rang,init=quant(grain(x),3,fixed=[fond])[1],ban=(CUBE[:,1]>=CUBE[:,0]-1)&(CUBE[:,1]>CUBE[:,2]+1)); print('cases sombres',int(qs.sum()))
ti=Bank(); flat=ti.add(np.ones((8,8),int)); tmap=[t|(0 if s else 0x8000) for t,s in zip(amap(ti,qi,qa),qs.ravel())]; print('titre',len(ti.t),'tuiles',len({md(c) for q in qp for c in q[1:]}),'couleurs'); vue=[renduSH(qi,qa,qs,qp)]
omap=[]
for k in range(8):
    im,_=pi(rd('OP2%c.PI'%(65+k),'D1')); f=np.zeros((72,320,3))+p[1]; f[4:64]=INV(reduce(LIN(p)[im],60,320)); oi,oa=near(f,qp); omap+=[t|0x8000 for t in amap(ti,oi,oa)]
tpal=[PAL(q) for q in qp]; mix=lambda c,b,k:md(np.array(b)*(1-k)+np.array(c)*k)
P1=np.array(p,float); ramp=lambda c:[mix(c,P1[1],k) for k in(.4,.72,1)]
trois=lambda c:[md((0,0,36)),mix(c,(0,0,36),.6),md(c)]            # contour sombre, demi-teinte, lettre
mpal=[0]+trois((146,146,255))+trois((255,219,219))+trois((182,73,182))+[0]*5+[md((182,182,255))]
# ---------- libelles du menu : 48x9, quatre niveaux de couverture ; curseur
import police; from PIL import ImageDraw,ImageFont
def ligne(t):                                                  # texte en police etroite dessinee au pixel (gen/police.py) : lisible a 320 x 224, au contraire des lettres de l'original reduites de moitie
    o=np.zeros((8,sum(police.glyphe(c)[0]+1 for c in t)-1),bool); x=0
    for c in t:
        w,g=police.glyphe(c)
        for i in range(w): o[:,x+i]=[v>>(7-i)&1 for v in g]
        x+=w+1
    return o
def bord(m): q=np.pad(m,1); return np.any([q[1+a:1+a+m.shape[0],1+b:1+b+m.shape[1]] for a in(-1,0,1) for b in(-1,0,1)],0)
G12={chr(int(m[1])):[(10-int(m[5])-int(m[3])+i,int(l[:2],16)>>max(int(m[4]),0)) for i,l in enumerate(m[6].split())] for m in re.finditer(r'ENCODING (\d+)\n(?:.*\n){2}BBX (\d+) (\d+) (-?\d+) (-?\d+)\nBITMAP\n((?:[0-9A-F]+\n)*)ENDCHAR',open(ROOT+'/gen/fonts/k8x12.bdf').read())}
lab=[]; NOMSM=['Start','Extra Start','HiScore','Music Room','Option','Quit','Rank','Player','Bomb','Music','S.E.','Easy','Normal','Hard','Lunatic','FM(26)','FM(86)','MIDI','off','Beep','FM','Reset','TurboMode','Slow Mode','']+list('0123456789')+['Language','English','Fran\u00e7ais','Espa\u00f1ol','Portugu\u00eas','\u65e5\u672c\u8a9e']
for t in NOMSM:                                                # 0 a 34 : libelles de SFT2/SFT1.CD2 ; 35 a 40 absents de l'original
    m=np.zeros((16,48),bool)
    if t and ord(t[0])>255:
        for i,c in enumerate(t):
            for r_,v in G12[c]: m[2+r_,12+i*8:20+i*8]=[v>>(7-b_)&1 for b_ in range(8)]
    elif t: o=ligne(t); assert o.shape[1]<=48,(t,o.shape); x0=(48-o.shape[1])//2; m[4:12,x0:x0+o.shape[1]]=o
    q=np.where(m,3,np.where(bord(m),1,0)); lab+=[q[y:y+8,x:x+8] for x in range(0,48,8) for y in(0,8)]
cur=np.zeros((16,32,3)); cm=np.zeros((16,32),bool)
for i,(a,c) in enumerate(cdg('CAR.CD2')): cov=reduce(a.astype(float)[...,None],9,16)[...,0]; cur[3:12,i*16:i*16+16]=INV(reduce(LIN(p)[c]*a[...,None],9,16)/np.maximum(cov,.01)[...,None]); cm[3:12,i*16:i*16+16]=cov>.4
ci,_,cp=quant(cur,1,mask=cm,n=4); ci=np.where(ci>0,ci+9,0); mpal[10:14]=PAL(cp[0])[1:5]; ctiles=[ci[y:y+8,x:x+8] for i in(0,16) for x in(i,i+8) for y in(0,8)]
# ---------- selection : fond en degrade (4 couleurs communes) et quatre portraits a 11 couleurs propres
im,p=pi(rd('SLB1.PI','D1')); trait=(im==3)|(im==2); big=flou(LIN(p)[im],~trait,14); x=INV(reduce(np.where(trait[...,None],LIN(p)[im],big),224,320)); lig=reduce(trait.astype(float)[...,None],224,320)[...,0]>.3
u=INV(reduce(big,224,320)); u=np.where(lig[...,None],np.array(p[3],float),u); NOIR=(0,0,0); PEAU=[(255,219,182),(219,182,146)]
sous=np.zeros((28,40),bool)                                     # mode shadow : sous les portraits le fond est toujours en cases sombres, pour que les portraits non choisis (sprites sans priorite) le soient aussi
for a_,b_ in((8,27),(136,27),(80,125),(200,125)): sous[b_//8:-(-(b_+90)//8),a_//8:(a_+112)//8]=True
g=min((quantSH(grain(u,q_),1,[NOIR],n=4,graine=0,sombre=sous,seuil=s_) for q_ in(5,) for s_ in(60,90,128,255)),key=lambda t:t[4]); si,sa,ss,sp_,_=g; FOND=[tuple(int(v) for v in t) for t in sp_[0][1:5]]; print('fond de la selection',FOND,'cases sombres',int(ss.sum()))
sb=Bank(); smap=[t|(0 if s else 0x8000) for t,s in zip(amap(sb,si,sa),ss.ravel())]; vue.append(renduSH(si,sa,ss,sp_)); print('selection',len(sb.t),'tuiles')
INK=[(15,(0,16,108,115)),(15,(0,122,224,160)),(15,(0,140,224,125)),(13,(0,0,88,130))]; BGC=[(4,5),(8,9),(10,11),(14,15)]; spal=[]; stl=[]; spj=[]; stj=[]
G12={}                             # versions japonaises : meme dessin, textes de SL0x.CDG d'origine en police 8x12
for m in re.finditer(r'ENCODING (\d+)\n(?:.*\n){2}BBX (\d+) (\d+) (-?\d+) (-?\d+)\nBITMAP\n((?:[0-9A-F]+\n)*)ENDCHAR',open(ROOT+'/gen/fonts/k8x12.bdf').read()): G12[chr(int(m[1]))]=[(10-int(m[5])-int(m[3])+i,int(l[:2],16)>>max(int(m[4]),0)) for i,l in enumerate(m[6].split())]
JT=[((8,18,'博麗靈夢'),(8,31,'巫女さん'),(2,56,'自動追尾タイプ')),((66,10,'霧雨魔理沙'),(62,26,'魔法使いさん'),(55,61,'前方集中タイプ')),((80,10,'魅魔'),(80,28,'悪霊'),(55,49,'高速連射タイプ')),((18,17,'幽香'),(18,31,'妖怪'),(3,52,'広範囲タイプ'))]
def tuiles(q): return [q[y_:y_+8,x_:x_+8] for ry in(0,32,64) for rx in(0,32,64,96) for x_ in range(rx,min(rx+32,112),8) for y_ in range(ry,ry+32,8)]
TXT=[((0,30,11,'Eternal'),(0,30,20,'Shrine Maiden'),(0,30,36,'Reimu Hakurei'),(0,30,54,'Homing Type')),
     ((0,86,8,'Magician of'),(0,86,17,'Red Dreams'),(0,86,30,'Marisa'),(0,86,39,'Kirisame'),(-1,56,56,'Forward'),(-1,56,65,'Concentrated'),(-1,68,74,'Type')),
     ((0,89,5,'Charming'),(0,89,15,'Evil Spirit'),(0,89,30,'Mima'),(-1,65,50,'High-Speed'),(1,110,60,'Type')),
     ((0,29,5,'Beauty of'),(0,27,14,'Everlasting'),(0,29,23,'Darkness'),(0,29,37,'Yuuka Kazami'),(-1,4,55,'Wide-Range'),(-1,6,64,'Type'))]      # alignement (-1 gauche, 0 centre, 1 droite), x, y ; le nom de Marisa sur deux lignes, faute de place
ENCRE=[((255,255,255),(0,0,0)),((255,255,255),(0,0,0)),((0,0,182),None),((182,0,0),(255,255,255))]      # lettre, contour
def ecrit(qi,qp,k):                                            # lettres posees apres la reduction des couleurs : aucun pixel intermediaire
    m=np.zeros((96,112),bool)
    for al,x,y,t in TXT[k]: o=ligne(t); w=o.shape[1]; x-=(0 if al<0 else w if al else w//2); assert 0<=x and x+w<=112,(t,x,w); m[y:y+8,x:x+w]|=o
    T_=np.array(qp[0][1:],float); i=[1+int((((T_-np.array(c,float))@MET.T)**2).sum(1).argmin()) for c in ENCRE[k] if c]; print('texte',k,[tuple(int(v) for v in qp[0][j]) for j in i])
    if len(i)>1: qi[bord(m)]=i[1]
    qi[m]=i[0]
def pose(y,jp,k):                # palette 0 : couleurs 1 a 4 du fond ; palette 3 : 14 et 15 interdites aux sprites en mode shadow ; k=4 (verrouille) : les deux a la fois
    f=np.zeros((96,112,3)); f[:90]=grain(y,7,6); m=np.zeros((96,112),bool); m[:90]=True; qi,_,qp=quant(f,1,fixed=(FOND if k in(0,4) else [NOIR])+([] if k==4 else PEAU[:1] if k==3 and not jp else PEAU)+([ENCRE[k][0]] if k<4 and not jp else []),mask=m,n=13 if k>2 else 15,ban=((219,219,182),))
    if k<3:                      # sprites des palettes 0 a 2 : la couleur 14 n'est jamais assombrie par la console, on y met la plus sombre (a l'eclat pres, invisible)
        nl_=5 if k==0 else 1; j=min(range(nl_,len(qp[0])),key=lambda n_:sum(int(v) for v in qp[0][n_])); L_=[tuple(int(v) for v in c) for c in qp[0]]
        if len(L_)>14: L_[14],L_[j]=L_[j],L_[14]; qp=[L_]; t_=qi.copy(); qi[t_==14]=j; qi[t_==j]=14; print('couleur 14 du portrait',k,L_[14])
    if jp: vue2.append(rendu(qi,np.zeros((12,14),int),qp))
    return qi,qp
vue2=[]
from collections import deque
for k in range(4):
    c=cdg('SL0%d.CDG'%k)[0][1]; ink,(y0,x0,x1,y1)=INK[k]; box=np.zeros(c.shape,bool); box[y0:y1,x0:x1]=True; bg=np.isin(c,BGC[k]); n=reduce(bg.astype(float)[...,None],160,224)
    q=np.pad(bg.astype(float),5,'edge'); part=sum(q[5+dy:165+dy,5+dx:229+dx] for dy in range(-5,6) for dx in range(-5,6))/121
    tx=np.zeros(c.shape,bool); ok=box&(c==ink); seen=np.zeros(c.shape,bool)                         # lettres : petites taches de la couleur du texte dans la zone du texte
    for y in range(160):
        for x_ in range(224):
            if ok[y,x_] and not seen[y,x_]:
                d=deque([(y,x_)]); seen[y,x_]=True; s=[]
                while d:
                    a,b=d.popleft(); s.append((a,b))
                    for e,f in((a+1,b),(a-1,b),(a,b+1),(a,b-1),(a+1,b+1),(a-1,b-1),(a+1,b-1),(a-1,b+1)):
                        if 0<=e<160 and 0<=f<224 and ok[e,f] and not seen[e,f]: seen[e,f]=True; d.append((e,f))
                ys=[t[0] for t in s]; xs=[t[1] for t in s]
                if len(s)>=(6 if k<2 else 3) and max(ys)-min(ys)<=22 and max(xs)-min(xs)<=24: 
                    for t in s: tx[t]=True
    sur=(part>.80)&bg&~tx; zone=box&(~bg|tx)&(part+0>.35); src=LIN(p)[c]; fl=flou(src,sur,7 if k!=1 else 6); f2=flou(src,sur,18); w=flou(sur[...,None].repeat(3,2).astype(float),np.ones(c.shape,bool),5)[...,:1]; w=np.clip(w*8,0,1); fl=fl*w+f2*(1-w); near_t=np.pad(tx,2); near_t=np.any([near_t[2+a:162+a,2+b:226+b] for a in range(-2,3) for b in range(-2,3)],0)
    out=np.where((sur|near_t)[...,None],fl,src); y=INV(reduce(out,90,112)); y=lisse(y,22,1); cov=np.clip(reduce(tx.astype(float)[...,None],90,112)*1.9,0,1); yj=y.copy()
    for x0_,y0_,s in JT[k]:
        for i,ch in enumerate(s):
            for r_,v in G12[ch]:
                for b_ in range(8):
                    if v>>(7-b_)&1 and 0<=x0_+i*8+b_<112: yj[y0_+r_,x0_+i*8+b_]=p[(15,15,8,7)[k]]
    qj,pj=pose(yj,1,k); spj.append(PAL(pj[0])); stj+=tuiles(qj)
    qi,qp=pose(y,0,k); ecrit(qi,qp,k); spal.append(PAL(qp[0])); vue.append(rendu(qi,np.zeros((12,14),int),qp))
    stl+=[qi[y_:y_+8,x_:x_+8] for ry in(0,32,64) for rx in(0,32,64,96) for x_ in range(rx,min(rx+32,112),8) for y_ in range(ry,ry+32,8)]
    # marque Cleared!! d'origine a l'echelle 1:1 (64x16), contour noir ajoute ; posee dans les 64x24 du bas du portrait (rangees 72 a 95, l'image s'arrete a 90)
    a,cl=cdg('SLCL.CDG')[0]; a=a.astype(bool); em=np.zeros((24,64),bool); em[4:19,:]=a[1:16]; co=np.zeros((24,64),int); co[4:19,:]=cl[1:16]
    v_=np.pad(em,1); v_=np.any([v_[1+a_:25+a_,1+b_:65+b_] for a_ in(-1,0,1) for b_ in(-1,0,1)],0)
    for nom_,pal_ in(('clr',qp[0]),('clrj',pj[0])):      # le portrait japonais a sa propre palette
        T_=np.array(pal_[1:],float); pr_={n_:1+int((((T_-np.array(p[n_],float))@MET.T)**2).sum(1).argmin()) for n_ in(6,7,15)}
        ei=np.where(em,np.vectorize(lambda n_:pr_.get(n_,1))(co),np.where(v_,1+int(T_.sum(1).argmin()),0)); globals().setdefault(nom_,[]).extend([ei[y_:y_+8,x_:x_+8] for y_ in(0,8,16) for x_ in range(0,64,8)])
# personnage verrouille pour l'Extra : SL04.CDG, la consigne (illisible a cette taille) est reecrite dans la langue choisie
c=cdg('SL04.CDG')[0][1].copy(); c[142:]=1; yl=INV(reduce(LIN(p)[c],90,112)); lkt=[]; lkp=[]
for L_ in(('Beat the normal','stages first...'),("Finissez d'abord",'le jeu normal...'),('Termina primero','el juego normal...'),('Termine primeiro','o jogo normal...'),('Try to','Normal Stage...')):
    im8=Image.new('1',(112,90)); dr=ImageDraw.Draw(im8); dr.fontmode='1'; f8=ImageFont.truetype('C:/Windows/Fonts/tahoma.ttf',11)
    for i,s in enumerate(L_): assert dr.textlength(s,f8)<=110,s; dr.text((110-dr.textlength(s,f8),62+i*12),s,1,f8)
    y=np.where(np.asarray(im8)[...,None],np.array(p[15],float),yl); qi,qp=pose(y,1,4); lkt+=tuiles(qi); lkp+=PAL(qp[0])
# ---------- titres de la salle de musique (le reste : gen/salle.py)
T=['Peaceful Romancer']; NOMS=['Ghostly and Beautiful Tales...','Dream Express','Magic Square','Dimension of Reverie','Spiritual Heaven','Romantic Children','Plastic Mind','Maple Wise','Forbidden Magic','Crimson Maiden ~ Crimson D...','Treacherous Maiden ~ Judas...','The Last Judgement','Doll of Misery',"World's End",'Legendary Illusion ~ Inf...','Alice in Wonderland','The Grimoire of Alice','Shinto Shrine','Endless','Eternal Paradise','Mystic Dream','Peaceful Romancer',"Soul's Resting Place"]
# ---------- ecriture
def arr(t_,n,v,f,per=16): return f'const {t_} {n}[{len(v)}] = {{\n'+''.join('  '+','.join(f%q for q in v[i:i+per])+',\n' for i in range(0,len(v),per))+'};\n'
tw=lambda T:[w for t in T for w in words(t)]; fl=lambda P:[v for q in P for v in q]
import pack; LK=[]; LO=[]; lkw=tw(lkt)
for i in range(0,len(lkw),1344): LO.append(len(LK)); LK+=pack.u16s(pack.pack(lkw[i:i+1344]))
D=[('u32','zun_tiles',tw(z.t),'0x%08X',8),('u16','zun_map',zmap,'0x%04X'),('u32','fire_tiles',tw(fire),'0x%08X',8),('u16','zun_pal',fl(zpal),'0x%04X'),
 ('u32','ti_tiles',tw(ti.t),'0x%08X',8),('u16','ti_map',tmap,'0x%04X'),('u16','ti_roll',omap,'0x%04X'),('u16','ti_pal',fl(tpal+[mpal]),'0x%04X'),('u32','menu_tiles',tw(lab),'0x%08X',8),('u32','cur_tiles',tw(ctiles),'0x%08X',8),
 ('u32','sel_tiles',tw(sb.t),'0x%08X',8),('u16','sel_map',smap,'0x%04X'),('u32','sel_pic',tw(stl),'0x%08X',8),('u32','sel_clear',tw(clr),'0x%08X',8),('u32','sel_clearj',tw(clrj),'0x%08X',8),('u32','sel_picj',tw(stj),'0x%08X',8),('u16','sel_palj',fl(spj),'0x%04X'),('u16','sel_lock',LK,'0x%04X'),('u16','sel_lockoff',LO,'%d'),('u16','sel_lockpal',lkp,'0x%04X'),('u16','sel_pal',fl(spal),'0x%04X')]
with open(ROOT+'/src/title_data.c','w') as f:
    f.write('// GENERE par gen/title.py - ne pas editer\n#include "title_data.h"\n')
    for g in D: f.write(arr(*g))
    f.write('const char* const mus_title_name[23] = {%s};\n'%','.join('"%2d  %s"'%(i+1,n) for i,n in enumerate(NOMS)))
with open(ROOT+'/src/title_data.h','w') as f:
    f.write(f'// GENERE par gen/title.py\n#pragma once\n#include <genesis.h>\n#define N_ZUN {len(z.t)}\n#define N_FIRE {len(fire)}\n#define N_SELBG {len(sb.t)}\n')
    for g in D: f.write(f'extern const {g[0]} {g[1]}[{len(g[2])}];\n')
    f.write('extern const char* const mus_title_name[23];\n')
print('total',sum(len(g[2])*(4 if g[0]=='u32' else 2) for g in D)//1024,'Ko'); assert 16+len(sb.t)+4*168+32+2<1424
if len(sys.argv)>1:
    O=Image.new('RGB',(5*230,2*200)); [O.paste(Image.fromarray(v).resize((224,192),0),(i%5*230,(i//5)*200)) for i,v in enumerate(vue2[:4]+vue2[4:])]; O.save(sys.argv[1]+'2.png')
    O=Image.new('RGB',(1320,960),(60,60,60)); pos=[(0,0,2),(660,0,2),(0,460,2),(230,460,2),(460,460,2),(690,460,2),(0,660,1),(330,660,1)]
    for v,(a,b,k) in zip(vue,pos): O.paste(Image.fromarray(v).resize((v.shape[1]*k,v.shape[0]*k),0),(a,b))
    O.save(sys.argv[1])
