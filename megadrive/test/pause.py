# La musique continue pendant la pause : niveau sonore avant et pendant chaque pause (essai : LEN=5000 PAUSES=8 DUREE=200 bash test/pause.sh dossier n1 b2)
import sys,wave,numpy as np
O=sys.argv[1]
for n in sys.argv[2:]:
    w=wave.open(f'{O}/{n}.wav'); sr=w.getframerate(); x=np.frombuffer(w.readframes(w.getnframes()),np.int16).reshape(-1,w.getnchannels()).mean(1)
    f=sr/59.9227; rms=lambda a,b:float(np.sqrt((x[int(a*f):int(b*f)]**2).mean()+1e-9)); P=[]; R=[]
    for l in open(f'test/res/{n}.txt'):
        k,v=l.split(); (P if k=='P' else R if k=='R' else []).append(int(v))
    k=[(a,b) for a,b in zip(P,R) if b*f<len(x)]
    en=[rms(a+3,b) for a,b in k]; av=[rms(a-45,a-3) for a,b in k]; tr=[min(rms(t,t+15) for t in range(a+3,b-15,5)) for a,b in k]
    print(n,len(k),'pauses | niveau en jeu %.0f, en pause %.0f, passage le plus faible (1/4 s) %.0f'%(np.mean(av),np.mean(en),min(tr)))
