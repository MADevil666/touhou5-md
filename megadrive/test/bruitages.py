"""python test/bruitages.py enregistrement.wav : retrouve chaque bruitage dans l'audio du jeu (intercorrelation normalisee)"""
import sys,os,wave,numpy as np
R=os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
w=wave.open(sys.argv[1]); fr=w.getframerate(); x=np.frombuffer(w.readframes(w.getnframes()),np.int16).reshape(-1,2).mean(1); SR=13300
F=np.fft.rfft(x); q=np.fft.rfftfreq(len(x),1/fr); F[(q>4500)|(q<150)]=0; x=np.interp(np.arange(int(len(x)*SR/fr))/SR,np.arange(len(x))/fr,np.fft.irfft(F,len(x)))
print('crete',np.abs(x).max().round(),'rms',x.std().round())
for n in(1,3,9,11,13,15):
    z=wave.open(R+'/res/se%02d.wav'%n); s=np.frombuffer(z.readframes(z.getnframes()),np.uint8).astype(float)-128; s=s[:SR*8//100]
    L=1<<int(np.ceil(np.log2(len(x)+len(s)))); G=np.fft.rfft(s,L); f=np.fft.rfftfreq(L,1/SR); G[(f>4500)|(f<150)]=0; s2=np.fft.irfft(G,L)[:len(s)]
    c=np.fft.irfft(np.fft.rfft(x,L)*np.conj(np.fft.rfft(s2,L)),L)[:len(x)-len(s)]; e=np.concatenate([[0],np.cumsum(x*x)]); e=np.sqrt(e[len(s):len(s)+len(c)]-e[:len(c)]); r=c/(e*np.sqrt((s2**2).sum())+1e-9); r[e<e.max()*.05]=0
    b=int(np.argmax(r)); print('se%02d meilleure ressemblance %.2f a %.2f s ; gain %.0f par unite'%(n,r[b],b/SR,c[b]/(s2**2).sum()))
