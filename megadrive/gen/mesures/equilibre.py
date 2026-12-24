"""python equilibre.py dossier mode:morceau ... : niveau reel de la FM, du PSG et de la batterie dans un enregistrement de la ROM, par rapport au PC-98.
Le spectre de puissance enregistre est decompose sur les rendus PC-98 des trois familles (FM seule, SSG seul, rythme seul), cales dans le temps."""
import sys; from rend import *; from scipy.signal import stft; from scipy.optimize import nnls
SEC=40; H=441; N=2048
def sp(x): f,t,Z=stft(x,44100,nperseg=N,noverlap=N-H); return f,abs(Z)**2
ED=np.geomspace(55,6500,48)
def bd(x): f,P=sp(x); return np.array([P[(f>=a)&(f<max(b,a+22))].sum(0) for a,b in zip(ED,ED[1:])])
def un(q):
    m,k=q.split(':'); x=load(f'{sys.argv[1]}/{m}/{m}.wav') if m!='essai' else np.concatenate([np.zeros(50000),.7*ref(k,SEC,0x3f)+.5*ref(k,SEC,0x1c0)+.35*ref(k,SEC,0x200)]); R=[bd(ref(k,SEC,z)) for z in(0x3f,0x1c0,0x200)]; X=bd(x); T=sum(R)
    a=np.log(X+1e2); b=np.log(T+1e2)[:,:1500]; a=a-a.mean(1,keepdims=True); b=b-b.mean(1,keepdims=True); L=a.shape[1]+b.shape[1]
    s=np.fft.irfft((np.fft.rfft(a,L)*np.conj(np.fft.rfft(b,L))).sum(0),L)[:a.shape[1]-1500]; d=int(np.argmax(s)); n=min(X.shape[1]-d,T.shape[1])-20
    X=X[:,d:d+n]; R=[r[:,:n] for r in R]
    k9=np.ones(9)/9; li=lambda z:np.apply_along_axis(lambda v:np.convolve(v,k9,'same'),1,z)[:,::5]     # 90 ms : efface l'ecart de calage
    X=li(X); R=[li(r) for r in R]; w=1/(X+.02*X.mean()); g=None                                          # erreur relative : les passages faibles comptent autant
    for i in range(12):
        A=np.stack([(r*w).ravel() for r in R],1); g,_=nnls(A,(X*w).ravel()); w=1/(sum(c*r for c,r in zip(g,R))+.02*X.mean())
    db=10*np.log10(g+1e-9); e=[10*np.log10(r.mean()+1e-9) for r in R]; B=[]
    for lo,hi in((55,150),(150,400),(400,1500),(1500,3500),(3500,6500)):           # detail par bande ; -- = famille negligeable dans cette bande
        z=(ED[:-1]>=lo)&(ED[:-1]<hi); W=1/(sum(c*r[z] for c,r in zip(g,R))+.02*X[z].mean()); A=np.stack([(r[z]*W).ravel() for r in R],1); h,_=nnls(A,(X[z]*W).ravel()); t=sum(r[z].mean() for r in R)
        B.append('/'.join('%+.0f'%(10*np.log10(c+1e-9)) if r[z].mean()>.06*t else '--' for c,r in zip(h,R)))
    return q,d/100,db,e,'  '.join(B)
for q,d,g,e,b in par([lambda q=q:un(q) for q in sys.argv[2:]]): print('%-18s %.2f | FM %+5.1f PSG %+5.1f bat %+5.1f | relatif a la FM : PSG %+5.1f bat %+5.1f | FM/PSG/bat par bande (<150 <400 <1500 <3500 <6500) : %s'%((q,d)+tuple(g)+(g[1]-g[0],g[2]-g[0],b)),flush=True)
