"""Motifs des ecrans intermediaires -> src/overlay_data.c/.h : carres du fondu (gaiji 0x38-0x3F, 16x16 -> 8x8), scintillement des titres (TXT1.BB, TXT2.BB), note de musique."""
import sys; sys.dont_write_bytecode=True
import os,numpy as np; from PIL import Image
ROOT=os.path.dirname(os.path.dirname(os.path.abspath(__file__))); X=os.path.join(ROOT,'..','extraction')
G=np.asarray(Image.open(X+'/ref/ReC98/th05/sprites/gaiji.bmp').convert('L'))>127; cel=lambda i:G[i//16*16:i//16*16+16,i%16*16:i%16*16+16]
w=lambda t:'{'+','.join('0x%08X'%int(''.join('%X'%v for v in r),16) for r in t)+'}'
fade=[]
for i in range(8):
    c=cel(0x38+i).reshape(8,2,8,2).mean((1,3)); fade.append((c>=(.5 if i>1 else .25)).astype(int)*1)
fade[7][:]=1
n=cel(3).reshape(8,2,8,2).mean((1,3))>=.5; note=n*9
def bb(f,k): b=open(f'{X}/data/D2/{f}','rb').read()[k*128:k*128+128]; return np.unpackbits(np.frombuffer(b,np.uint8)).reshape(32,32)
spark=[]
for f,k in [('TXT2.BB',k) for k in range(8)]+[('TXT1.BB',k) for k in range(16)]:
    a=bb(f,k); o=np.zeros((24,8),int); ys,xs=np.nonzero(a)      # motif de 32 points repete tous les 16 : colonnes ramenees a 8 pixels, hauteur a l'echelle 7/12
    for y,x in zip(ys,xs): o[min(23,3+y*7//12),(x*7//12)%8]=1
    if o.mean()>.34:                                             # l'original laisse voir le decor : on eclaircit les cadres trop pleins
        r=np.random.default_rng(k); o&=r.random(o.shape)<.34/o.mean()
    spark.append(o)
with open(ROOT+'/src/overlay_data.c','w') as f:
    f.write('// GENERE par gen/overlay.py\n#include "overlay_data.h"\nconst u32 ov_fade[8][8] = {%s};\nconst u32 ov_note[8] = %s;\n'%(',\n'.join(map(w,fade)),w(note)))
    f.write('const u32 ov_spark[24][48] = {%s};\n'%',\n'.join(w(np.concatenate([o*15,o*9])) for o in spark))
open(ROOT+'/src/overlay_data.h','w').write('// GENERE par gen/overlay.py\n#pragma once\n#include <genesis.h>\nextern const u32 ov_fade[8][8], ov_note[8], ov_spark[24][48];      // etincelles : 3 tuiles blanches puis 3 jaunes ; 0-7 arrivee, 8-23 depart\n')
