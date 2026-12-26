"""Image de chargement (EYE.CDG et EYE.RGB, 288x130, affichee au centre du terrain au debut de chaque niveau) -> src/oeil_data.h
Echelle 7/12 du jeu : 168x76, posee dans 22x10 cases a partir de la case (3, 9). Palette 3, couleur 1 = noir."""
import os,sys
ROOT=os.path.dirname(os.path.dirname(os.path.abspath(__file__))); sys.path[:0]=[ROOT+'/../extraction',ROOT+'/gen']
import numpy as np; from gfx98 import planar; from nuances import reduce; import pack
D=ROOT+'/../extraction/data/D2/'; b=open(D+'EYE.CDG','rb').read(); r=np.frombuffer(open(D+'EYE.RGB','rb').read(),np.uint8).reshape(16,3)/15.
im=(r**2.2)[planar(b[16:],288,130)[::-1]]; p=np.clip(reduce(im,76,168),0,1)**(1/2.2)*7
o=np.zeros((80,176,3)); o[2:78,4:172]=p; px=o.reshape(-1,3); q=np.rint(px).astype(int)
u,n=np.unique(q,axis=0,return_counts=True); C=[np.zeros(3)]                      # 14 couleurs au plus, noir compris
rng=px[px.sum(1)>.8]; C=np.array([[0,0,0]]+[c for c in (r[[2,8,9,13,14,15,12]]*7)]+[[0,0,3],[1,1,5],[3,3,6],[6,5,6],[2,0,2],[5,5,7]],float)
for _ in range(30):                                                              # le noir est fixe ; les autres suivent la moyenne de leurs pixels
    a=((rng[:,None]-C[None])**2).sum(2).argmin(1)
    for k in range(1,len(C)):
        if (a==k).any(): C[k]=rng[a==k].mean(0)
C=np.rint(C).astype(int); ix=((px[:,None]-C[None])**2).sum(2).argmin(1).reshape(80,176)+1
T=[]; cle={}; m=[]
for y in range(10):
    for x in range(22):
        t=ix[y*8:y*8+8,x*8:x*8+8]; k=t.tobytes()
        if k not in cle: cle[k]=len(T); T.append(t)
        m.append(cle[k])
assert len(T)<256; z=pack.pack([int(''.join('%X'%v for v in l),16) for t in T for l in t])
pal=[0]+[int(c[2])<<9|int(c[1])<<5|int(c[0])<<1 for c in C]; pal+=[0]*(16-len(pal))
with open(ROOT+'/src/oeil_data.h','w') as f:
    f.write('// GENERE par gen/oeil.py\n#define N_OEIL %d\nstatic const u16 oeil_pal[16] = {%s};\nstatic const u8 oeil_map[220] = {%s};\nstatic const u16 oeil_tiles[] = {%s};\n'%(len(T),','.join('0x%04X'%v for v in pal),','.join(map(str,m)),','.join(map(str,pack.u16s(z)))))
print('chargement :',len(T),'tuiles,',len(z)+252,'octets')
if len(sys.argv)>1:
    from PIL import Image; Image.fromarray((C[ix-1]*36).astype(np.uint8)).resize((1056,480),0).save(sys.argv[1])
