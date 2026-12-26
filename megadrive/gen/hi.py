"""Table des records -> src/hi_data.* : fond HI01.PI reduit a 320x224 (16 couleurs), noms des personnages et du mode (HI_M.BFT) a l'echelle 1:1, symboles et boules de saisie (SCTM0/1.BFT) a l'echelle 1/2."""
import sys; sys.dont_write_bytecode=True
import os
from collections import Counter
ROOT=os.path.dirname(os.path.dirname(os.path.abspath(__file__))); sys.path[:0]=[os.path.join(ROOT,'..','extraction')]
import numpy as np
from PIL import Image
from gfx98 import pi,rd,bfnt
im,p=pi(rd('HI01.PI','D1')); p=p.astype(float)
N=[(152,60,54),(428,60,62),(158,196,46),(440,196,44)]; H=22          # noms : x, y, largeur dans l'image
names=[im[y:y+H,x:x+w].copy() for x,y,w in N]; clean=im.copy()
for x,y,w in N: clean[y:y+H,x:x+w]=im[y:y+H,x+80:x+80+w]              # efface les noms avec le fond voisin
bg=np.asarray(Image.fromarray(p[clean].astype(np.uint8)).resize((320,224),Image.BOX)).astype(float)*7/255
B=(np.array([[0,8,2,10],[12,4,14,6],[3,11,1,9],[15,7,13,5]])+.5)/16; q=np.clip(np.floor(bg+np.tile(B,(56,80))[...,None]),0,7).astype(int)     # trame ordonnee vers les 512 couleurs de la console
q3=lambda c:tuple(int(round(v*7/255)) for v in c)
def put(a,s,x,y,skip):
    for (j,i),v in np.ndenumerate(s):
        if v not in skip: a[y+j,x+i]=q3(p[v])
back={v for v in range(16) if (np.concatenate([n[-3:].ravel() for n in names])==v).any()}     # couleurs du fond autour des noms
for n,(cx,y) in zip(names,((76,29),(236,29),(76,93),(236,93))): put(q,n,cx-n.shape[1]//2,y,back)
mode,_,_=bfnt(rd('HI_M.BFT','D1')); full=[]
for m in range(5):
    a=q.copy(); put(a,np.concatenate([mode[2*m],mode[2*m+1]],1),184,204,{0}); full.append(a)
full.append(q)      # saisie : sans le nom du mode, comme l'original ; laisse la place de l'alphabet
cnt=Counter(map(tuple,np.concatenate(full).reshape(-1,3))); must=[q3(p[8]),q3(p[2]),q3(p[7])]; cols=must+[c for c,_ in cnt.most_common() if c not in must][:16-len(must)]; P=np.array(cols)
W=np.array([.3,.59,.11]); idx=[np.argmin((((a[:,:,None]-P)**2)*W).sum(-1),-1) for a in full]
tiles=[]; ids={}; maps=[]
for a in idx:
    for y in range(28):
        for x in range(40):
            t=a[y*8:y*8+8,x*8:x*8+8].astype(np.uint8); k=t.tobytes()
            if k not in ids: ids[k]=len(tiles); tiles.append(t)
            maps.append(ids[k])
G="""
.##.##..|...####.|...#....|...#....|....#...|..####..|...##...
#######.|...#..#.|...#....|..##....|....##..|.####.#.|.######.
#######.|...#..#.|#######.|.######.|.######.|####..#.|.######.
#######.|...#..#.|.#####..|#######.|#######.|####.##.|########
.#####..|.###.##.|..###...|.######.|.######.|##.#..#.|.######.
..###...|####.##.|.##.##..|..##....|....##..|.#....#.|.######.
...#....|.##.....|.#...#..|...#....|....#...|..####..|...##...
........|........|........|........|........|........|........
""".strip().split('\n')
END=["####..........#.","#.............#.","#....####...###.","###..#..#..#..#.","#....#..#..#..#.","#....#..#..#..#.","####.#..#...###.","................"]
ALL=["..#....#..#.....","..#....#..#.....",".#.#...#..#.....",".#.#...#..#.....",".###...#..#.....","#...#..#..#.....","#...#..#..#.....","................"]
bm=[[r.split('|')[i] for r in G] for i in range(7)]+[[r[:8] for r in END],[r[8:] for r in END],[r[:8] for r in ALL],[r[8:] for r in ALL]]
def shadow(b):
    g=np.array([[c=='#' for c in r] for r in b]); o=np.zeros((8,8),np.uint8)
    for y in range(8):
        for x in range(8): o[y,x]=15 if g[y,x] else 1 if (x and g[y,x-1]) or (y and g[y-1,x]) or (x and y and g[y-1,x-1]) else 0
    return o
glyph=[shadow(b) for b in bm]
# chiffres d'origine (SCNUM.BFT, 16x16) a l'echelle 1/2 : trait couleur 14, ombre 1 ; codes 12 a 21
for a in bfnt(rd('SCNUM.BFT','D1'))[0][:10]:
    q4=a.reshape(8,2,8,2).transpose(0,2,1,3).reshape(8,8,4); glyph.append(np.where(((q4!=0)&(q4!=14)).any(2),14,np.where((q4==14).sum(2)>1,1,0)).astype(np.uint8))
# sprites : nuage et eclaboussure 16x16, boule 8x8, curseur plein 8x8 ; couleurs 8, 9, 15 de la palette d'origine, 2 = curseur
def half(a):
    h,w=a.shape; o=np.zeros((h//2,w//2),np.uint8)
    for y in range(h//2):
        for x in range(w//2):
            v=[t for t in a[2*y:2*y+2,2*x:2*x+2].ravel() if t]; o[y,x]=Counter(v).most_common(1)[0][0] if len(v)>1 else 0
    return o
spr=[]
for a in bfnt(rd('SCTM0.BFT','D1'))[0]: h=half(a); spr+=[h[y:y+8,x:x+8] for x in(0,8) for y in(0,8)]
spr+=[half(a) for a in bfnt(rd('SCTM1.BFT','D1'))[0]]+[np.full((8,8),2,np.uint8)]
# cadre de la ligne saisie, couleur 6 : trait horizontal en bas (4 tuiles), trait vertical a gauche (10 pixels de haut)
li=np.zeros((8,8),np.uint8); li[7]=6; co=np.zeros((16,8),np.uint8); co[:10,0]=6; spr+=[li]*4+[co[:8],co[8:]]
words=lambda T:[int(''.join('%X'%v for v in r),16) for t in T for r in t]
arr=lambda ty,n,v,f,per:f'const {ty} {n}[{len(v)}] = {{\n'+''.join('  '+','.join(f%q for q in v[i:i+per])+',\n' for i in range(0,len(v),per))+'};\n'
D=[('u32','hi_tiles',words(tiles),'0x%08X',8),('u16','hi_maps',maps,'%d',40),('u16','hi_pal',[int(sum(int(v)<<s for v,s in zip(c,(1,5,9)))) for c in P],'0x%04X',16),('u32','hi_glyphs',words(glyph),'0x%08X',8),('u32','hi_spr',words(spr),'0x%08X',8)]
with open(ROOT+'/src/hi_data.c','w') as f: f.write('// GENERE par gen/hi.py - ne pas editer\n#include "hi_data.h"\n'+''.join(arr(*g) for g in D))
with open(ROOT+'/src/hi_data.h','w') as f: f.write(f'// GENERE par gen/hi.py\n#pragma once\n#include <genesis.h>\n#define N_HITILES {len(tiles)}\n#define N_HIGLYPHS {len(glyph)}\n#define N_HISPR {len(spr)}\n'+''.join(f'extern const {g[0]} {g[1]}[{len(g[2])}];\n' for g in D))
print('records :',len(tiles),'tuiles,',len(cols),'couleurs sur',len(cnt)); assert 16+len(tiles)+len(glyph)+len(spr)+3<=1424
if len(sys.argv)>1: Image.fromarray((np.concatenate([P[i] for i in idx],1)*36).astype(np.uint8)).resize((1280,448),0).save(sys.argv[1])
