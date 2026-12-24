# python test/pause.py dossier mode... : niveau sonore pendant chaque pause (de 40 a 80 images apres l'appui), en dB sous le niveau du jeu ; frequence dominante si une note reste
import sys,numpy as np; from scipy.io import wavfile
D=sys.argv[1]
for m in sys.argv[2:]:
    sr,x=wavfile.read(f'{D}/{m}.wav'); x=x.astype(float).mean(1) if x.ndim>1 else x.astype(float); L=[l.split() for l in open(f'test/res/{m}.txt')]; f=[(a,int(b)) for a,b in L]; F=sr/59.9227
    n=f[-1][1]; g=lambda a,b:x[int(a*F):int(b*F)]; rms=lambda y:np.sqrt(np.mean((y-y.mean())**2))+1e-9; o=[]
    for (a,p),(b,q) in zip(f[::2],f[1::2]):
        j=rms(g(p-40,p-3)); y=g(q-42,q-2); s=np.abs(np.fft.rfft((y-y.mean())*np.hanning(len(y)))); k=s.argmax()*sr/len(y); d=20*np.log10(rms(y)/j); o.append('%d'%d if d<-45 else '**%d dB %.0f Hz**'%(d,k))
    print(m,'images',n,'duree wav',round(len(x)/F),' '.join(o))
