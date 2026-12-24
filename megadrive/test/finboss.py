import sys,numpy as np; from scipy.io import wavfile
D=sys.argv[1]
for m in sys.argv[2:]:
    sr,x=wavfile.read(f'{D}/{m}.wav'); x=x.astype(float); x=x.mean(1) if x.ndim>1 else x; F=sr/59.9227
    print('==',m,round(len(x)/F)); L=[l.split() for l in open(f'test/res/{m}.txt')]
    for (a,b),(c,d) in zip(L,L[1:]):
        b=int(b);d=int(d)
        if d-b<20 and '10_' in a: continue
        y=x[int(b*F):int(d*F)]; k=max(1,len(y)//12) if d-b>12 else len(y); 
        if len(y)<100: print(b,a,d-b); continue
        print(b,a,d-b,' '.join('%d'%(20*np.log10(np.std(y[i*k:(i+1)*k])/32768+1e-5)) for i in range(len(y)//k)))
