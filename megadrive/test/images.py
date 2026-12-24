"""python test/images.py : compare les captures des fins (fin0..3_pNNN) aux images .PI d'origine, pixel par pixel, couleurs ramenees a 3 bits."""
import sys,glob; sys.dont_write_bytecode=True
import numpy as np
from PIL import Image
sys.argv=sys.argv[:1]; sys.path.insert(0,'gen'); sys.path.insert(0,'../extraction')
import end
q=lambda a:np.round(np.asarray(a).astype(float)*7/255).astype(int)
T=np.array(end.tiles); src=[]; P=np.array([[[v>>s&7 for s in(1,5,9)] for v in p] for p in end.pals]); N=len(end.pals)
for n,(m,p) in enumerate(zip(end.maps,end.attr)):      # palette de chaque case : premiere de la sequence + numero
    k=p+np.array(end.cell[n*880:n*880+880]); src.append(P[k[:,None,None],T[m]].reshape(22,40,8,8,3).transpose(0,2,1,3,4).reshape(176,320,3))
for c in range(12):
    want=sorted({a for o,a,b,e in end.S[c] if o=='PIC'}); best={}
    for f in glob.glob(f'test/res/{('fin','mal','fin7')[c>>2]}{c&3}_[pq]*.png'):
        g=q(Image.open(f).convert('RGB').resize((320,224),0))[:176]
        for k in want:
            d=(g!=src[k]).any(-1).mean(); best[k]=min(best.get(k,1),d)
    print(('fin','mal','fin7')[c>>2],c&3,'images',len(want),{k:round(100*v,2) for k,v in best.items() if v>0} or ('toutes identiques' if best else 'PAS DE CAPTURE'))
