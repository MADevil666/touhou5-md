"""Ecriture directe du format XGM2 compile a plusieurs morceaux (voir bin/xgm2.txt de SGDK), sans passer par des VGM : une "image" du flux = un tick PMD, cadence par le timer B
(pilote modifie : src/drv_xgm2.s80 ; la commande F9 xx y regle le timer B). Memes compresseur et decoupage que l'outil de SGDK."""
import struct; from concurrent.futures import ProcessPoolExecutor
def attente(n,psg):                                   # fin d'image, puis n-1 images vides
    o=b''; m=14 if psg else 15; big=(b'\x0e',15) if psg else (b'\x0f',16)
    while n:
        if n>=big[1]: k=min(n,big[1]+255); o+=big[0]+bytes([k-big[1]]); n-=k
        else: o+=bytes([n-1]); n=0
    return o
def lz(data,ends,base):                               # data : octets ; ends : fins d'images (positions) ; base : adresse de depart modulo 256
    n=len(data); last={}; M=[None]*n; chain={}
    for i in range(n):
        best=None
        if i+2<n:
            for j in reversed(chain.get(data[i:i+3],())):
                if i-j>255: break
                k=3
                while k<31 and i+k<n and data[j+k]==data[i+k]: k+=1
                if best is None or k>best[1]: best=(j,k)
                if k==31: break
            chain.setdefault(data[i:i+3],[]).append(i)
        M[i]=best
    E=set(ends); out=bytearray(); lit=bytearray()
    blocs=[]; s=0; prev=0                             # blocs de 32 a 256 octets, coupes a une fin d'image
    for e in ends:
        if e-s>250:
            assert prev>s,'image trop longue : %d octets'%(e-s); blocs.append((s,prev)); s=prev
        prev=e
        if e-s>=32: blocs.append((s,e)); s=e
    if s<n: blocs.append((s,n))
    def put(l,m):
        nonlocal out
        size=len(l)+(2 if m else 1); a=(len(out)+base)&0xFF00; b=(len(out)+base+size-1)&0xFF00; l=bytes(l)
        if a!=b:
            r=256-((len(out)+base)&255)
            if r>1: k=min(r-1,len(l)); assert k==r-1; out.append(k<<5|1); out+=l[:k]; l=l[k:]
            else: out.append(1)
        if m: out.append(len(l)<<5|m[1]); out+=l; out.append(-m[2]&255)
        elif l: out.append(len(l)<<5); out+=l
    for a,b in blocs:
        assert b-a<=255; i=a; c=[0]*(b-a+1); ch=[None]*(b-a)
        for q in range(b-1,a-1,-1):
            c[q-a]=c[q-a+1]+1
            if M[q]:
                for k in range(3,min(M[q][1],b-q)+1):
                    if c[q-a+k]+2<c[q-a]: c[q-a]=c[q-a+k]+2; ch[q-a]=(M[q][0],k)
        while i<b:
            m=ch[i-a]
            if m: put(lit,(0,m[1],i-m[0])); lit=bytearray(); i+=m[1]
            else:
                if len(lit)==7: put(lit,None); lit=bytearray()
                lit.append(data[i]); i+=1
        if lit: put(lit,None); lit=bytearray()
        out.append(0)
    return bytes(out)
def flux(im,boucle,psg):                              # im : octets de chaque tick ; boucle : tick de reprise
    def part(a,b,fin):
        d=bytearray(); ends=[]; t=a
        while t<b:
            d+=im[t]; k=1
            if t==b-1 and fin: break
            while t+k<b and not im[t+k] and not(fin and t+k==b-1): k+=1
            d+=attente(k,psg); ends.append(len(d)); t+=k
        return d,ends
    o=b''
    if boucle: d,e=part(0,boucle,False); o=lz(bytes(d),e,0)
    pos=len(o); d,e=part(boucle,len(im),True); d+=(b'\x0f' if psg else b'\xff')+struct.pack('<I',pos)[:3]; e.append(len(d)); return o+lz(bytes(d),e,pos)
pad=lambda b,v=0: b+bytes([v])*(-len(b)%256)
def paquets(P,commun):                                # P : [(morceaux, echantillons propres)] ; commun : echantillons partages, numeros 1 a n dans tous les paquets
    """Un seul fichier : paquet 0, paquet 1... puis tous les echantillons. Les tables d'echantillons pointent au-dela de leur propre paquet (le pilote ne connait que des adresses relatives)."""
    J=[(f,b,False) for M,_ in P for f,p,b in M]+[(p,b,True) for M,_ in P for f,p,b in M]
    with ProcessPoolExecutor(8) as e: Z=[pad(z) for z in e.map(flux,*zip(*J),chunksize=2)]
    n=len(J)//2; k=0; corps=[]; tailles=[]
    def table(L):
        t=b''; a=0
        for x in L: t+=struct.pack('<H',a>>8); a+=len(x)
        assert len(t)<=256; return t+b'\xff'*(256-len(t))
    for M,_ in P:
        F,Q=Z[k:k+len(M)],Z[n+k:n+k+len(M)]; k+=len(M); f,q=b''.join(F),b''.join(Q); corps.append((struct.pack('<BBHHH',0x10,0x0a,0,len(f)>>8,len(q)>>8),table(F)+table(Q)+f+q)); tailles.append([len(a)+len(b) for a,b in zip(F,Q)])
    deb=[]; o=0
    for h,c in corps: deb.append(o); o+=512+len(c)
    out=b''; com=b''.join(map(pad,commun)); prop=o+len(com)
    for (h,c),d,(M,E) in zip(corps,deb,P):
        sid=b''; a=o-(d+0x400)
        for x in commun: sid+=struct.pack('<H',a>>8); a+=len(pad(x))
        sid+=struct.pack('<H',a>>8)                      # borne de fin du dernier echantillon commun ; case inutilisee ensuite
        if E:
            a=prop-(d+0x400)
            for x in E: sid+=struct.pack('<H',a>>8); a+=len(pad(x)); 
            sid+=struct.pack('<H',a>>8); prop+=sum(len(pad(x)) for x in E)
        assert len(sid)<=500; out+=h+sid+b'\xff'*(504-len(sid))+c
    return out+com+b''.join(pad(x) for _,E in P for x in E),deb,tailles
