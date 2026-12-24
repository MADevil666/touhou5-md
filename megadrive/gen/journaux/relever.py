"""journal.exe -> gen/journaux/*.npz : ecritures utiles du pilote PMD, par tick (paires registre, valeur ; FFFF = tick, FFFE = coup de batterie K, FFFC = effet SSG qui coupe la partie C)"""
import numpy as np,glob,os
P=os.path.dirname(os.path.abspath(__file__))+'/'
for f in sorted(glob.glob('jx/*.bin')):
    a=np.fromfile(f,'<u2').reshape(-1,2); a=a[np.nonzero(a[:,0]==0xffff)[0][0]:]; r=a[:,0]; ouv=np.cumsum(np.where(r==0xfffc,np.where(a[:,1]==1,1,-1),0)); assert ouv.min()>=0 and ouv.max()<=1,f
    k=~((ouv>0)&(r<0x20))&~np.isin(r,(0x27,0x24,0x25,0x29,0x2d))&~((r>=0x100)&(r<0x130))&~((r==0xfffc)&(a[:,1]==0)); np.savez_compressed(P+os.path.basename(f)[:-4],a[k])
