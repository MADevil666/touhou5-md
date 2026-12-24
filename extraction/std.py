"""Decode ST0x.STD : sections de carte, vitesses, scripts d'ennemis, vagues."""
def load(b):
    p=2; t=[]
    for _ in range(3): q=b.index(0,p); t.append(b[p:q].decode('cp932')); p=q+1
    n=b[p]; sec=[x//2 for x in b[p+1:p+1+n]]; p+=1+n
    n=b[p]; spd=list(b[p+1:p+1+n]); p+=1+n
    n=b[p]; p+=1; sc=[]
    for i in range(n): l=b[p]; sc.append(b[p+1:p+1+l]); p+=1+l
    p+=1; w=[]
    while p+1<len(b):
        f=b[p]|b[p+1]<<8
        if f==0: break
        k=b[p+2]; p+=3; g=[]
        for i in range(k):
            e=b[p:p+8]; s=lambda o:int.from_bytes(e[o:o+2],'little',signed=True); g.append((e[0],s(1),s(3),e[5],e[6],e[7])); p+=8
        w.append((f,g))
    return t,sec,spd,sc,w,b[p:]
