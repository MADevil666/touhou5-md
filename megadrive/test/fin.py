# notes tenues : pics du spectre qui ne bougent pas pendant plus de 2,5 s
import sys,numpy as np; from scipy.io import wavfile
D=sys.argv[1]
for m in sys.argv[2:]:
    sr,x=wavfile.read(f'{D}/{m}.wav'); x=x.astype(float); x=x.mean(1) if x.ndim>1 else x; F=sr/59.9227; H=int(sr*.1); N=8192; w=np.hanning(N); T=(len(x)-N)//H
    P=np.array([np.abs(np.fft.rfft(x[t*H:t*H+N]*w))/N*4 for t in range(T)]); f=np.arange(P.shape[1])*sr/N; P=20*np.log10(P/32768+1e-7); print('==',m,'duree',round(len(x)/sr,1),'s'); res=[]
    for k in range(int(60*N/sr),int(4000*N/sr)):
        pic=(P[:,k]>-62)&(P[:,k]>=P[:,k-1])&(P[:,k]>=P[:,k+1])&(P[:,k]>np.maximum(P[:,k-3],P[:,k+3])+6); d=0
        for t in range(T+1):
            if t<T and pic[t]: d+=1
            else:
                if d>=25: res.append((t-d,d,round(f[k]),round(P[t-d:t,k].mean())))
                d=0
    for t,d,h,l in sorted(res): print('image %5d  %.1f s  %d Hz  %d dB'%(t*H/F,d*.1,h,l))
    lv=[int(20*np.log10(np.std(x[int(i*sr):int((i+1)*sr)])/32768+1e-6)) for i in range(int(len(x)/sr))]; print(lv)
