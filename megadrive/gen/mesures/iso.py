from rend import *; import sys; sys.path.insert(0,HERE+'/..'); from pmd import Song; import pickle
F=['D1/OP','D2/ST00','D2/ST00B','D2/ST01','D2/ST01B','D2/ST02','D2/ST02B','D2/ST03','D2/ST03B','D2/ST03C','D2/ST03D','D2/ST04','D2/ST04B','D2/ST05','D2/ST05B','D2/ST06','D2/ST06B','D1/EXED','D1/ED00','D1/ED01','D1/STAFF','D1/NAME']
SEC=90; W=par([lambda f=f: ref(f,SEC,0x200) for f in F]); K=10**(4.02/20); best={}; lag=[]
for f,x in zip(F,W):
    s=Song(D+f+'.M2').run(); ev={}
    for e in s.ev:
        if e[2]=='drum': t=s.time[e[0]]; ev[t]=(ev.get(t,(0,0))[0]|e[3][0],e[3][1])
    ts=sorted(ev)
    for q,t in enumerate(ts):
        if t>SEC-1.5: break
        nx=ts[q+1]-t if q+1<len(ts) else 1.; pv=t-ts[q-1] if q else 1.
        if q==0 or pv>.5:
            y=abs(x[int((t-.05)*44100) if t>.05 else 0:int((t+.1)*44100)]); on=np.argmax(y>300); lag.append(on/44100-min(t,.05))
        g=min(nx,.5)+min(pv,.35)*.8; best.setdefault(ev[t],[]).append((g,nx,pv,f,t))
print('retards',np.round(sorted(lag),4)[:40])
for k in sorted(best,key=lambda k:(k[0],k[1])):
    b=sorted(best[k],reverse=True)[:2]
    if bin(k[0]).count('1')==1 or b[0][0]>.6: print([i for i in range(11) if k[0]>>i&1],'rv',k[1],'n',len(best[k]),[(round(q[1],3),round(q[2],3),q[3],round(q[4],3)) for q in b])
