"""Tirs des 4 personnages, 10 niveaux de puissance, d'apres th05/p_*.cpp -> src/shots.h (vitesses converties en 10.6 MD : 1/16 px PC-98 x 7/3)."""
import math,os
ROOT=os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
P3,S1,S2,P6=1,8,2,4                       # declenchement : 3, 1, 2 ou 6 fois par cycle de 18 images
N,H,ML,MR,MS=0,1,2,3,4                    # droit, tete chercheuse, missiles (gauche, droite, droit)
O=24                                      # ecart des options, pixels PC-98
def e(w,ty,dx,dmg,a=None,r=0,v=None,sub=None):
    if v is None:
        t=(a or -0x40)*math.pi/128; v=(192*math.cos(t),192*math.sin(t))
    else: v=(v[0]*16,v[1]*16)
    sub=(ty!=N) if sub is None else sub
    return (w,ty|(8 if sub else 0),round(dx*7/12*64),(a or -0x40)&255,r,dmg,round(v[0]*7/3),round(v[1]*7/3))
A=lambda w,d,*a:[e(w,N,0,d,x) for x in a]
R=lambda w,d:[e(w,N,0,d,-0x48,16)]
two=lambda w,d:[e(w,N,-8,d),e(w,N,8,d)]
L0=[e(P3,N,0,10)]; L1=[e(P3,N,0,10,-0x44,8)]
hom=lambda w,d,l,r,n=0:[e(w,H,-O,d,l,n),e(w,H,O,d,r,n)]
F5=(-0x4A,-0x45,-0x40,-0x3B,-0x36)
r56=A(P3,9,-0x47,-0x40,-0x39)+hom(S2,3,-0x4A,-0x3A,4)
reimu=[L0,L1,R(P3,10)+hom(S1,4,-0x48,-0x38),two(P3,9)+hom(S1,4,-0x48,-0x38),A(P3,9,-0x46,-0x40,-0x3A)+hom(S1,3,-0x48,-0x38),r56,r56,
 A(P3,9,*F5)+hom(S2,3,-0x4A,-0x3A,4),A(P3,9,*F5)+hom(P3,3,-0x4A,-0x3A,4),A(P3,9,*F5)+hom(P3,2,-0x48,-0x38)+hom(S2,2,-0x56,-0x2A)]
def stars(n,d): return [e(P3,N,8-(n//2)*16+16*k,d) for k in range(n)]
def mis(d,*l):                             # paires (type cote gauche, vx gauche, vy) ; symetrique
    r=[]
    for ty,vx,vy in l: r+=[e(S1,ty,-O,d,v=(vx,vy)),e(S1,{ML:MR,MR:ML,MS:MS}[ty],O,d,v=(-vx,vy))]
    return r
m0,m1=(ML,-1.375,2.25),(MS,-1.0,-3.0)
m78=((ML,-1.75,2.25),(MR,2.0,2.0),(MS,-1.0,3.0),(MS,0,-5.0),(MS,0,-2.0))
marisa=[L0,L1,R(P3,8)+mis(16,(ML,-1.625,2.0)),two(P3,7)+mis(13,m0,(MS,0,-3.0)),A(P3,6,-0x46,-0x40,-0x3A)+mis(12,m0,m1,(MS,0,-4.0)),
 A(P3,6,-0x47,-0x40,-0x39)+mis(11,m0,m1,(MS,.5,-4.0)),stars(4,5)+mis(11,m0,m1,(MS,0,-5.0),(MS,0,-2.0)),stars(4,5)+mis(11,*m78),stars(4,4)+mis(10,*m78),
 stars(6,4)+mis(9,(ML,-2.0,2.25),(MR,2.0,2.0),(MS,0,3.0),(MS,-1.0,0),(MS,0,-8.0),(MS,0,-4.0))]
def pil(d,*l): return [e(P6,N,x,d,v=(vx,-18.0 if abs(vx)==2.625 else -20.0),sub=True) for x,vx in l]
sy=lambda x,vx:((-x,-vx),(x,vx))
f3=A(P3,7,-0x46,-0x40,-0x3A)
mima=[L0,L1,pil(5,*sy(O,0))+R(P3,8),pil(5,*sy(O,0))+two(P3,7),pil(4,*sy(O,0),*sy(O,1.0))+two(P3,7),pil(4,*sy(O,0),*sy(O,-1.0))+f3,pil(4,*sy(O,1.0),*sy(O,-.5))+f3,
 pil(4,*sy(O+4,1.0),*sy(O,-.5),*sy(O,0))+f3,pil(4,*sy(O+8,1.75),*sy(O,-.5),*sy(O,0))+f3,pil(4,*sy(O+8,2.625),*sy(O,-.5),*sy(O,.5))+A(P3,7,-0x48,-0x38)+two(P3,7)]
def opt(w,d,*l): return [e(w,N,s*O,d,a,r,sub=True) for s,a,r in l]
y4=A(P3,7,-0x46,-0x3A)+two(P3,7); y5=A(P3,7,-0x4C,-0x46,-0x40,-0x3A,-0x34); W=lambda *l:opt(S2,6,*[q for a in l for q in((-1,a,0),(1,-0x80-a,0))])
yuuka=[L0,L1,R(P3,9)+opt(S1,6,(-1,-0x48,0),(1,-0x38,0)),two(P3,8)+opt(S2,6,(-1,-0x48,0),(1,-0x38,0)),A(P3,7,-0x46,-0x40,-0x3A)+opt(S2,6,(-1,-0x4C,8),(1,-0x3C,8)),
 A(P3,7,-0x46,-0x40,-0x3A)+W(-0x4E,-0x46),y4+W(-0x50,-0x48),y4+W(-0x50,-0x49,-0x42),y5+W(-0x50,-0x49,-0x42),y5+W(-0x58,-0x50,-0x48,-0x3F)]
out='// GENERE par gen/shots.py\ntypedef struct { u8 when, type; s16 dx; u8 ang, rng, dmg; s16 vx, vy; } Vol;      // rng : angle au hasard entre ang et ang + rng\n#define NVOL 20\nstatic const Vol volley[4][10][NVOL + 1] = {\n'
for c in(reimu,marisa,mima,yuuka):
    assert len(c)==10; out+=' {\n'+''.join('  {'+','.join('{%d,%d,%d,0x%02X,%d,%d,%d,%d}'%q for q in l)+',{0,0,0,0,0,0,0,0}},\n' for l in c)+' },\n'
    print([len(l) for l in c]); assert max(map(len,c))<=20
open(ROOT+'/src/shots.h','w',newline='\n').write(out+'};\n')
