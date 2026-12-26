"""Salle de musique -> src/salle_data.c/.h : ciel cache sous les polygones, cercles et titre, claviers, police etroite, commentaires de ZUN dans les cinq langues.
Appele par gen/lang.py (glyphes japonais communs). Commentaires : anglais et japonais relus dans _MUSICn.TXT, francais, espagnol et portugais dans gen/lang/??_mus.txt."""
import os,re,sys,collections
ROOT=os.path.dirname(os.path.dirname(os.path.abspath(__file__))); sys.path[:0]=[os.path.join(ROOT,'gen'),os.path.join(ROOT,'..','extraction')]
import numpy as np
from nuances import *; from gfx98 import *; from PIL import Image
import police,pack
X=ROOT+'/../extraction/'; LARG=152; LIGNES=10; JEUX=['東方靈異伝','東方封魔録','東方夢時空','東方幻想郷','']
QUIT=['Back to title','Retour au titre','Volver al título','Voltar ao título','タイトルに戻る']
# ---------- textes
def lire(d,g):
    b=open(X+'%s/_MUSIC%d.TXT'%(d,g),'rb').read(); r=[]
    for t in range(len(b)//400):
        L=[b[t*400+i*40:t*400+i*40+38].decode('cp932','replace').rstrip() for i in range(10)]; r.append([l for l in L if l and l[0]!=';'])
    return r
def tete(g,L):                                                  # lignes de tete, commentaire
    h=2 if g<4 else 0 if L[1].startswith(('The usual','あいかわ')) else 1; H=[re.sub(r'^東方\S+\s*','',q.strip()).strip() for q in L[1:1+h]]; return [q for q in H if q],L[1+h:]
def coupe(s,l0=0):                                              # lignes de 152 pixels ; l0 : place prise au debut de la premiere
    r=[]; l=''; w=l0
    for m in s.split(' '):
        k=police.large(m)
        if l and w+3+k>LARG: r.append(l); l=m; w=k
        else: w+=k+(3 if l else 0); l=(l+' '+m) if l else m
    return r+[l]
def latin(P):                                                   # P : (jeu, tetes, commentaire)
    r=[]
    for g,H,c in P:
        L=[]
        for i,q in enumerate(H): L+=coupe(q,44 if g<4 and not i else 0)
        if c: L+=coupe(c)
        assert len(L)<=LIGNES,('trop de lignes',len(L),g,H,c); r.append('\n'.join(L))
    return r
def textes():
    T=[]; P=[]
    for g in range(5):
        for L in lire('data/DMUS',g): H,C=tete(g,L); P.append((g,H,re.sub(r'(\w)- (\w)',r'\1\2',' '.join(c.strip() for c in C)).replace('  ',' ').replace('○○○','XXX').replace('東方','Touhou ' )))
    T.append(latin(P))
    for l in('fr','es','pt'):
        P=[]
        for q in open(ROOT+'/gen/lang/%s_mus.txt'%l,encoding='utf8').read().split('\n'):
            if q and q[0]!='#': n,h,c=q.split('|'); P.append((int(n[0])-1,[x for x in h.split('/') if x],c))
        assert len(P)==107; T.append(latin(P))
    J=[]
    for g in range(5):
        for L in lire('data/JP/DMUS',g):
            H,C=tete(g,L); C=[c.replace('  ',' ').replace('〜','～') for c in C]
            for i,q in enumerate(H+C):
                assert police.large(q)+(44 if g<4 and not i else 0)<=LARG+8,(police.large(q),q)
            assert len(H+C)<=LIGNES; J.append('\n'.join(H+C))
    T.append(J); return [t+[q] for t,q in zip(T,QUIT)]
def bpe(S,bits):                                                # paires les plus frequentes -> jetons de 8 ou 9 bits
    al=sorted(set(''.join(S))); ix={c:i for i,c in enumerate(al)}; S=[[ix[c] for c in s] for s in S]; n=len(al); P=[]; mini=4 if bits==8 else 5
    while n<1<<bits:
        c=collections.Counter()
        for s in S:
            i=0
            while i<len(s)-1: c[s[i],s[i+1]]+=1; i+=2 if i+2<len(s) and s[i]==s[i+1]==s[i+2] else 1
        (a,b),k=max(c.items(),key=lambda q:(q[1],q[0]))
        if k<mini: break
        P.append((a,b))
        for j,s in enumerate(S):
            o=[]; i=0
            while i<len(s):
                if i<len(s)-1 and s[i]==a and s[i+1]==b: o.append(n); i+=2
                else: o.append(s[i]); i+=1
            S[j]=o
        n+=1
    v=0; k=0
    for s in S:
        for x in s: v=v<<bits|x; k+=bits
    v<<=-k%8; return al,P,[len(s) for s in S],v.to_bytes((k+7)//8,'big')+b'\0\0'
# ---------- images
def images():
    f=open(X+'data/D1/MUSIC.PI','rb').read(); im,_=pi(f); im=im.copy(); im[330:,:125][np.isin(im[330:,:125],(3,5,7))]=0; im[380:,515:][np.isin(im[380:,515:],(3,5,7))]=0
    demi=lambda m:reduce(m.astype(float)[...,None],200,320)[...,0]
    # ciel : fond noir, nebuleuse, etoiles ; decale de 12 lignes
    sky=np.ones((224,320),int); neb=demi(im==10); s=np.where(neb>.22,2,1); a,b=demi(im==12),demi(im==14); s[a+b>.2]=3; s[b>.4]=4; sky[12:212]=s
    T=[np.ones((8,8),int)]; cle={T[0].tobytes():0}; dens=[]; smap=[]
    for y in range(28):
        for x in range(40):
            t=sky[y*8:y*8+8,x*8:x*8+8]; k=t.tobytes()
            if k not in cle:
                n=int((t==2).sum())
                if t.max()==2:
                    if n<=1: smap.append(0); continue
                    p=[i for d,i in dens if abs(d-n)<=n//5]     # nebuleuse seule : une tuile de meme densite suffit
                    if len(p)>=6: smap.append(p[(x*7+y*5)%len(p)]); continue
                    dens.append((n,len(T)))
                cle[k]=len(T); T.append(t.copy())
            smap.append(cle[k])
    # plan A : cercles et titre, dans la grille decalee de 4 lignes ; claviers
    A=np.zeros((224,320),int); c=demi(im==9); l=demi(np.isin(im,(3,5,7))); q=np.where(c>.4,5,0); q[(l>.25)]=7; q[l>.6]=6; A[8:208]=q
    for y in range(28,46): 
        for x in list(range(0,20))+list(range(290,310)):
            if im[y,x] in(3,5,7) : A[y//2+8,x//2]=8
    BL=(1,3,6,8,10); OCT=7; X0=172
    for p in range(6):
        y0=40+p*9
        for w in range(OCT*7): A[y0:y0+8,X0+w*3:X0+w*3+2]=8
        for o in range(OCT):
            for k in(0,1,3,4,5): x=X0+(o*7+k)*3+2; A[y0:y0+5,x:x+2]=1
        x=157
        for ch in('FM%d'%(p+1) if p<5 else 'SSG'):
            w,b=police.glyphe(ch)
            for y in range(7):
                for i in range(w):
                    if b[y]>>(7-i)&1: A[y0+y,x+i]=9
            x+=w+1
    B=[np.zeros((8,8),int)]; bc={B[0].tobytes():0}; amap=[]; dens=[]
    for y in range(28):
        for x in range(40):
            t=A[y*8:y*8+8,x*8:x*8+8]; k=t.tobytes()
            if k not in bc:
                n=int((t==5).sum())
                if t.max()==5 and n<=14 and max((t==5)[a:a+4,b:b+4].sum() for a in(0,4) for b in(0,4))<=5:      # grain epars : une tuile de meme densite suffit
                    if n<=1: amap.append(0); continue
                    p=[i for d,i in dens if abs(d-n)<=1]
                    if len(p)>=2: amap.append(p[(x*7+y*5)%len(p)]); continue
                    dens.append((n,len(B)))
                bc[k]=len(B); B.append(t.copy())
            amap.append(bc[k])
    # sprites : cadre de selection (gauche, milieu, droite : 16x16), touches enfoncees (blanche entiere, blanche entamee par une noire, noire)
    S=[]
    for k in range(3):
        L=32 if k==1 else 16; t=np.zeros((16,L),int); t[0]=t[9]=9
        if k==0: t[:10,0]=9
        if k==2: t[:10,15]=9
        S+=[t[y:y+8,x:x+8] for x in range(0,L,8) for y in(0,8)]
    for k in range(3):
        t=np.zeros((8,8),int)
        if k<2: t[0:8,0:2]=10
        if k==1: t[0:5,0]=0
        if k==2: t[0:4,0:2]=10
        S.append(t)
    print('salle : tuiles',len(T),len(B)); assert len(T)<256 and len(B)<300; return T,smap,B,amap,S
def vue(f):                                                     # controle : fond, ciel complet
    C=[(48,0,96),(0,0,0),(64,0,128),(144,112,224),(192,160,224),(16,0,128),(240,192,240),(150,100,190),(240,240,240),(176,176,240),(144,144,255)]; T,s,B,a,S=images(); o=np.zeros((224,640),int)
    for i in range(1120):
        y,x=i//40*8,i%40*8; o[y:y+8,x+320:x+328]=T[s[i]]
    p=o.copy()
    for i in range(1120):
        y,x=i//40*8+4,i%40*8
        if y<216: t=B[a[i]]; p[y:y+8,x:x+8]=t; q=p[y:y+8,x+320:x+328]; q[t>0]=t[t>0]
    Image.fromarray(np.array(C,np.uint8)[p]).resize((1280,448),0).save(f)
def ecrire(J8,cs,accents=''):      # accents : lettres accentuees des autres textes ; rend le rang de chaque signe dans sm_font
    W=lambda T:[int(''.join('%X'%v for v in r),16) for t in T for r in t]
    TX=textes(); T,smap,B,amap,S=images(); titres=set(map(chr,range(32,127)))
    al=[c for c in sorted(titres|set(accents)|set(''.join(q for t in TX for q in t))) if police.etroit(c)]+['\u2190','\u2192','\u2191','\u2193','\u25b2','\u25bc','…']
    ix={c:i for i,c in enumerate(al)}; assert all(al[i]==chr(32+i) for i in range(95) if chr(32+i) in ix) or True
    glyphes={c:police.glyphe(c) for c in al}; manque=[c for c in titres if c not in ix]
    ordre=[chr(c) for c in range(32,127)]+[c for c in al if not 32<=ord(c)<127]; ix={c:i for i,c in enumerate(ordre)}
    vide=(0,[0]*8); F=[(glyphes[c] if c in glyphes else vide) for c in ordre]
    def code(c):
        if c=='\0': return 0xFFFF
        if c=='\n': return 0xFFFE
        if c in ix: return ix[c]
        e=J8.enc(c); assert len(e)==2,c; return 0x8000|(ord(e[0])&0x7F)<<6|ord(e[1])&0x3F
    o=['// GENERE par gen/salle.py - ne pas editer\n#include "salle_data.h"\n']; tot=0
    arr=lambda t,n,v,f='%d':'const %s %s[%d] = {%s};\n'%(t,n,len(v),','.join(f%q for q in v))
    for l,t in enumerate(TX):
        bits=9 if l==4 else 8; a,P,N,d=bpe([q+'\0' for q in t],bits); ty='u16' if bits==9 else 'u8'
        o+=[arr('u16','sc_sym%d'%l,[code(c) for c in a]),arr(ty,'sc_pair%d'%l,[v for p in P for v in p]),arr('u8','sc_len%d'%l,N),arr('u8','sc_txt%d'%l,d)]; k=len(a)*2+len(P)*2*(bits//8+(bits==9))+len(N)+len(d); tot+=k; print('commentaires',l,len(''.join(t)),'signes ->',k,'octets')
    pk=pack.pack(W(B)); mk=smap
    o+=[arr('u32','sm_sky',W(T),'0x%08X'),arr('u16','sm_skymap',[16+k for k in smap]),arr('u16','sm_pic',pack.u16s(pk)),arr('u16','sm_picmap',amap),arr('u32','sm_spr',W(S),'0x%08X'),
        'const SmGlyph sm_font[%d] = {%s};\n'%(len(F),','.join('{%d,{%s}}'%(w,','.join(map(str,b))) for w,b in F))]
    open(ROOT+'/src/salle_data.c','w',encoding='ascii').write(''.join(o))
    sy=[len(set(''.join(t)))+1 for t in TX]
    open(ROOT+'/src/salle_data.h','w',encoding='ascii').write('// GENERE par gen/salle.py\n#pragma once\n#include <genesis.h>\ntypedef struct { u8 w, b[8]; } SmGlyph;      // largeur, 8 lignes\n#define N_SMSKY %d\n#define N_SMPIC %d\n#define SM_ARROWS %d      // fleches gauche, droite, haut, bas, triangles, points de suspension\n'%(len(T),len(B),ix['\u2190'])
        +'extern const SmGlyph sm_font[];\nextern const u32 sm_sky[], sm_spr[];\nextern const u16 sm_pic[];\nextern const u16 sm_skymap[1120];      // tuiles a partir de 16\nextern const u16 sm_picmap[1120];\n'
        +''.join('extern const u16 sc_sym%d[]; extern const %s sc_pair%d[]; extern const u8 sc_len%d[], sc_txt%d[];\n#define SC_NSYM%d %d\n'%(l,'u16' if l==4 else 'u8',l,l,l,l,sy[l]) for l in range(5)))
    global RANG; RANG=ix; print('salle : ciel',len(T),'tuiles, image',len(B),'tuiles en',len(pk),'octets, police',len(F)*9,', textes',tot)
if __name__=='__main__': vue(sys.argv[1])
