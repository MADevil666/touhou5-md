"""Panneau de droite : lettrage d'origine (caracteres "gaiji" 16x16 de GAME.COM, version anglaise) -> src/hud_data.h.
Memoire video : les tuiles prennent la place de la police simple (1440-1535) ; les dialogues redessinent les lettres ombrees de overlay.h sur fond noir."""
import sys; sys.dont_write_bytecode=True
import numpy as np,os
from PIL import Image
ROOT=os.path.dirname(os.path.dirname(os.path.abspath(__file__))); d=open(ROOT+'/../sourcepc98/GAME.COM','rb').read(); BASE=9537
G=lambda i: np.unpackbits(np.frombuffer(d[BASE+i*32:BASE+i*32+32],np.uint8)).reshape(16,16)
mot=lambda *l: np.concatenate([G(i) for i in l],1)
NOIR=1; BLANC,GRIS=15,10; JAUNE,OCRE=9,8; CIEL=7                 # palette 1 : jamais touchee par le fond d'Alice
def teinte(g,haut,bas):                                         # lettre pleine, bas plus fonce
    o=np.full(g.shape,NOIR); 
    for y in range(g.shape[0]): o[y][g[y]>0]=haut if y<10 else bas
    return o
def serre(g,w,h):                                               # reduction lissee : trois niveaux
    a=np.array(Image.fromarray((g*255).astype(np.uint8)).resize((w,h),Image.BOX)).astype(int); return a
def etroit(g,w=8,haut=BLANC,bas=BLANC,demi=GRIS):               # chiffre ou lettre penchee : 16 -> 8 points de large
    c=np.nonzero(g.any(0))[0]; g=g[:,c[0]:c[-1]+1] if len(c) else g; n=min(w-1,g.shape[1]) if len(c) else w; a=serre(g,n,16); o=np.full((16,w),NOIR); x0=(w-n+1)//2
    for y in range(16):
        for x in range(n): o[y,x0+x]=(haut if y<10 else bas) if a[y,x]>=120 else demi if a[y,x]>=60 else NOIR
    return o
Y=lambda *l: teinte(mot(*l),JAUNE,OCRE)
def icone(i):                                                   # cinq symboles de 11 points, cote a cote
    a=serre(G(i),11,11); o=np.full((16,56),NOIR); q=np.where(a>=130,BLANC,np.where(a>=70,GRIS,NOIR))
    for k in range(5): o[2:13,k*11:k*11+11]=q
    return o
MAXI=np.concatenate([G(i) for i in(0x35,0x36,0x37)],1)          # "*MAX" et coeur, en creux dans la barre pleine
yy=np.nonzero((MAXI>0).any(1))[0]; print('MAX lignes',yy[0],yy[-1])
def main():
    im=np.full((224,96),NOIR); en=np.full((16,48),NOIR)
    def put(a,x,y): im[y:y+a.shape[0],x:x+a.shape[1]]=a
    put(Y(0xD6,0xD7,0xD8,0xD9),24,0); put(Y(0xD7,0xD8,0xD9),32,32); put(Y(0xE0,0xE1),0,88); put(Y(0xE2,0xE3),0,104); put(teinte(mot(0xED,0xEE),BLANC,CIEL),0,120)
    put(Y(0xE6),8,136); put(Y(0xE8),8,152); put(Y(0xE7),8,168); put(Y(0xE4,0xE5),0,184); en=Y(0xEA,0xEB,0xEC)
    T=lambda a:[a[y:y+8,x:x+8] for y in range(0,a.shape[0],8) for x in range(0,a.shape[1],8)]
    TROUS=[(1440,62)]                                          # place de la police simple, inutile pendant le jeu
    libre=[a+i for a,n in TROUS for i in range(n)]; tu=[]; ou={}; 
    def tuile(t):
        if (t==NOIR).all(): return 1
        k=t.tobytes()
        if k not in ou: ou[k]=libre[len(tu)]; tu.append(t)
        return ou[k]|0x2000
    carte=[tuile(t) for t in T(im)]; me=[tuile(t) for t in T(en)]
    col=lambda a:[a[y:y+8,x:x+8] for x in range(0,a.shape[1],8) for y in(0,8)]                    # colonnes de deux tuiles
    ch=[t for i in range(10) for t in col(etroit(G(0xA0+i)))]
    L={'A':0}; mots=[(0xAE,0xAA,0xBC,0xC2),(0xB7,0xB8,0xBB,0xB6,0xAA,0xB5),(0xB1,0xAA,0xBB,0xAD),(0xB5,0xBE,0xB7,0xAA,0xBD,0xB2,0xAC),(0xAE,0xC1,0xBD,0xBB,0xAA)]
    TE=[(5,4),(BLANC,CIEL),(3,3),(14,14),(14,14)]; rg=[]                                           # vert, cyan, magenta, rouge, rouge
    for m,(h,b) in zip(mots,TE):
        a=np.full((16,56),NOIR); x=(56-8*len(m))//2
        for i,c in enumerate(m): a[:,x+i*8:x+i*8+8]=etroit(G(c),8,h,b,b)
        rg+=col(a)
    mx=MAXI[[2,3,4,6,7,8,9,10]]; w=lambda t:[int(''.join('%x'%v for v in r),16) for r in t]
    arr=lambda t_,n,v,f:f'static const {t_} {n}[{len(v)}] = {{'+','.join(f%q for q in v)+'};\n'
    W=lambda l:[q for t in l for q in w(t)]
    ic=[]
    for i in(0xD4,0xD3): a=icone(i); ic+=W(T(a))
    masque=[int(''.join('F' if v else '0' for v in r[x:x+8]),16) for x in range(0,48,8) for r in mx]
    open(ROOT+'/src/hud_data.h','w').write('// GENERE par gen/hud.py\n#pragma once\n'+arr('u32','hud_tiles',W(tu),'0x%08X')+arr('u16','hud_map',[0x8000|v for v in carte],'0x%04X')+arr('u16','hud_enemy',[0x8000|v for v in me],'0x%04X')
        +arr('u32','hud_digits',W(ch),'0x%08X')+arr('u32','hud_rank',W(rg),'0x%08X')+arr('u32','hud_icons',ic,'0x%08X')+arr('u32','hud_max',masque,'0x%08X'))
    print('lettrage : %d tuiles sur %d places'%(len(tu),len(libre)))
if __name__=='__main__': main()
