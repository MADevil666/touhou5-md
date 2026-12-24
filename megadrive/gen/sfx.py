"""Bruitages d'origine (MIKO.EFC) -> res/se01.wav ... : la banque PMD est interpretee, jouee sur la vraie voie FM d'une ROM
d'enregistrement (compilee dans un dossier temporaire), captee par BizHawk, puis decoupee en echantillons XGM2 (13,3 kHz).
A relancer seulement si la banque change : python gen/sfx.py   (build.bat data ne l'appelle pas)"""
import os,struct,subprocess,sys,tempfile,wave,re,shutil
import numpy as np
sys.dont_write_bytecode=True
from pmd import FNUM,CARR,s8
ROOT=os.path.dirname(os.path.dirname(os.path.abspath(__file__))); OLD=os.path.expanduser('~/Touhou5/tools')
GDK=os.environ.get('GDK',OLD+'/sgdk').replace('\\','/'); BIZ=os.environ.get('BIZHAWK',OLD+'/bizhawk')
PLUS={7:1.5,10:1.5,11:2.3}                       # vie gagnee, tir sans effet, objet ramasse : couverts par la musique au niveau d'origine
DOUX={7}                                         # sons aigus et tenus : au-dessus de 2,6 kHz, les copies parasites du DAC a 13,3 kHz (8,6 kHz pour 4,7) font gresiller
USED=[1,2,3,4,5,6,7,8,9,10,11,12,13,15]; SR=13300; TICK=72*1024/3993600; LINE=1/(59.9227*262); SLOT=4.2     # effets cadences par le timer A
d0=open(ROOT+'/../extraction/data/D2/MIKO.EFC','rb').read(); voices={}
a=0x258
while a+26<=len(d0) and d0[a+1:a+3]!=b'\xff\xff': voices[d0[a]]=d0[a+1:a+26]; a+=26
def play(n):
    """ecritures (instant, registre, valeur) d'un effet sur FM1"""
    d=bytearray(d0); a=struct.unpack_from('<H',d,2*n)[0]; W=[]; t=0
    vol=108; sh=0; v=None; lf=None; on=False; w=lambda r,x: W.append((t*TICK,r,x)); st=dict(dat=0); por=[0,0,0]
    def lfoinit(): st.update(dat=0,delay=lf[0],speed=lf[1]+1,step=lf[2],time=lf[3])
    def lfo():
        if st['delay']: st['delay']-=1; return
        if st['speed']!=1: st['speed']-=1; return
        st['speed']=lf[1]; st['dat']+=st['step']
        if st['time']!=255:
            st['time']-=1
            if st['time']==0: st['time']=lf[3]*2; st['step']=-st['step']
    def freq(o,f):
        while f>=0x4d4:
            o+=1
            if o<8: f-=0x26a
            else: o=7; f=min(f,0x7ff); break
        while f<0x26a:
            o-=1
            if o>=0: f+=0x26a
            else: o=0; f=max(8,f); break
        x=min(2047,int(round(f*(7987200/7670454)))); w(0xA4,o<<3|x>>8); w(0xA0,x&255)
    def nt(b): k=(b>>4)*12+(b&15)+sh; return k//12,FNUM[k%12]
    def tl():
        for o in range(4):
            if CARR[v[24]&7]&(0x10,0x40,0x20,0x80)[o]: w(0x40+4*o,max(0,min(127,v[4+o]+127-vol)))
    use=False; tie=False
    while d[a]!=0x80:
        b=d[a]; a+=1
        if b==0xff:
            v=voices[d[a]]; a+=1; w(0x28,0)
            for o in range(4): w(0x40+4*o,127); w(0x80+4*o,127)
            w(0xB0,v[24])
            for g,r in((0,0x30),(4,0x40),(8,0x50),(12,0x60),(16,0x70),(20,0x80)):
                for o in range(4):
                    if g!=4 or not CARR[v[24]&7]&(0x10,0x40,0x20,0x80)[o]: w(r+4*o,v[g+o])
        elif b==0xfd: vol=d[a]; a+=1
        elif b==0xf3: vol=max(0,vol-4)
        elif b==0xf4: vol=min(127,vol+4)
        elif b==0xf5: sh=s8(d[a]); a+=1
        elif b==0xf2: lf=(d[a],d[a+1],s8(d[a+2]),d[a+3]); a+=4; lfoinit()
        elif b==0xf1: use=d[a]&1; a+=1; lfoinit()
        elif b==0xfb: tie=True
        elif b==0xf9: d[struct.unpack_from('<H',d,a)[0]+1]=0; a+=2
        elif b==0xf8:
            d[a+1]+=1; a=a+4 if d[a]==d[a+1] else struct.unpack_from('<H',d,a+2)[0]+2
        elif b<0x80 or b==0xda:
            por=[0,0,0]
            if b==0xda:
                o,f=nt(d[a]); o2,f2=nt(d[a+1]); L=d[a+2]; a+=3; x=(o2-o)*0x26a+f2-f; q=int(x/L); por=[0,q,x-q*L]
            else: o,f=nt(b); L=d[a]; a+=1
            if use:
                if not tie: lfoinit()
                lfo()
            tl(); freq(o,f+(st['dat'] if use else 0)); w(0x28,0xF0); tie=False
            for i in range(L):
                t+=1
                if i==L-1: break
                old=(st['dat'],por[0])
                if use: lfo()
                if por[1] or por[2]: por[0]+=por[1]+np.sign(por[2]); por[2]-=np.sign(por[2])
                if old!=(st['dat'],por[0]): freq(o,int(f+por[0]+(st['dat'] if use else 0)))
            if d[a]!=0xfb: w(0x28,0)
        else: raise ValueError('commande %02x'%b)
    for o in range(4): w(0x40+4*o,127); w(0x80+4*o,127)                      # le pilote coupe la voie a la fin de l'effet
    return W,t*TICK
# ------------------------------------------------ ROM d'enregistrement : etalon DAC (carre plein niveau), puis un effet tous les SLOT s
ev=[(0.3,0x2B,0x80)]+[(.3+i*.002,0x2A,0xFF if i&1 else 0x01) for i in range(100)]+[(.51,0x2A,0x80),(.52,0x2B,0),(.53,0xB4,0xC0)]; dur={}
for k,n in enumerate(USED): W,dur[n]=play(n); ev+=[(1+k*SLOT+t,r,x) for t,r,x in W]; assert dur[n]<SLOT-.3,(n,dur[n])
T=tempfile.mkdtemp(prefix='mdt5sfx'); os.makedirs(T+'/src')
rows=[]; last=0
for t,r,x in ev: l=int(round(t/LINE)); rows.append('{%d,%d,%d}'%(l-last,r,x)); last=l
open(T+'/src/main.c','w').write('#include <genesis.h>\nstatic const struct{u16 dt; u8 r,v;} E[]={'+',\n'.join(rows)+'''};
int main(bool h){ volatile u8* ym=(u8*)0xA04000; volatile u16* hv=(u16*)0xC00008; SYS_disableInts(); Z80_requestBus(TRUE);
 u8 l=*hv>>8; u32 now=0,due=0;
 for(u16 i=0;i<sizeof(E)/4;i++){ due+=E[i].dt; while(TRUE){ u8 c=*hv>>8; if(c!=l){l=c;now++;} if(now>=due)break; }
  while(*ym&0x80); ym[0]=E[i].r; asm volatile("nop\\nnop\\nnop"); ym[1]=E[i].v; }
 while(TRUE); return 0; }''')
env=dict(os.environ,GDK=GDK); p=subprocess.run([GDK+'/bin/make.exe','-f',GDK+'/makefile.gen','release'],cwd=T,env=env,capture_output=True,text=True)
assert os.path.exists(T+'/out/rom.bin'),p.stdout+p.stderr
c=open(ROOT+'/test/cfg.ini',encoding='utf-8').read(); c,n1=re.subn(r'"Filter": 1','"Filter": 0',c); c,n2=re.subn(r'"GenesisFMSoundChip": 0','"GenesisFMSoundChip": 2',c); assert n1==n2==1
open(T+'/cfg.ini','w',encoding='utf-8').write(c); open(T+'/a.lua','w').write('client.unpause() client.speedmode(6400) while true do emu.frameadvance() end')
nf=int((3+len(USED)*SLOT)*60)
subprocess.run([BIZ+'/EmuHawk.exe','--config='+T+'/cfg.ini','--lua='+T+'/a.lua','--dump-type=wave','--dump-name='+T+'/o.wav','--dump-length=%d'%nf,'--dump-close',T+'/out/rom.bin'],cwd=BIZ,timeout=90,capture_output=True)
w=wave.open(T+'/o.wav'); fr=w.getframerate(); x=np.frombuffer(w.readframes(w.getnframes()),np.int16).reshape(-1,2).astype(float).mean(1)
w.close()
i0=int(np.argmax(np.abs(x-np.median(x[:2000]))>1000)); cal=x[i0+int(.05*fr):i0+int(.15*fr)]; amp=(np.percentile(cal,90)-np.percentile(cal,10))/2; print('etalon DAC %.0f a %.2f s'%(amp,i0/fr))
for k,n in enumerate(USED):
    s=i0+int((1-.3+k*SLOT)*fr); y=x[s-int(.05*fr):s+int((SLOT-.2)*fr)]; y=y-np.median(y[:int(.03*fr)])
    F=np.fft.rfft(y); q=np.fft.rfftfreq(len(y),1/fr); F*=np.clip((6300-q)/500,0,1); F*=10**(-np.clip((q-2600)/1400,0,1)*22/20)*2.2 if n in DOUX else 1; m=int(len(y)*SR/fr); y=np.interp(np.arange(m)/SR,np.arange(len(y))/fr,np.fft.irfft(F,len(y)))/amp*127*.75*PLUS.get(n,1)      # .75 : suit la baisse de la musique (FMDB dans music.py)
    g=np.where(np.abs(y)>1)[0]; b=max(0,g[0]-4); e=g[-1]+20; z=y[b:e]; cl=(np.abs(z)>127).mean(); z=np.clip(np.round(z),-127,127); 
    with wave.open(ROOT+'/res/se%02d.wav'%n,'wb') as o: o.setnchannels(1); o.setsampwidth(1); o.setframerate(SR); o.writeframes(bytes((z+128).astype(np.uint8)))
    sp=np.abs(np.fft.rfft(z)); print('se%02d duree partition %.2f s, son %.2f s, crete %3.0f, ecrete %.2f%%, dominante %.0f Hz'%(n,dur[n],len(z)/SR,np.abs(z).max(),cl*100,np.argmax(sp)*SR/len(z)))
shutil.copy(T+'/o.wav',sys.argv[1]) if len(sys.argv)>1 else None
shutil.rmtree(T)
