"""Ecran de bilan (UDE.PI, 640x400) apres l'Extra ou une partie perdue -> src/bilan_data.h
Moitie de l'ecran d'origine, 320x200 centre dans 320x224 ; le degrade du fond (deux tons Megadrive) garde une trame, la joueuse est lissee."""
import os,sys
ROOT=os.path.dirname(os.path.dirname(os.path.abspath(__file__))); sys.path[:0]=[ROOT+'/../extraction',ROOT+'/gen']
import numpy as np; from scipy.ndimage import label,gaussian_filter; from gfx98 import pi,rd; from nuances import reduce; import pack
im,p=pi(rd('UDE.PI','D1')); p=np.array(p,float)/240; fond=np.isin(im,(0,11,13,15)); x=reduce((p**2.2)[im],200,320); x=np.clip(x,0,1)**(1/2.2)*7
L,_=label(fond); fond=L==L[0,0]                                                       # le fond : ce qui touche le bord, sans les manches
f=reduce(fond[...,None].astype(float),200,320)[...,0]>.999; part=np.where(im==0,1.,np.where(im==13,.5,0.))
pl=lambda a,s:gaussian_filter(a,s,mode='nearest'); P=pl(part*fond,12)/np.maximum(pl(fond*1.,12),1e-3); P=reduce(P[...,None],200,320)[...,0]      # part de rose, lissee sans la joueuse, puis tramee
P=np.round(P*16)/16; yy,xx=np.mgrid[0:200,0:320]; B=np.array([[0,8,2,10],[12,4,14,6],[3,11,1,9],[15,7,13,5]])/16+1/32; dith=P>B[yy&3,xx&3]
C=np.array([[7,7,7],[7,6,6]]+[c*7 for c in p[[1,2,3,4,5,6,8,9,12]]]+[[5,2,3],[6,5,5]],float); fig=x[~f]
for _ in range(20):
    a=((fig[:,None]-C[None])**2).sum(2).argmin(1)
    for k in range(3,len(C)):                                                                       # 0-1 : fond ; 2 : contour violet
        if (a==k).any(): C[k]=fig[a==k].mean(0)
C=np.rint(C); ix=((x[:,:,None]-C[None,None])**2).sum(3).argmin(2)+1; ix[f]=np.where(dith,2,1)[f]
o=np.zeros((224,320),int); o[12:212]=ix
for y in range(224):                                                                                # bords : le fond continue
    if not 12<=y<212: k=0 if y<12 else 199; o[y]=np.where(P[k]>B[y&3][xx[0]&3],2,1)
T=[]; cle={}; m=[]
for y in range(28):
    for c in range(40):
        t=o[y*8:y*8+8,c*8:c*8+8]; k=t.tobytes()
        if k not in cle: cle[k]=len(T); T.append(t)
        m.append(cle[k])
z=pack.pack([int(''.join('%X'%v for v in l),16) for t in T for l in t]); md=lambda c:int(c[2])<<9|int(c[1])<<5|int(c[0])<<1; pal=[0]+[md(c) for c in C]; pal+=[0]*(16-len(pal))
with open(ROOT+'/src/bilan_data.h','w') as h:
    h.write('// GENERE par gen/bilan.py\n#define N_BILAN %d\nstatic const u16 bilan_pal[16] = {%s};\nstatic const u16 bilan_map[1120] = {%s};\nstatic const u16 bilan_tiles[] = {%s};\n'%(len(T),','.join('0x%04X'%v for v in pal),','.join(map(str,m)),','.join(map(str,pack.u16s(z)))))
print('bilan :',len(T),'tuiles,',len(z)+2272,'octets')
if len(sys.argv)>1:
    from PIL import Image; Image.fromarray((C[o-1]*36).astype(np.uint8)).resize((960,672),0).save(sys.argv[1])
