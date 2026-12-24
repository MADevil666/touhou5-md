"""Images PC-98 (16 couleurs tramees) -> Megadrive en couleurs pleines : le tramage est fondu en lumiere lineaire, puis chaque case 8x8 recoit
une des K palettes de 15 couleurs choisies parmi les 512 de la console."""
import numpy as np
LV=np.array([0,36,73,109,146,182,219,255.]); LIN=lambda v:(np.asarray(v,float)/255)**2.2; INV=lambda v:255*np.clip(v,0,1)**(1/2.2)
WT=np.array([.55,.75,.4])                                      # poids R, V, B dans l'espace percu
def md(c): r,g,b=[int(np.abs(LV-v).argmin()) for v in c]; return b<<9|g<<5|r<<1
def reduce(im,h,w):                                            # moyenne de surface, lumiere lineaire
    H,W=im.shape[:2]
    def mat(n,N):
        m=np.zeros((n,N)); s=N/n
        for i in range(n):
            for j in range(int(i*s),min(N,int(np.ceil((i+1)*s)))): m[i,j]=min(j+1,(i+1)*s)-max(j,i*s)
        return m/m.sum(1,keepdims=True)
    return np.einsum('ij,jkc->ikc',mat(h,H),np.einsum('ij,kjc->kic',mat(w,W),im))
def lisse(x,t=34,n=2):                                         # efface le reste de trame sans toucher aux contours
    for _ in range(n):
        p=np.pad(x,((2,2),(2,2),(0,0)),'edge'); a=np.zeros_like(x); s=np.zeros(x.shape[:2]+(1,))
        for dy in range(-2,3):
            for dx in range(-2,3):
                q=p[2+dy:p.shape[0]-2+dy,2+dx:p.shape[1]-2+dx]; d=np.sqrt((((q-x)*WT)**2).sum(2,keepdims=True)); w=np.exp(-(d/t)**2)*np.exp(-(dy*dy+dx*dx)/3.); a+=q*w; s+=w
        x=a/s
    return x
def detrame(idx,pal,n=1):                                      # echelle 1:1 : fond les damiers et trames a 25 %, garde les traits
    c=LIN(np.asarray(pal))[idx]; p=np.pad(idx,1,'edge'); q=np.pad(c,((1,1),(1,1),(0,0)),'edge')
    k=np.array([[1,2,1],[2,4,2],[1,2,1]])/16; m=sum(k[a,b]*q[a:a+c.shape[0],b:b+c.shape[1]] for a in range(3) for b in range(3))
    u,d,l,r=p[:-2,1:-1],p[2:,1:-1],p[1:-1,:-2],p[1:-1,2:]; i=p[1:-1,1:-1]; diag=(p[:-2,:-2]==i).astype(int)+(p[:-2,2:]==i)+(p[2:,:-2]==i)+(p[2:,2:]==i); orth=(u!=i).astype(int)+(d!=i)+(l!=i)+(r!=i)
    seul=(orth==4); f=(seul&(diag>=2))|(seul&(diag==0)&(u==d)&(l==r)&(u==l)); g=np.pad(f,1); f=f|((g[:-2,1:-1].astype(int)+g[2:,1:-1]+g[1:-1,:-2]+g[1:-1,2:])>=2)
    return INV(np.where(f[...,None],m,c))
CUBE=np.array([[LV[r],LV[g],LV[b]] for r in range(8) for g in range(8) for b in range(8)])
MET=np.array([[.30,.59,.11],[.62,-.52,-.10],[-.18,-.36,.54]])*np.array([[1.],[1.1],[.9]])      # clarte, puis deux axes de teinte
def quant(x,K,fixed=None,n=15,it=16,seed=1,mask=None,ban=()):
    """x (H,W,3) en 0-255 -> index (H,W) 1..15, palette par case, K palettes de 16 couleurs. fixed : couleurs imposees dans chaque palette. mask : pixels a coder (les autres = 0)."""
    H,W=x.shape[0]//8,x.shape[1]//8; N=H*W; cut=lambda q:q.reshape(H,8,W,8,-1).transpose(0,2,1,3,4).reshape(N,64,-1); T=cut(x); M=np.ones((N,64),bool) if mask is None else cut(mask)[:,:,0].astype(bool)
    U,inv=np.unique((np.round(T/6)*6).reshape(-1,3),axis=0,return_inverse=True); inv=inv.reshape(N,64); DD=((U@MET.T)[:,None]-(CUBE@MET.T)[None])**2; DD=DD.sum(2)+1e6*np.array([tuple(int(v) for v in c) in ban for c in CUBE])      # erreur de chaque teinte pour chacune des 512 couleurs
    hist=np.zeros((N,len(U)),np.float32); np.add.at(hist,(np.arange(N).repeat(64),inv.ravel()),M.ravel()); fx=[int(((CUBE-np.array(f))**2).sum(1).argmin()) for f in (fixed if fixed is not None else [])]
    near=np.unique(DD[hist.sum(0)>0].argmin(1))
    def fit(h):                                                # choix glouton puis echanges
        u=np.nonzero(h)[0]; w=h[u]; d=DD[np.ix_(u,near)]; best=DD[np.ix_(u,fx)].min(1) if fx else np.full(len(u),1e6); sel=[]
        for _ in range(n-len(fx)):
            g=(np.maximum(best[:,None]-d,0)*w[:,None]).sum(0); k=int(g.argmax())
            if g[k]<=0: break
            sel.append(k); best=np.minimum(best,d[:,k])
        for _ in range(2):
            for q in range(len(sel)):
                o=[k for r,k in enumerate(sel) if r!=q]; b=np.full(len(u),1e6) if not o else d[:,o].min(1)
                if fx: b=np.minimum(b,DD[np.ix_(u,fx)].min(1))
                sel[q]=int((np.maximum(b[:,None]-d,0)*w[:,None]).sum(0).argmax())
        return fx+[int(near[k]) for k in sel]
    F=(T@MET.T*M[...,None]).sum(1)/np.maximum(M.sum(1),1)[:,None]; tot=1e99
    for essai in range(seed):                                  # plusieurs departs : le meilleur est garde
        rng=np.random.default_rng(essai+1); C=F[[int(F[:,0].argmax()) if not essai else int(rng.integers(N))]]
        while len(C)<K: C=np.vstack([C,F[((F[:,None]-C)**2).sum(2).min(1).argmax() if essai<2 else rng.integers(N)]])
        for _ in range(20): a=((F[:,None]-C)**2).sum(2).argmin(1); C=np.array([F[a==k].mean(0) if (a==k).any() else F[rng.integers(N)] for k in range(K)])
        for t in range(it):
            P=[fit(hist[a==k].sum(0)) if (a==k).any() else fx+[0] for k in range(K)]; E=np.stack([hist@DD[:,p].min(1) for p in P],1); b=E.argmin(1)
            if (a==b).all(): break
            a=b
        e=E.min(1).sum()
        if e<tot: tot=e; keep=(E.argmin(1),P)
    a,P=keep
    idx=np.zeros((N,64),int)
    for k in range(K):
        s=a==k; q=DD[:,P[k]].argmin(1)+1; idx[s]=q[inv[s]]
    idx[~M]=0; im=idx.reshape(H,W,8,8).transpose(0,2,1,3).reshape(H*8,W*8)
    return im,a.reshape(H,W),[np.vstack([[0,0,0],CUBE[p],np.zeros((15-len(p),3))]) for p in P]
def rendu(im,a,pals): P=np.array(pals); return P[a.repeat(8,0).repeat(8,1),im].astype(np.uint8)
# ---------- mode shadow : chaque case peut en plus etre affichee a la moitie de sa luminosite (priorite basse sur les deux plans)
SOMBRE=CUBE/2
def quantSH(x,K,fixed,n=15,it=25,graine=0,poids=None,normal=None,ban=(),seuil=128,init=None,sh=True,sombre=None):
    """comme quant, plus un booleen par case : vrai = case sombre. poids (H,W) : importance des pixels ; normal, sombre (cases) : cases imposees claires ou sombres ; init : palette de depart de chaque case."""
    H,W=x.shape[0]//8,x.shape[1]//8; N=H*W; T=x.reshape(H,8,W,8,3).transpose(0,2,1,3,4).reshape(N,64,3); rng=np.random.default_rng(graine)
    U,inv=np.unique((np.round(T/6)*6).reshape(-1,3),axis=0,return_inverse=True); inv=inv.reshape(N,64); B=1e6*(np.array(ban) if len(ban) and np.ndim(ban[0])==0 else np.array([tuple(int(v) for v in c) in ban for c in CUBE]))
    D=[((((U@MET.T)[:,None]-(C@MET.T)[None])**2).sum(2)+B).astype(np.float32) for C in(CUBE,SOMBRE)]; DA=np.vstack(D); h=np.zeros((N,len(U)),np.float32)
    np.add.at(h,(np.arange(N).repeat(64),inv.ravel()),1 if poids is None else poids.reshape(H,8,W,8).transpose(0,2,1,3).ravel()); fx=[int(((CUBE-np.array(q))**2).sum(1).argmin()) for q in fixed]
    for q in fx: D[0][:,q]-=B[q]; D[1][:,q]-=B[q]; DA[:,q]-=B[q]
    def fit(w0,w1):
        w=np.r_[w0,w1]; u=np.nonzero(w)[0]; d=DA[u]; w=w[u]; best=d[:,fx].min(1); sel=[]
        for _ in range(n-len(fx)): k=int((w@np.maximum(best[:,None]-d,0)).argmax()); sel.append(k); best=np.minimum(best,d[:,k])
        for _ in range(2):
            for q in range(len(sel)): b=d[:,fx+[k for r,k in enumerate(sel) if r!=q]].min(1); sel[q]=int((w@np.maximum(b[:,None]-d,0)).argmax())
        return fx+sel
    F=T.mean(1)@MET.T
    if init is not None: a=init.ravel().copy()
    else:
        C=F[rng.choice(N,K,False)]
        for _ in range(20): a=((F[:,None]-C)**2).sum(2).argmin(1); C=np.array([F[a==k].mean(0) if (a==k).any() else F[rng.integers(N)] for k in range(K)])
    libre=np.ones(N,bool) if normal is None else ~normal.ravel(); s=(np.percentile(T.max(2),97,axis=1)<seuil)&libre&sh; force=np.zeros(N,bool) if sombre is None else sombre.ravel(); s|=force
    for t in range(it):
        P=[fit(h[(a==k)&~s].sum(0),h[(a==k)&s].sum(0)) for k in range(K)]; E=np.stack([h@D[q][:,p].min(1) for q in(0,1) for p in P],1); E[~(libre&sh)&~force,K:]=1e15; E[force,:K]=1e15; b=E.argmin(1)
        if (b==a+K*s).all(): break
        a,s=b%K,b>=K
    idx=np.zeros((N,64),int)
    for i in range(N): idx[i]=(D[int(s[i])][:,P[a[i]]].argmin(1)+1)[inv[i]]
    return idx.reshape(H,W,8,8).transpose(0,2,1,3).reshape(H*8,W*8),a.reshape(H,W),s.reshape(H,W),[np.vstack([[0,0,0],CUBE[q],np.zeros((15-n,3))]) for q in P],float(E.min(1).sum())
def renduSH(im,a,s,pals): P=np.array(pals); return (P[a.repeat(8,0).repeat(8,1),im]/np.where(s.repeat(8,0).repeat(8,1),2,1)[...,None]).astype(np.uint8)
