"""python test/musique.py enregistrement.wav morceau(D2/ST00) : compare un enregistrement BizHawk au rendu PC-98 de reference (dossier donne par REF) : derive du tempo, equilibre par bandes, ressemblance du spectre."""
import sys,os,wave,subprocess,numpy as np
from scipy.signal import resample_poly
R=os.path.dirname(os.path.dirname(os.path.abspath(__file__))); REF=os.environ['REF']; f,m=sys.argv[1:3]
def lit(p): w=wave.open(p); x=np.frombuffer(w.readframes(w.getnframes()),'<i2').reshape(-1,w.getnchannels()).astype(float).mean(1); sr=w.getframerate(); return resample_poly(x,1,2)if sr==44100 else x
x=lit(f)[int(float(os.environ.get('DEB','0'))*22050):]; src=R+'/../extraction/data/'+m; src=src if os.path.exists(src) else src+'.M2'; r=REF+'/w/tout_'+m.replace('/','_')+'.wav'
if not os.path.exists(r): subprocess.run([REF+'/ref_fmgen.exe',src,r,'45','0x3ff'],cwd=REF,check=True,capture_output=True)
y=lit(r); SR=22050; H=220; N=1024
def spec(a): k=np.lib.stride_tricks.sliding_window_view(a,N)[::H]*np.hanning(N); return np.abs(np.fft.rfft(k))
fq=np.fft.rfftfreq(N,1/SR); ed=np.geomspace(60,10500,33); B=np.array([(fq>=a)&(fq<b) if ((fq>=a)&(fq<b)).any() else np.arange(len(fq))==np.argmin(abs(fq-a)) for a,b in zip(ed,ed[1:])]).T.astype(float)
X,Y=spec(x)@B,spec(y)@B; lx,ly=np.log(X+30),np.log(Y+30); on=lambda l:np.maximum(np.diff(l,axis=0),0).sum(1); ox,oy=on(lx),on(ly)
def cal(a,b,lo,hi):                                                 # decalage de b dans a, sur les 32 bandes a la fois
    a=a[lo:hi+len(b)]; a=a-a.mean(0); b=b-b.mean(0); L=len(a)+len(b); s=np.fft.irfft((np.fft.rfft(a,L,0)*np.conj(np.fft.rfft(b,L,0))).sum(1),L)[:max(1,len(a)-len(b)+1)]; return lo+int(np.argmax(s))
d0=cal(lx,ly[:1000],0,1800); d=[cal(lx,ly[i:i+400],max(0,d0+i-60),d0+i+60)-i-d0 for i in range(0,min(len(ly),len(lx)-d0)-500,400)]
n=min(len(ly),len(lx)-d0-1); a,b=lx[d0:d0+n],ly[:n]; print(m,'debut %.2f s ; derive (ms) :'%(d0*H/SR),' '.join('%+d'%(v*H/SR*1000) for v in d))
g=10*np.log10((X[d0:d0+n]**2).mean(0)/(Y[:n]**2).mean(0)); g-=np.median(g); print('  ecart par bande (dB) :',' '.join('%d:%+.0f'%(ed[i],g[i]) for i in range(0,32,2)))
c=[np.corrcoef(a[:,i],b[:,i])[0,1] for i in range(32)]; print('  ressemblance %.3f (graves %.2f, medium %.2f, aigus %.2f) ; frappes %.2f'%(np.mean(c),np.mean(c[:11]),np.mean(c[11:22]),np.mean(c[22:]),np.corrcoef(ox[d0:d0+n-1],oy[:n-1])[0,1]))
