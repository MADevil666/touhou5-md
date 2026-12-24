"""python test/son.py dossier_wav : compare titre/niveau/sara/niveau2/louise/niveau3/alice/niveau4/duo/yuki/mai/niveau5/yumeko/niveau6/shinki/niveau7/exalice/galerie/fin0/fin1/fin2/generique.wav (enregistres par son.lua) aux partitions PMD.
Pour chaque decalage en demi-tons, correlation du chroma entendu et du chroma attendu ; 0 doit gagner nettement."""
import sys,os,wave,numpy as np
sys.dont_write_bytecode=True
R=os.path.dirname(os.path.dirname(os.path.abspath(__file__))); sys.path.insert(0,R+'/gen')
from pmd import Song
H=1/30
for n,f in(('titre','D1/OP.M2'),('niveau','D2/ST00.M2'),('sara','D2/ST00B.M2'),('niveau2','D2/ST01.M2'),('louise','D2/ST01B.M2'),('niveau3','D2/ST02.M2'),('alice','D2/ST02B.M2'),('niveau4','D2/ST03.M2'),('duo','D2/ST03B.M2'),('yuki','D2/ST03C.M2'),('mai','D2/ST03D.M2'),('niveau5','D2/ST04.M2'),('yumeko','D2/ST04B.M2'),('niveau6','D2/ST05.M2'),('shinki','D2/ST05B.M2'),('niveau7','D2/ST06.M2'),('exalice','D2/ST06B.M2'),('galerie','D1/EXED.M2'),('fin0','D1/ED00.M2'),('fin1','D1/ED01.M2'),('fin2','D1/ED02.M2'),('generique','D1/STAFF.M2')):
    if not os.path.exists(sys.argv[1]+f'/{n}.wav'): continue
    w=wave.open(sys.argv[1]+f'/{n}.wav'); sr=w.getframerate(); x=np.frombuffer(w.readframes(w.getnframes()),np.int16).reshape(-1,w.getnchannels()).astype(float)
    pk=np.abs(x).max(); clip=(np.abs(x)>=32767).mean(); m=x.mean(1); N=8192; hop=int(sr*H); win=np.hanning(N); fq=np.fft.rfftfreq(N,1/sr); ok=(fq>100)&(fq<2200)
    pc=np.round(12*np.log2(fq[ok]/440)+69).astype(int)%12; T=(len(m)-N)//hop; C=np.zeros((T,12))
    for t in range(T):
        s=np.sqrt(np.abs(np.fft.rfft(m[t*hop:t*hop+N]*win))[ok]); C[t]=np.bincount(pc,s,12)
    s=Song(R+'/../extraction/data/'+f).run(); E=np.zeros((int(s.time[-1]/H)+2,12)); on={}
    ev=sorted(s.ev,key=lambda e:e[0]); cur={}
    def fill(p,t):
        if p in cur: k,t0=cur.pop(p); E[int(t0/H):max(int(t0/H)+1,int(t/H)),k]+=1
    for tk,p,k,v in ev:
        t=s.time[tk]
        if k=='note': 
            fill(p,t); cur[p]=(int(np.argmin([abs(v[1]-q) for q in __import__('pmd').FNUM])),t)
        elif k=='off': fill(p,t)
    z=lambda a:(a-a.mean(1,keepdims=True))/(a.std(1,keepdims=True)+1e-9)
    Ez,Cz=z(E),z(C); best=[]; L=int(30/H)
    for sh in range(12):
        Q=np.roll(Ez[:L],sh,1); sc=[(Q*Cz[o:o+L]).mean() for o in range(0,min(T-L,int(32/H)))]; best.append((max(sc),int(np.argmax(sc))*H))
    print(n,'crete %.0f%% ecretage %.4f%% rms %.0f'%(pk/327.67,clip*100,m.std()),'| debut %.2fs'%best[0][1],'| correlation 0 demi-ton %.2f, meilleure autre %.2f'%(best[0][0],max(b[0] for b in best[1:])))
    o=int(best[0][1]/H); K=min(len(E),T-o); q=(Ez[:K]*Cz[o:o+K]).mean(1); print('   par tranche de 5 s:',' '.join('%.2f'%q[i:i+int(5/H)].mean() for i in range(0,K,int(5/H))))
    # derive : meilleur calage local (+-1 s) de chaque tranche de 5 s, et notes attendues par tranche
    r=[]
    for i in range(0,K-150,150):
        v=[(Ez[i:i+150]*Cz[o+i+d:o+i+d+150]).mean() if o+i+d>=0 and o+i+d+150<=T else -9 for d in range(-30,31)]; r.append('%+.2f'%((int(np.argmax(v))-30)*H))
    print('   calage local (s):',' '.join(r)); print('   voix FM actives :',' '.join('%.1f'%E[i:i+150].sum(1).mean() for i in range(0,K-150,150)))
    # fin d'enregistrement : la bonne tonalite gagne-t-elle encore, et quelles notes sont attendues ?
    i=K-300; print('   10 dernieres s, correlation par demi-ton :',' '.join('%.2f'%(np.roll(Ez[i:K],h,1)*Cz[o+i:o+K]).mean() for h in range(12))); print('   chroma attendu',(E[i:K].mean(0)).round(1),'\n   chroma entendu',(C[o+i:o+K].mean(0)/C[o+i:o+K].mean()).round(2))
