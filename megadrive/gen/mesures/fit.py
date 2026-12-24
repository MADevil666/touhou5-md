"""Analyse des percussions du PC-98 -> parametres de synthese (gen/drums.json). Aucun echantillon n'est garde : enveloppes et hauteurs seulement."""
from rend import *; from scipy.signal import butter,sosfiltfilt,hilbert,resample_poly; import json,struct,sys
G=10**((4.02-6)/20); SR=13300; HOP=.004
bp=lambda x,a,b,sr=44100: sosfiltfilt(butter(3,[a,b],'band',fs=sr,output='sos'),x)
def vgm(cmds,f):                                               # petit VGM de mesure
    out=bytes(cmds)+b'\x62'*120+b'\x66'; h=bytearray(0x80); h[:4]=b'Vgm '; P=lambda o,v:struct.pack_into('<I',h,o,v); P(8,0x160); P(4,0x80+len(out)-4); P(0xC,3579545); P(0x18,120*735); P(0x2C,7670454); P(0x34,0x4C); struct.pack_into('<HBB',h,0x28,9,16,0); open(f,'wb').write(h+out)
vgm([0x50,0x9F,0x50,0xBF,0x50,0xDF,0x50,0xE4,0x50,0xF0],'w/bruit.vgm'); psg=md('w/bruit.vgm',1.5 and 2,0x3ff,700.)[8000:70000]
r=np.random.default_rng(1).uniform(-110,110,SR); r=np.round(r+128).astype(np.uint8)
s=bytearray([0x52,0x2B,0x80])+b'\x67\x66\x00'+struct.pack('<I',len(r))+r.tobytes()+bytes((0x90,0,2,0,0x2A,0x91,0,0,1,0,0x92,0))+struct.pack('<I',SR)+bytes((0x52,0xB6,0xC0,0x95,0,0,0,0,0x50,0x9F,0x50,0xBF,0x50,0xDF,0x50,0xFF)); vgm(s,'w/pcm.vgm'); pcm=md('w/pcm.vgm',2,0x3ff,700.)[3000:40000]
BN=[(700,1200),(1200,2000),(2000,3000),(3000,4200),(4200,5400),(5400,6500)]; BH=[(7000,9500),(9500,13000)]
rms=lambda x:np.sqrt((x**2).mean()); U=np.array([rms(bp(psg,*b)) for b in BN+BH]); V=np.array([rms(bp(pcm,*b)) for b in BN+BH]); rb=np.array([rms(bp(r-128.,b[0],min(b[1],6600),SR)) for b in BN])
unit=np.median(V[:4]/rb[:4]); print('PSG bruit par bande (dB)',np.round(20*np.log10(U),1)); print('PCM : une unite du DAC =',round(unit,2),'; bandes',np.round(20*np.log10(V),1))
HIT={0:[('D2/ST00B',52,29.444),('D1/EXED',50,7.062)],1:[('D1/ED00',54,13.092),('D1/ED00',54,12.669)],6:[('D2/ST00B',51,0.),('D2/ST03D',51,32.151)],7:[('D2/ST04B',52,2.243),('D2/ST01',51,4.112)],8:[('D1/STAFF',55,6.314),('D1/NAME',54,15.203)],9:[('D1/ED01',56,21.6),('D1/EXED',55,30.738)]}
def env(x,n): e=np.array([rms(x[max(0,int((i*HOP-.003)*44100)):int((i*HOP+.003)*44100)+1]) for i in range(n)]); return e
res={}
for b,L in HIT.items():
    P=[]
    for f,rv,t in L:
        x=ref(f,90,0x200)*G*10**(.75*(52-rv)/20); x=sosfiltfilt(butter(2,28,'high',fs=44100,output='sos'),x); a=int(t*44100); y=np.zeros(44100//2+2205); z=x[max(0,a-2205):a+22050]; y[2205-min(a,2205):][:len(z)]=z[:len(y)]
        e=np.abs(bp(y,60,12000)); on=int(np.argmax(e>.12*e.max())); P.append((y,on/44100-.05))
    print('frappe',b,'retards ms',[round(q[1]*1000,1) for q in P],'crete',[round(abs(q[0]).max()) for q in P])
    y,o=P[0]; y=y[int((o+.05)*44100)-44:]; n=int(.36/HOP); o={'attaque_ms':round(P[0][1]*1000,1)}
    o['bruit']=[[round(float(v),2) for v in env(bp(y,*q),n)] for q in BN]; o['aigu']=[[round(float(v),2) for v in env(bp(y,*q),n)] for q in BH]; o['graves']=[]
    for lo,hi in((30,110),(110,260),(260,700)):
        c=hilbert(bp(np.pad(y,(4410,0)),lo,hi))[4410:]; am=abs(c); fr=np.gradient(np.unwrap(np.angle(c)))*44100/2/np.pi
        k=[slice(max(0,int((i*HOP-.004)*44100)),int((i*HOP+.004)*44100)+1) for i in range(n)]; o['graves'].append([[round(float(am[q].mean()),1) for q in k],[round(float(np.clip((fr[q]*am[q]).sum()/(am[q].sum()+1e-9),lo*.8,hi*1.1)),1) for q in k],round(float(np.angle(c[0])),2)])
    res[b]=o
    db=lambda v:' '.join('%3.0f'%(20*np.log10(max(q,.1))) for q in v[::6])
    for nme,q in zip(('30','110','260'),o['graves']): print('  grave',nme,db(q[0]),'| Hz',q[1][:20:5])
    for q,e in zip(BN+BH,o['bruit']+o['aigu']): print('  %5d'%q[0],db(e))
json.dump({'pas':HOP,'psg':[round(float(v),2) for v in U],'dac':float(unit),'bandes':BN,'aigus':BH,'frappes':res},open('drums.json','w'))
