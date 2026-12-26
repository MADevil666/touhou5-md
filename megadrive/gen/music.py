"""Musiques PC-98 (PMD) -> paquets XGM2 a plusieurs morceaux (gen/xgm2.py), un tick de partition = une image du pilote (timer B, tempo d'origine exact).
Voies : FM1-FM5 = parties FM, timbres et volumes d'origine ; echantillons 1 = grosse caisse, caisse claire, toms ; 2 = charlestons ; 3 = cymbales (bruitages prioritaires en jeu) ;
PSG 1-3 = parties SSG. Pas de bruit PSG. Sixieme partie FM (titre, fins...) : notes calculees d'avance par l'emulateur Nuked OPN2 (gen/rendu/vgm.exe) et jouees en echantillons."""
import sys; sys.dont_write_bytecode=True
from concurrent.futures import ProcessPoolExecutor
import numpy as np,struct,wave,os,json,subprocess,hashlib,collections,math
from scipy.signal import butter,sosfiltfilt,resample_poly
ROOT=os.path.dirname(os.path.dirname(os.path.abspath(__file__))); sys.path.insert(0,ROOT+'/gen'); D=ROOT+'/../extraction/data/'
import xgm2
CARR=[0x80,0x80,0x80,0x80,0xa0,0xe0,0xe0,0xf0]
SR=13317; CLK=3993600/2; FS98,FSMD=7987200/144,7670454/144
FMDB=4                                             # porteuses FM : 4 x 0,75 dB sous l'original
PSGA=3                                             # pas de 2 dB retires au PSG par rapport a la loi exacte du SSG
BAT=10**(4/20)                                     # batterie : drums.json est a -6 dB du PC-98 ; +4 = meme baisse que la FM a l'energie mesuree (gen/mesures)
# ------------------------------------------------ percussions : synthese d'apres les enveloppes mesurees (gen/drums.json)
DR=json.load(open(ROOT+'/gen/drums.json')); PAS=DR['pas']; FR={int(k):v for k,v in DR['frappes'].items()}
DAC=DR['dac']/2                                    # gen/rendu/vgm.exe rend le convertisseur deux fois trop fort face a la FM ; mesure dans BizHawk (deux puces) : carre a fond = sinus FM a fond + 2,6 dB
def lampe(v,n): return np.interp(np.arange(n)/SR,np.arange(len(v))*PAS,np.nan_to_num(np.array(v,float)))
def frappe(b):
    q=FR[b]; n=int(len(q['bruit'][0])*PAS*SR); x=np.zeros(n)
    for a,h,ph in q['graves']: x+=lampe(a,n)*np.cos(ph+2*np.pi*np.cumsum(lampe(h,n))/SR)
    r=np.random.default_rng(5+b).normal(size=n+2000)
    for i,(lo,hi) in enumerate(DR['bandes']):
        y=sosfiltfilt(butter(3,[lo,min(hi,6500)],'band',fs=SR,output='sos'),r)[1000:1000+n]; e=np.array(q['bruit'][i],float)
        if i==5 and b>6: e=np.sqrt(e**2+.35*np.array(q['aigu'][0],float)**2)      # une part de l'aigu perdu au-dela de 6,6 kHz
        x+=y/y.std()*lampe(e,n)
    return x/DAC
HIT={b:frappe(b) for b in FR}
def vite(x,k): return np.interp(np.arange(0,len(x)-1,k),np.arange(len(x)),x)
HIT[10]=HIT[9]; HIT[2]=vite(HIT[6],.8); HIT[3]=HIT[6]; HIT[4]=vite(HIT[6],1.25); HIT[5]=vite(HIT[1],1.7)[:900]
GR=((0,1,2,3,4,5,6),(7,8),(9,10))
def octets(x,seuil=1.4):                            # DAC 8 bits : ecretage doux, fin coupee, fondu de sortie
    x=np.where(np.abs(x)>90,np.sign(x)*(90+37*np.tanh((np.abs(x)-90)/37)),x); k=np.nonzero(np.abs(x)>seuil)[0]; x=x[:k[-1]+1 if len(k) else 1].copy(); n=min(64,len(x)); x[len(x)-n:]*=np.linspace(1,0,n)
    return np.clip(np.round(x),-127,127).astype(np.int8).tobytes()
def melange(m,rv):
    n=max(len(HIT[b]) for b in m); x=np.zeros(n)
    for b in m: x[:len(HIT[b])]+=HIT[b]
    return octets(x*BAT*10**(.75*(rv-52)/20))
# ------------------------------------------------ lecture d'un releve (gen/journaux : ecritures du vrai pilote PMD, tick par tick)
CAR=(0x10,0x40,0x20,0x80)                          # bits de CARR dans l'ordre des registres : S1, S3, S2, S4
def frequence(v): oc=v>>11&7; x=int(round((v&2047)*FS98/FSMD)); return (oc<<11|x) if x<2048 else (min(7,oc+1)<<11|x>>1)
def releve(nom):                                   # -> evenements par tick, durees des ticks, debut de boucle, longueur
    a=np.load(ROOT+'/gen/journaux/%s.npz'%nom)['arr_0'].tolist(); R=[0]*512; R[0x26]=200; ev=[]; tb=[]; dirty=[False]*6; on=[False]*6; tot=0x30; T=-1; st=[]; ssg=[None]*6
    def fm(c):                                     # etat complet d'une voie : (operateurs, TL, algorithme+panoramique, frequence)
        p=256 if c>2 else 0; i=c%3; return (tuple(R[p+r+i+4*o] for r in(0x30,0x50,0x60,0x70,0x80) for o in range(4))+(R[p+0xB0+i]&63,(R[p+0xB4+i]&0xF7) or 0xC0),tuple(R[p+0x40+i+4*o] for o in range(4)),frequence(R[p+0xA4+i]<<8|R[p+0xA0+i]))
    def clore():
        if T<0: return
        for c in range(6):
            if dirty[c] and on[c]: ev[T].append(('etat',c,fm(c)))
            dirty[c]=False
        for c in range(3):
            v=R[8+c]&15; d=R[2*c]|(R[2*c+1]&15)<<8
            if R[7]>>c&1 and c<2: v=0
            if (v,d)!=ssg[c]: ssg[c]=(v,d); ev[T].append(('ssg',c,(v,d)))
        tb.append(R[0x26])
    for r,v in a:
        if r==0xffff: clore(); T+=1; ev.append([]); st.append(v)
        elif r==0xfffe: ev[T].append(('bat',10,(v,R[0x11]&63)))
        elif r==0xfffc: R[10]=0
        elif r==0x28:
            c=(v&3)+(3 if v&4 else 0)
            if v>>4: ev[T].append(('on',c,fm(c))); on[c]=True; dirty[c]=False
            elif on[c]: ev[T].append(('off',c,None)); on[c]=False
        else:
            if r&0xff>=0x30:
                R[r]=v
                if (r&0xff)&0xFC!=0xA4: dirty[(3 if r>255 else 0)+(r&3)]=True
            else: R[r]=v
    clore(); n=len(ev); du=[(256-x)*1152/3993600 for x in tb]
    if 1 in st:
        t1=st.index(1); t2=st.index(2) if 2 in st else n; L=t2-t1; s=t1-1-L
        def cmp(i,k): return sorted((e[1],(e[2][2]&2047)*2.**(e[2][2]>>11) if k=='on' else e[2][0]) for e in ev[i] if e[0]==k)
        def autre(i):                                # memes notes au quart de ton pres (vibrato), memes frappes ?
            x,y=cmp(s+i,'on'),cmp(t1-1+i,'on'); return cmp(s+i,'bat')!=cmp(t1-1+i,'bat') or len(x)!=len(y) or any(a[0]!=b[0] or abs(a[1]/b[1]-1)>.03 for a,b in zip(x,y))
        if s<0 or sum(autre(i) for i in range(1,L-1))>L*.004: s=t1-1       # reprise differente : la boucle part du second tour
        return ev,du,s,L
    return ev,du,n-max(2,int(1/du[-1])),max(2,int(1/du[-1]))
def baisse(e,tl): return tuple(min(127,x+(FMDB if CARR[e[20]&7]&CAR[o] else 0)) for o,x in enumerate(tl))
def rendu(notes):                                  # [(operateurs, TL, frequence, secondes)] -> signaux en unites du DAC, 44100 Hz
    out=bytearray(); W=lambda r,v: out.extend((0x52,r,v&255)); pos=[]; f=4; W(0xB4,0xC0); out+=b'\x62'*4
    for e,tl,q,s in notes:
        W(0x28,0)
        for g,rb in enumerate((0x30,0x50,0x60,0x70,0x80)):
            for o in range(4): W(rb+4*o,e[g*4+o])
        for o in range(4): W(0x40+4*o,tl[o])
        W(0xB0,e[20]); W(0xA4,q>>8); W(0xA0,q&255); W(0x28,0xF0); n=int(s*60)+2; pos.append(f); out+=b'\x62'*n; W(0x28,0)
        for o in range(4): W(0x80+4*o,0xFF)
        out+=b'\x62'*8; f+=n+8
    out+=b'\x66'; h=bytearray(0x80); h[:4]=b'Vgm '; P=lambda o,v:struct.pack_into('<I',h,o,v); P(8,0x160); P(4,0x80+len(out)-4); P(0xC,3579545); P(0x18,f*735); P(0x1C,0x64); P(0x2C,7670454); P(0x34,0x4C)
    k=hashlib.md5(bytes(h+out)).hexdigest()[:12]; w=ROOT+'/gen/rendu/%s.npy'%k
    if not os.path.exists(w):
        t=ROOT+'/gen/rendu/'+k; open(t+'.vgm','wb').write(h+out); subprocess.run([ROOT+'/gen/rendu/vgm.exe',t+'.vgm',t+'.wav',str(f/60+.1),'1'],check=True,capture_output=True)
        a=wave.open(t+'.wav'); x=np.frombuffer(a.readframes(a.getnframes()),'<i2').reshape(-1,2)[:,0]; a.close(); os.remove(t+'.vgm'); os.remove(t+'.wav'); np.save(w,x.astype(np.int16))
    x=np.load(w).astype(float)/DAC; o=[]
    for (e,tl,q,s),p in zip(notes,pos): a=p*735; o.append(x[a:a+int(s*44100)]-x[a-300:a-50].mean())
    return o
def ech(x,seuil=-20):                              # 44100 -> 13,3 kHz, ou 6,65 kHz si presque rien au-dessus de 3 kHz
    e=np.abs(np.fft.rfft(x))**2; f=np.fft.rfftfreq(len(x),1/44100); bas=e[(f>3000)&(f<6600)].sum()<10**(seuil/10)*e[1:].sum()
    r=SR/2 if bas else SR; y=sosfiltfilt(butter(6,r*.47,'low',fs=44100,output='sos'),np.concatenate([np.zeros(200),x,np.zeros(200)]))[200:200+len(x)]
    return np.interp(np.arange(0,len(x),44100/r),np.arange(len(x)),y),bas
class Banque:
    def __init__(b): b.i={}; b.l=[]; b.h={}
    def add(b,cle,f):
        if cle not in b.i:
            x=f()
            if x not in b.h: b.l.append(x); b.h[x]=len(b.l)
            b.i[cle]=b.h[x]
        return b.i[cle]
# ------------------------------------------------ conversion d'un morceau
def notesde(ev,du,p,T):                            # notes d'une partie : tick -> (operateurs, TL, frequence), secondes tenues ; et nombre de notes modifiees en cours de route
    c=np.concatenate([[0],np.cumsum(du)]); r={}; cur=None; mod=0
    for t in range(T):
        for k,q,v in ev[t]:
            if q!=p or k in('ssg','bat'): continue
            if cur is not None and k in('on','off'): r[cur][1]=c[t]-c[cur]; cur=None
            if k=='on': r[t]=[v,0.]; cur=t
            elif k=='etat': mod+=1
    if cur is not None: r[cur][1]=c[T]-c[cur]
    return r,mod
def adoucie(v,pas=4):                              # volume des notes echantillonnees : par pas de 3 dB
    e,tl,q=v; m=min(tl[o] for o in range(4) if CARR[e[20]&7]&CAR[o]); d=(m+pas//2)//pas*pas-m; return e,tuple(max(0,min(127,x+(d if CARR[e[20]&7]&CAR[o] else 0))) for o,x in enumerate(tl)),q
ECH=('OP',)                                        # morceaux dont la sixieme partie est jouee en echantillons
def convert(nom,B,maxi=1.1,seuil=-20,pcm=None):
    ev,du,deb,L=releve(nom); T=deb+L; fm=sorted({q for t in range(T) for k,q,v in ev[t] if k=='on'}); pc=None; info=''
    duo=()
    if len(fm)>5 and nom not in ECH:                 # deux parties a deux operateurs chacune sur FM3 en mode special : la premiere garde sa paire S1-S2, l'autre sa paire S3-S4
        def perte(p):
            z=0.
            for v,n in notesde(ev,du,p,T)[0].values():
                e,tl,_=v; a=e[20]&7; z+=n*{4:abs(tl[2]-tl[3])*.0+1,5:1.6,6:2,7:3}.get(a,5)*10**(-min(tl[o] for o in range(4) if CARR[a]&CAR[o])/40)
            return z
        duo=tuple(sorted(sorted(fm,key=perte)[:2])); fm=[p for p in fm if p not in duo]; info='| parties %d et %d sur FM3'%duo
    elif len(fm)>5:
        def cout(p):
            r,mod=notesde(ev,du,p,T); u={}
            for v,n in r.values(): v=adoucie(v); u[v]=max(u.get(v,0),min(n,maxi)+.1)
            return sum(u.values())*(1+mod/20.)+(1e6 if not u else 0)
        pc=pcm if pcm is not None else min(fm,key=cout); fm.remove(pc)
    CH=dict(zip(fm,(0,1,4,5) if duo else (0,1,2,4,5))); B.voies=[CH[p] if p in CH else 8+duo.index(p) if p in duo else 7 if p==pc and pc is not None else 15 for p in range(5)]; B.haut={}; F=[]; P=[]; c0=np.concatenate([[0],np.cumsum(du)])
    tb=[]; err=0.; cor=0                             # le timer B ne sait faire que des pas de 0,3 ms : l'ecart cumule est rattrape par petites series, jamais plus de 6 ms
    for t in range(T):
        x=du[t]*FSMD*144/2304; n=int(round(x)); assert 1<=n<=256
        if cor==0 and abs(err)>18: cor=-1 if err>0 else 1
        if cor and (abs(err)<1 or (err>0)==(cor>0)): cor=0
        n+=cor; err+=n-x; tb.append(256-n)
    fins=set(); N={}; idx={}
    if pc is not None:
        r,_=notesde(ev,du,pc,T); un={}
        for t,(v,n) in r.items(): v=adoucie(v); N[t]=v; un[v]=max(un.get(v,0),min(maxi,n+(.12 if n<.6 else .05)))
        l=list(un); S=rendu([(v[0],baisse(v[0],v[1]),v[2],un[v]) for v in l]); av=len(B.l)
        for v,x in zip(l,S): y,b=ech(x,seuil); idx[v]=(B.add(('note',b,v,un[v],FMDB),lambda:octets(y)),b); B.haut[idx[v][0]]=v[2]
        fins={int(np.searchsorted(c0,c0[t]+n-1e-6)) for t,(v,n) in r.items() if un[adoucie(v)]>n+.2}; info='| partie %d en echantillons : %d notes, %.0f Ko'%(pc,len(un),sum(map(len,B.l[av:]))/1024)
    if duo: st2=dict(on=[False,False],e=[None,None],tl=[(127,127)]*2,f=[None,None],inst=None,o=None)
    def deux(o,k,j,v):                              # evenement de la partie j (0 ou 1) de FM3
        s=st2
        def cle(): return bytes([0xF8,(0x30 if s['on'][0] else 0)|(0xC0 if s['on'][1] else 0)|2])
        if k=='off': s['on'][j]=False; o+=cle(); return
        if k=='etat' and s['inst'] is None: return
        if k=='on' and s['on'][j]: s['on'][j]=False; o+=cle()
        e,tl,f=v; a=e[20]&7; src=(1,3) if j and a in(4,6,7) else (0,2); G=2*4 if a==7 else 0
        s['e'][j]=[tuple(e[g*4+src[0]] for g in range(5)),tuple(e[g*4+src[1]] for g in range(5)),e[20]>>3,e[21]]; s['tl'][j]=(tl[src[0]] if a!=7 else 127,max(0,min(127,tl[src[1]]+FMDB-4)))
        A=s['e'][0] or s['e'][1]; C=s['e'][1] or s['e'][0]; sl=(A[0],C[0],A[1],C[1]); T4=(s['tl'][0][0],s['tl'][1][0],s['tl'][0][1],s['tl'][1][1])
        ins=(sl,A[2],A[3]|C[3])
        if ins!=s['inst']: o+=b'\x22'+bytes(sl[i][0] for i in range(4))+bytes(T4)+bytes(sl[i][g] for g in range(1,5) for i in range(4))+bytes(4)+bytes([4|A[2]<<3,A[3]|C[3]]); s['inst']=ins
        else:
            for i in range(4):
                if T4[i]!=s['o'][i]: o+=bytes([0x92|i<<2,T4[i]<<1])
        s['o']=T4
        if f!=s['f'][j] or k=='on':
            h,l=f>>8,f&255; o+=bytes([0xE3]+([0xAD,h,0xA9,l,0xAE,h,0xAA,l] if j==0 else [0xAC,h,0xA8,l,0xA6,h,0xA2,l])); s['f'][j]=f
        if k=='on': s['on'][j]=True; o+=cle()
    st={c:dict(inst=None,tl=None,on=False,f=None) for c in CH.values()}; pv=[15]*3; tn=[None]*3; bas=0; cym=-99.
    def reglage(o,c,v):                            # n'ecrit que ce qui change
        q=st[c]; e,tl,f=v; tl=baisse(e,tl)
        if q['inst']!=e: o+=bytes([0x20|c])+bytes(e[0:4])+bytes(tl)+bytes(e[4:20])+bytes(4)+bytes([e[20],e[21]]); q['inst']=e
        elif tl!=q['tl']:
            for i in range(4):
                if tl[i]!=q['tl'][i]: o+=bytes([0x90|i<<2|c&3,tl[i]<<1|c>>2])
        q['tl']=tl
    for t in range(T):
        o=bytearray(); g=bytearray(); ou=[]
        if t==0:
            o+=b'\xfc'+(b'\xfa' if duo else b'\xfb')
            for c in range(4): g+=bytes([0x8F|c<<4])
        if t==deb:                                  # la boucle repart d'un etat connu : timbres recharges a la prochaine note
            etat0={c:(q['on'],q['f'],q['inst']) for c,q in st.items()}; duo0=(list(st2['on']),list(st2['f'])) if duo else None
            for q in st.values(): q['inst']=q['f']=None
            if duo: st2['inst']=None
            for c in range(3):
                if tn[c] is not None: g+=bytes([0x20|c<<2|tn[c]>>8,tn[c]&255])
                g+=bytes([0x80|c<<4|pv[c]])
        n=t+1 if t+1<T else deb
        if t==0 or t==deb or tb[n]!=tb[t]: o+=bytes([0xF9,tb[n]])
        if t in fins and t not in N: o+=b'\x12\x00'
        for k,p,v in ev[t]:
            if k=='bat':
                m,rv=v; rv=min(60,(rv+2)//4*4)
                for c,G in enumerate(GR):
                    q=tuple(b for b in G if m>>b&1)
                    if not q: continue
                    if c==2:
                        cym=c0[t]
                        if pc is not None: c=1
                    elif c==1 and pc is not None and 0<=c0[t]-cym<.3: continue      # sixieme partie sur la voie 3 : la cymbale garde la voie 2 un moment
                    o.append(0x10|c); ou.append((len(o),B.add(('bat',q,rv),lambda:melange(q,rv))))
            elif k=='ssg':
                v,d=v; w=15 if v==0 else min(15,int((15-v)*1.5+.5)); w=w if w==15 else 15 if v<4 else min(14,w+PSGA); c=p      # une note faible reste audible, sauf les fins de note a plus de 34 dB sous le maximum
                d=int(round(d*3579545/32/(CLK/16)))
                if w<15 and d>1023: bas+=1
                d=max(1,min(1023,d))
                if w<15 and d!=tn[c]: tn[c]=d; g+=bytes([0x20|c<<2|d>>8,d&255])
                if w!=pv[c]: pv[c]=w; g+=bytes([0x80|c<<4|w])
            elif p==pc:
                if k=='on': i,b=idx[N[t]]; o.append(0x12|(4 if b else 0)); ou.append((len(o),i))
            elif p in duo: deux(o,k,duo.index(p),v)
            elif p in CH:
                c=CH[p]; q=st[c]
                if k=='off':
                    if q['on']: o+=bytes([0x40|c]); q['on']=False
                    continue
                if k=='etat' and q['inst'] is None: continue
                if k=='on' and q['on']: o+=bytes([0x40|c])
                reglage(o,c,v); f=v[2]
                if k=='on': o+=bytes([0x30|c])+struct.pack('>H',f|0x8000); q['on']=True
                elif f!=q['f']: o+=bytes([0x30|c])+struct.pack('>H',f)
                q['f']=f
        m=[]; z=0
        for q,i in ou: m+=[bytes(o[z:q]),i]; z=q
        F.append(m+[bytes(o[z:])]); P.append(bytes(g))
    # retour de boucle : une note encore tenue a la fin, absente (ou differente) au point de reprise, resterait coincee
    lache=[c for c,q in st.items() if q['on'] and (not etat0[c][0] or etat0[c][1:]!=(q['f'],q['inst']))]; pre=b''.join(bytes([0x40|c]) for c in lache)
    if duo and any(st2['on'][j] and (not duo0[0][j] or duo0[1][j]!=st2['f'][j]) for j in(0,1)):
        g=[duo0[0][j] and st2['on'][j] and duo0[1][j]==st2['f'][j] for j in(0,1)]; pre+=bytes([0xF8,(0x30 if g[0] else 0)|(0xC0 if g[1] else 0)|2]); lache.append('FM3')
    F[deb][0]=pre+F[deb][0]
    if lache: info+=' | relachees a la reprise : %s'%lache
    print('%-8s %4.0f s, boucle a %3.0f s, %d FM'%(nom,c0[T],c0[deb],len(fm)+(pc is not None)),info,'| notes PSG trop graves %d'%bas if bas else '',flush=True)
    return F,P,deb
def seul(f):
    import io,contextlib; s=io.StringIO(); B=Banque()
    with contextlib.redirect_stdout(s): F,G,deb=convert(f,B)
    return s.getvalue().strip(),F,G,deb,[(next(k for k,i in B.i.items() if i==n+1)[0],x) for n,x in enumerate(B.l)],(B.voies,B.haut)
if __name__=='__main__':
    JEU=[(n,f) for n,f in zip('stage sara stage2 louise stage3 alice stage4 duo yuki mai stage5 yumeko stage6 shinki stage7 exalice'.split(),'ST00 ST00B ST01 ST01B ST02 ST02B ST03 ST03B ST03C ST03D ST04 ST04B ST05 ST05B ST06 ST06B'.split())]
    MENU=[('logo','LOGO'),('title','OP'),('cast','EXED'),('ed00','ED00'),('ed01','ED01'),('ed02','ED02'),('staff','STAFF'),('name','NAME')]
    L=[l.split('|') for l in open(ROOT+'/gen/musiques.txt',encoding='utf8').read().split('\n') if l and l[0]!='#']; VIEUX=[[(None,q[1]) for q in L if q[0]==str(g)] for g in range(1,5)]
    P=[('jeu',JEU),('menu',MENU)]+[('th%d'%(g+1),v) for g,v in enumerate(VIEUX)]; noms=[(n,k,i) for k,(_,L) in enumerate(P) for i,(n,f) in enumerate(L)]
    with ProcessPoolExecutor(8) as e: R=list(e.map(seul,[f for _,L in P for n,f in L],chunksize=2))
    # numeros provisoires -> definitifs : la batterie est commune a tous les paquets, les notes sont propres au leur
    com=[]; ci={}; Q=[]; it=iter(R); voies=[]; haut=[]
    def note(f):                                    # demi-ton depuis le do le plus bas du clavier de la salle de musique
        return max(0,min(83,int(round(69+12*math.log2((f&2047)*FSMD/2**20*2.**((f>>11)-1)/440)))-24))
    for _,L in P:
        M=[]; E=[]; ei={}; haut.append({})
        for _ in L:
            txt,F,G,deb,ech_,(vo,ha)=next(it); voies.append(vo); print(txt); no={}
            for i,(k,x) in enumerate(ech_,1):
                if k=='bat':
                    if x not in ci: com.append(x); ci[x]=len(com)
                    no[i]=('c',ci[x])
                else:
                    if x not in ei: E.append(x); ei[x]=len(E)
                    no[i]=('p',ei[x]); haut[-1][ei[x]]=note(ha[i])
            M.append((F,G,deb,no))
        Q.append((M,E))
    N=len(com); S=[]
    for M,E in Q:
        m=[]
        for F,G,deb,no in M: m.append(([b''.join(x if isinstance(x,bytes) else bytes([no[x][1]+(N+1 if no[x][0]=='p' else 0)]) for x in f) for f in F],G,deb))
        S.append((m,E))
    b,deb,t=xgm2.paquets(S,com); open(ROOT+'/res/musiques.bin','wb').write(b)
    print(len(b)//1024,'Ko dont batterie commune',N,sum(map(len,com))//1024,'Ko, notes',[sum(map(len,E))//1024 for M,E in S],'; partitions',[sum(x)//1024 for x in t])
    base=[sum(len(v) for _,v in P[:2+g]) for g in range(4)]
    open(ROOT+'/src/music.h','w').write('// GENERE par gen/music.py : un "pointeur" de musique designe une case de musTab (paquet, piste)\n#pragma once\n#include "sound.h"\nstatic const u8 musTab[%d][2] = {%s};\nstatic const u32 musPack[] = {%s};      // debut de chaque paquet dans "musiques"\nstatic const u8 musOld[4] = {%s};      // premiere case des jeux 1 a 4\n// clavier de la salle de musique : voie Megadrive des parties FM1 a FM5 (0-5, 7 = echantillons, 8-9 = moitie de FM3, 15 = muette) ; hauteur des notes echantillonnees\nstatic const u8 musVoies[%d][3] = {%s};\n#define PCM_NOTE %d\n%sstatic const u8* const musHaut[%d] = {%s};\n'%(len(noms),','.join('{%d,%d}'%(k,i) for n,k,i in noms),','.join(map(str,deb)),','.join(map(str,base)),len(noms),','.join('{%d,%d,%d}'%(v[0]|v[1]<<4,v[2]|v[3]<<4,v[4]) for v in voies),N+2,''.join('static const u8 musHaut%d[] = {%s};\n'%(k,','.join(str(h[i+1]) for i in range(len(h))) or '0') for k,h in enumerate(haut)),len(haut),','.join('musHaut%d'%k for k in range(len(haut))))+''.join('#define mus_%s musTab[%d]\n'%(n,j) for j,(n,k,i) in enumerate(noms) if n))
    open(ROOT+'/res/sound.res','w').write('BIN musiques "musiques.bin" 256\n'+''.join(f'WAV sfx_se{k:02d} "se{k:02d}.wav" XGM2\n' for k in(1,2,3,4,5,6,7,8,9,10,11,12,13,15)))
