# python test/tempo.py a.wav b.wav : rapport de tempo et de hauteur de b par rapport a a (meme morceau, console 60 Hz puis 50 Hz)
import sys,wave,numpy as np
def lit(f):
    w=wave.open(f); x=np.frombuffer(w.readframes(w.getnframes()),'<i2').reshape(-1,w.getnchannels()).mean(1).astype(float); return x,w.getframerate()
def att(x,r,h=.01):
    n=int(r*h); m=len(x)//n; X=np.abs(np.fft.rfft(x[:m*n].reshape(m,n)*np.hanning(n),axis=1)); d=np.maximum(np.diff(np.log1p(X),axis=0),0).sum(1); return d-d.mean()
(a,r),(b,q)=lit(sys.argv[1]),lit(sys.argv[2]); print('durees %.1f s, %.1f s'%(len(a)/r,len(b)/q)); A,B=att(a,r),att(b,q); best=[]
for k in np.arange(.80,1.06,.001):            # k = vitesse de b / vitesse de a
    c=np.interp(np.arange(0,len(B)*k-1)/k,np.arange(len(B)),B); n=2**int(np.ceil(np.log2(len(A)+len(c)))); best.append((np.fft.irfft(np.fft.rfft(A,n)*np.conj(np.fft.rfft(c,n))).max()/np.linalg.norm(A)/np.linalg.norm(c),k))
best.sort(reverse=True); print('tempo de b : x %.3f (accord %.2f ; a x 0.833 : %.2f)'%(best[0][1],best[0][0],max(v for v,k in best if abs(k-.833)<.003)))
