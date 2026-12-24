"""Interprete du format musical PMD (.M2, PC-98), ecrit d'apres le comportement du pilote. Lecture seule, aucun son.
Song(chemin).run() -> evenements (tick, partie, type, donnees) + instants reels des ticks + boucle.
Seules les commandes rencontrees dans les morceaux convertis sont gerees ; toute autre leve une erreur."""
import struct,math
FNUM=[0x26a,0x28f,0x2b6,0x2df,0x30b,0x339,0x36a,0x39e,0x3d5,0x410,0x44e,0x48f]
TUNE=[0xee8,0xe12,0xd48,0xc89,0xbd5,0xb2b,0xa8a,0x9f3,0x964,0x8dd,0x85e,0x7e6]
ARG={0xff:1,0xfe:1,0xfd:1,0xfb:0,0xfa:2,0xf9:2,0xf8:4,0xf7:2,0xf6:0,0xf5:1,0xf4:0,0xf3:0,0xf2:4,0xf1:1,0xf0:4,0xda:3,0xd6:2,0xcb:1,0xb7:1,0xe8:1,0xe3:1,0xe2:1,0xd5:2,0xca:1,0xbb:1,0xb2:1,0xdf:1}
CARR=[0x80,0x80,0x80,0x80,0xa0,0xe0,0xe0,0xf0]
TA=1024*144/7987200                                    # periode du timer A, qui cadence les LFO
s8=lambda v: v-256 if v>127 else v
class Part:
    def __init__(p,i,adr): p.i=i; p.fm=i<6; p.adr=adr; p.leng=1; p.kof=True; p.hold=False; p.note=None; p.last=0x0f; p.vol=108 if p.fm else 8; p.q=0; p.qd=0; p.det=0; p.sh=p.shd=0; p.loop=None; p.loops=[]; p.voice=None; p.env=(0,0,0,0); p.ef=3; p.ev=0; p.cnt=[0,0,0]; p.tie=False; p.out=None; p.lsw=0; p.l2=(0,0,0,0); p.l=[0,0,0,0]; p.ld=0; p.wave=0; p.md=[0,0,0]; p.mc=p.mc2=255; p.po=[0,0,0]; p.base=None; p.tick=0
class Song:
    def __init__(s,path):
        d=open(path,'rb').read(); s.d=bytearray(d[1:]); s.t=struct.unpack_from('<13H',s.d); s.ev=[]; s.time=[]; s.vd=dict(fm=0,ssg=0,rhy=0); s.tempo48=0; s.tb=200; s.rv=0x30; s.nta=0
        s.voices={}; a=s.t[12]
        while a+26<=len(s.d) and not(s.d[a]==0 and s.d[a+1]==0xff) and s.d[a:a+2]!=b'\xff\0': s.voices[s.d[a]]=bytes(s.d[a+1:a+26]); a+=26
        s.parts=[Part(i,s.t[i]) for i in range(9) if s.used(s.t[i])]; s.k=Part(10,s.t[10]); s.k.r=None
    def used(s,a):                                    # une partie sans aucune note est ignoree
        while s.d[a]>=0x80:
            b=s.d[a]
            if b==0x80: return False
            a+=1+s.nargs(a)
        return True
    def nargs(s,a):
        b=s.d[a]; n=s.d[a+1]
        if b==0xfc: return 1 if n<251 else 2
        if b==0xc0: return 2 if n>=2 else 1
        if b not in ARG: raise ValueError('commande PMD %02x non geree'%b)
        return ARG[b]
    def w(s,a): return struct.unpack_from('<H',s.d,a)[0]
    def settempo(s,v): s.tempo48=max(18,min(255,v)); q,r=divmod(0x112c,s.tempo48); s.tb=256-q-(1 if r>=128 else 0)
    def cmd(s,p,a,tick):
        d=s.d; b=d[a]; n=s.nargs(a); x=d[a+1:a+1+n]; a+=1+n
        if b==0xff:
            if p.fm: p.voice=x[0]; s.ev.append((tick,p.i,'voice',s.voices[x[0]]))
        elif b==0xfe: p.q=x[0]
        elif b==0xfd: p.vol=x[0]
        elif b==0xfc:
            if n==1: s.tb=x[0]; s.tempo48=min(255,(0x112c*2//(256-s.tb)+1)//2)
            elif x[0]==0xff: s.settempo(x[1])
            elif x[0]==0xfe: raise ValueError('T+-')
            else: s.settempo(s.tempo48+s8(x[1]))
        elif b==0xfb: p.tie=True
        elif b==0xfa: p.det=struct.unpack('<h',x)[0]
        elif b==0xd5: p.det+=struct.unpack('<h',x)[0]
        elif b==0xf9: d[struct.unpack('<H',x)[0]+1]=0
        elif b==0xf8:
            if x[0]:
                d[a-3]+=1
                if d[a-3]==x[0]: return a
            return struct.unpack('<H',x[2:])[0]+2
        elif b==0xf7:
            q=struct.unpack('<H',x)[0]
            if d[q]-1==d[q+1]: return q+4
        elif b==0xf6: p.loop=a; p.loops=[tick]              # un second repere remplace le premier
        elif b==0xf5: p.sh=s8(x[0])
        elif b==0xb2: p.shd=s8(x[0])
        elif b==0xf4: p.vol=min(127,p.vol+4) if p.fm else min(15,p.vol+1)
        elif b==0xf3: p.vol=max(0,p.vol-4) if p.fm else max(0,p.vol-1)
        elif b==0xe3: p.vol=min(127 if p.fm else 15,p.vol+x[0])
        elif b==0xe2: p.vol=max(0,p.vol-x[0])
        elif b==0xf0:
            p.env=(x[0],s8(x[1]),x[2],x[3]); p.cnt=[x[0],x[2],x[3]]
        elif b==0xe8: s.rv=x[0]*(256-s.vd['rhy'])>>8
        elif b==0xc0:
            k={0xff:'fm',0xfd:'ssg',0xf9:'rhy',0xfb:None}.get(x[0],0)
            if k==0: raise ValueError('c0 %02x'%x[0])
            if k: s.vd[k]=x[1]
        elif b==0xf2: p.l2=(x[0],x[1],s8(x[2]),x[3]); s.lfoinit(p)
        elif b==0xf1: p.lsw=1 if x[0]&0xf8 else x[0]&7; s.lfoinit(p)
        elif b==0xcb: p.wave=x[0]
        elif b==0xdf: s.bar=x[0]                              # longueur de mesure : sert au minutage du generique
        elif b==0xd6: p.md=[x[0],x[0],s8(x[1])]
        elif b==0xb7:
            if x[0]&0x80: raise ValueError('second LFO')
            p.mc=p.mc2=x[0] or 255
        elif b==0xca and x[0]!=1: raise ValueError('LFO cale sur les ticks')
        return a                                       # ca 01 : LFO cale sur le timer A (toujours suppose ici) ; bb : second LFO, inutilise
    # ---- LFO logiciel de hauteur (forme 0, triangle) et portamento
    def lfoinit(s,p):
        p.ld=0; p.l=list(p.l2); p.l[1]+=1; p.mc=p.mc2
        if p.lsw&1 and p.wave: raise ValueError('forme de LFO %d'%p.wave)
        if p.lsw&2 and p.wave!=6: raise ValueError('LFO de volume, forme %d'%p.wave)     # forme 6 : montee simple puis palier
    def lfo(s,p):
        if not p.lsw&3: return False
        if p.l[0]: p.l[0]-=1; return False
        o=p.ld
        for _ in range(s.nta):
            if p.l[1]!=1:
                if p.l[1]!=255: p.l[1]-=1
                continue
            p.l[1]=p.l2[1]
            if p.wave==6:
                if p.l[3]:
                    if p.l[3]!=255: p.l[3]-=1
                    p.ld+=p.l[2]
                continue
            p.ld+=p.l[2]
            if p.ld==0:                                # profondeur variable, a chaque passage par zero
                p.md[0]=(p.md[0]-1)&255
                if p.md[0]==0:
                    p.md[0]=p.md[1]
                    if p.mc:
                        if p.mc<=127: p.mc-=1
                        q=abs(p.l[2])+p.md[2]; q=q if q<128 else(0 if p.md[2]<0 else 127); p.l[2]=-q if p.l[2]<0 else q
            if p.l[3]!=255:
                p.l[3]-=1
                if p.l[3]==0: p.l[3]=2*p.l2[3]; p.l[2]=-p.l[2]
        return p.ld!=o
    def lfonote(s,p,rest,tie):
        if not rest and not tie and p.lsw&3 and not p.lsw&4: s.lfoinit(p)
        s.lfo(p)
    def fmfreq(s,p):
        o,f=p.base; f+=p.po[0]+p.det+(p.ld if p.lsw&1 else 0)
        while f>=0x4d4 and o<7: f-=0x26a; o+=1
        while f<0x26a and o>0: f+=0x26a; o-=1
        return o,max(8,min(2047,f))
    def ssgfreq(s,p): return p.base+p.po[0]-p.det-(p.ld if p.lsw&1 else 0)
    def fmvol(s,p):                                    # volume courant, avec sa montee eventuelle
        v=((256-s.vd['fm'])*p.vol)>>8
        return min(255,max(0,v+p.ld)) if p.lsw&2 and v else v
    def glide(s,p,tick):                               # a chaque tick entre deux notes
        c=s.lfo(p)
        if c and p.lsw&2:
            c=False
            if p.fm and p.base is not None: s.ev.append((tick,p.i,'fvol',s.fmvol(p)))
        if p.po[1] or p.po[2]:
            p.po[0]+=p.po[1]; c=True
            if p.po[2]: q=1 if p.po[2]>0 else -1; p.po[2]-=q; p.po[0]+=q
        if c and p.base is not None: s.ev.append((tick,p.i,'freq',s.fmfreq(p)) if p.fm else (tick,p.i,'tone',s.ssgfreq(p)))
    # ---- enveloppe logicielle SSG : un pas par tick
    def envstep(s,p):
        ar,dr,sr,rr=p.env; c=p.cnt
        if p.ef==0:
            c[0]-=1
            if c[0]==0: p.ef=1; p.ev=dr
        elif p.ef!=2:
            if p.ef==3: return
            if c[1]:
                c[1]-=1
                if c[1]==0: c[1]=sr; p.ev=max(-15,p.ev-1)
        elif c[2]==0: p.ev=-15
        else:
            c[2]-=1
            if c[2]==0: c[2]=rr; p.ev=max(-15,p.ev-1)
    def ssgvol(s,p,tick):
        v=((256-s.vd['ssg'])*p.vol)>>8; v=max(0,min(15,v+p.ev)) if v>0 and p.ef!=3 else 0
        if v!=p.out: p.out=v; s.ev.append((tick,p.i,'vol',v))
    def step(s,p,tick):
        d=s.d; p.leng-=1
        if not p.kof and not p.hold and p.leng<=p.qd:
            p.kof=True
            if p.note is not None:
                if p.fm: s.ev.append((tick,p.i,'off',None))
                else: p.ef=2
        if p.leng==0:
            a=p.adr
            while d[a]>=0x80 and d[a]!=0xda:
                if d[a]==0x80:
                    if p.loop is None: p.leng=1<<30; return
                    a=p.loop; p.loops.append(tick)
                else: a=s.cmd(p,a,tick)
            to=None
            if d[a]==0xda: n,to,p.leng=d[a+1:a+4]; a+=4
            else: n=d[a]; p.leng=d[a+1]; a+=2
            if n&15==12: n=p.last
            p.last=n
            if n&15==15: p.note=None
            else: p.note=max(0,min(95,(n>>4)*12+(n&15)+p.sh+p.shd))
            tr=lambda q:max(0,min(95,(q>>4)*12+(q&15)+p.sh+p.shd)); p.po=[0,0,0]; s.lfonote(p,p.note is None,p.tie)
            if to is not None:
                k=tr(to); q=(k//12-p.note//12)*0x26a+FNUM[k%12]-FNUM[p.note%12] if p.fm else s.period(k)-s.period(p.note)
                z=int(q/p.leng); p.po=[0,z,q-z*p.leng]
            if d[a]==0xc1: a+=1; p.qd=0
            else: p.qd=p.q
            if p.fm:
                if p.note is not None:
                    if p.tie is False or p.kof: pass
                    v=s.fmvol(p); p.base=(p.note//12,FNUM[p.note%12])
                    s.ev.append((tick,p.i,'note',s.fmfreq(p)+(v,p.tie)))
            else:
                if p.note is None or p.tie: s.envstep(p)
                else:
                    p.ef=0; p.ev=0; p.cnt=[p.env[0],p.env[2],p.env[3]]
                    if p.env[0]==0: p.ef=1; p.ev=p.env[1]
                s.ssgvol(p,tick)
                if p.note is not None:
                    p.base=s.period(p.note); s.ev.append((tick,p.i,'tone',s.ssgfreq(p)))
            p.adr=a; p.kof=False; p.hold=d[a]==0xfb; p.tie=False
        else:
            s.glide(p,tick)
            if not p.fm: s.envstep(p); s.ssgvol(p,tick)
    def period(s,n):
        o=n//12; t=TUNE[n%12]
        if o: t>>=o-1; t=(t>>1)+(t&1)
        return t
    def rhythm(s,p,tick):
        d=s.d; p.leng-=1
        if p.leng: return
        while True:
            while p.r is not None and d[p.r]!=0xff:    # motif en cours
                b=d[p.r]
                if b>=0xc0: p.r=s.cmd(p,p.r,tick); continue
                if b&0x80:
                    m=(b<<8|d[p.r+1])&0x3fff; p.r+=2
                    if m: s.ev.append((tick,10,'drum',(m,s.rv)))
                else: p.r+=1
                p.leng=d[p.r]; p.r+=1; return
            p.r=None; a=p.adr
            while d[a]>=0x80:
                if d[a]==0x80:
                    if p.loop is None: p.leng=1<<30; return
                    a=p.loop; p.loops.append(tick)
                else: a=s.cmd(p,a,tick)
            p.r=s.w(s.t[11]+2*d[a]); p.adr=a+1
    def run(s,maxt=60000):
        t=0.; last=0; allp=s.parts+[s.k]; fin=None
        for tick in range(maxt):
            s.time.append(t); ta=int(t/TA); s.nta=ta-last; last=ta
            for p in [q for q in s.parts if not q.fm]+[q for q in s.parts if q.fm]: s.step(p,tick)
            s.rhythm(s.k,tick); t+=(256-s.tb)*1152/3993600
            allp=[p for p in allp if p.loop is not None or p.leng<1<<29]      # partie terminee sans boucle : muette ensuite
            if not allp:                                # morceau sans boucle (jingle) : une seconde de silence tourne en boucle a la fin
                if fin is None: fin=tick
                if t-s.time[fin]>=2.2: st,n=fin+(tick-fin)//2,tick-fin-(tick-fin)//2-1; break
                continue
            if all(len(p.loops)>=2 for p in allp):      # boucles de longueurs differentes (generique) : plus petit multiple commun
                st=max(p.loops[0] for p in allp); n=math.lcm(*[p.loops[1]-p.loops[0] for p in allp])
                if tick>=st+n: break
        s.start,s.len=st,n; assert st+n<=tick and n<20000
        return s
if __name__=='__main__':
    import sys
    for f in sys.argv[1:]:
        s=Song(f).run(); a,b=s.time[s.start],s.time[s.start+s.len]; print(f,'parties',[p.i for p in s.parts],'debut boucle %.1fs fin %.1fs, %d evenements'%(a,b,len(s.ev)),'notes FM',sum(e[2]=='note' for e in s.ev),'masques',sorted({e[3] for e in s.ev if e[2]=='drum'}))
