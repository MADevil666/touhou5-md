"""Pour chaque combinaison de frappes : energie moyenne par bande et par tranche de 20 ms, PC-98 (fmgen) contre Megadrive."""
from rend import *; from scipy.signal import stft; import sys; sys.path.insert(0,HERE+'/..')
from pmd import Song
RES=sys.argv[1] if len(sys.argv)>1 else HERE+'/../../res/'; K=10**(4.02/20)
B=[0,120,250,500,1000,2000,4000,7000,11000,18000]; HOP=441; N=1024; SEC=60
def spec(x): f,t,Z=stft(x,44100,nperseg=N,noverlap=N-HOP); P=abs(Z)**2; return np.array([P[(f>=a)&(f<b)].sum(0) for a,b in zip(B,B[1:])])
T=[('D2/ST00','stage'),('D2/ST02','stage3'),('D2/ST02B','alice'),('D2/ST05B','shinki'),('D2/ST03','stage4'),('D1/EXED','cast')]
def run():
    a=par([lambda m=m: ref(m,SEC,0x200) for m,v in T]+[lambda v=v: md(RES+v+'.vgm',SEC,0x220,700.,RES[-4:-1]) for m,v in T]); acc={}
    for i,(m,v) in enumerate(T):
        R=spec(a[i]*K); M=spec(a[i+len(T)]); s=Song(D+m+'.M2').run(); ev={}
        for e in s.ev:
            if e[2]=='drum': t=s.time[e[0]]; ev[t]=(e[3][0],e[3][1])
        ts=sorted(ev); 
        for q,t in enumerate(ts):
            if t>SEC-1: break
            nx=ts[q+1]-t if q+1<len(ts) else 1; pv=t-ts[q-1] if q else 1
            if nx<.09 or pv<.09: continue
            k=int(round(t*100)); L=min(30,int(nx*100)-1); 
            for w,S in((0,R),(1,M)):
                d=acc.setdefault(ev[t][0],[np.zeros((9,30)),np.zeros((9,30)),np.zeros((2,30))]); d[w][:,:L]+=S[:,k:k+L]; d[2][w,:L]+=1
    return acc
if __name__=='__main__':
    A=run(); db=lambda q:10*np.log10(q+1e-2)
    for m in sorted(A,key=lambda m:-A[m][2][0,0])[:12]:
        d=A[m]; print('frappe',[b for b in range(11) if m>>b&1],'x',int(d[2][0,0]))
        for w,n in((0,'98'),(1,'MD')):
            q=d[w]/np.maximum(d[2][w],1)
            for a,b in((0,4),(5,9),(10,16)): print('  ',n,'%3d ms'%(a*10),' '.join('%5.1f'%v for v in db(q[:,a:b].mean(1))))
