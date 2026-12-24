"""Degrades des images de fin : la trame d'origine est reperee, refaite en teintes continues, puis rendue avec trois palettes par sequence et des motifs 2x2 entre couleurs voisines.
Appele par gen/end.py dans un processus a part (calcul en parallele) : python degrades.py entree.pkl sortie.pkl"""
import sys; sys.dont_write_bytecode=True
import os,pickle
for k in('OPENBLAS_NUM_THREADS','OMP_NUM_THREADS','MKL_NUM_THREADS'): os.environ.setdefault(k,'1')
from multiprocessing import Pool
from nuances import *
from scipy.ndimage import gaussian_filter as gf,maximum_filter as mx,minimum_filter as mn,uniform_filter as uf,binary_opening as bo,label
def source(idx,pal,s=3.):
    """image lissee et masque des degrades : trame d'origine reguliere (periode 4 en largeur), teinte qui ne depend que de la rangee ; tout le reste (grain, traits, personnages) garde le lissage simple"""
    pal=np.asarray(pal); base=lisse(detrame(idx,pal),26,2); L=LIN(pal)[idx]; H,W=idx.shape; e=np.zeros((H,W)); e[:,4:]+=idx[:,4:]==idx[:,:-4]; e[:,:-4]+=idx[:,:-4]==idx[:,4:]; e[:,4:-4]/=2
    r=uf(e,(5,9),mode='nearest')>.97; q,n=label(bo(r,np.ones((5,12)))); f=base.copy(); g=np.zeros((H,W),bool)
    X=np.arange(W)%4; prop=np.zeros((H,W)); 
    # couleur attendue de chaque rangee et phase, votee par les pixels reguliers
    uni=mx(idx,5)==mn(idx,5); reg=(q>0)&~uf(uni.astype(float),(5,9),mode='nearest').__gt__(.5); pred=np.full((H,4),-1)
    for y in range(H):
        for x in range(4):
            c=np.bincount(idx[y][reg[y]&(X==x)],minlength=16)
            if c.sum()>=6: k=c.argmax(); pred[y,x]=k if c[k]>=.5*c.sum() else -1
    # rangees aberrantes (barre de la table, feuillage majoritaire) : teinte loin de la mediane voisine et couleurs etrangeres au voisinage
    ok=(pred>=0).all(1); rc=np.where(ok[:,None],pal[pred].mean(1),np.nan); bad=np.zeros(H,bool)
    for y in np.nonzero(ok)[0]:
        v=[j for j in range(max(0,y-10),min(H,y+11)) if ok[j]]; med=np.median(rc[v],0); part=min(np.mean([c in pred[j] for j in v]) for c in set(pred[y]))
        bad[y]=np.abs(rc[y]-med).max()>55 and part<.4
    pred[bad]=-1
    ok=(pred>=0).all(1); b=uf(ok.astype(float),9,mode='constant')>.4; z,m=label(b)
    for k in range(1,m+1):
        ys=np.nonzero((z==k)&ok)[0]
        if len(ys)<16 or len(set(pred[ys].ravel()))<2: continue
        # extremites unies du degrade : prolongees tant que la couleur majoritaire est une de celles de la derniere rangee
        def bout(y,d):
            while 0<=y+d<H:
                c=np.bincount(idx[y+d][(q[y+d]>0)&np.isin(idx[y+d],pred[y])],minlength=16)
                if c.max()<40 or abs(y+d-ys[0 if d<0 else -1])>24: break
                y+=d
                if not ok[y]: pred[y]=c.argmax()
            return y
        y0,y1=bout(ys[0],-1),bout(ys[-1],1); R0=np.array([y for y in range(y0,y1+1) if (pred[y]>=0).all()]); R=np.arange(y0,y1+1)
        c=np.stack([LIN(pal)[pred[y]].mean(0) for y in R0]); c=np.stack([np.interp(R,R0,c[:,j]) for j in range(3)],1); n4=len(R); w=min(12,n4-1)
        c=np.pad(c,((w,w),(0,0)),'reflect',reflect_type='odd'); c=INV(np.clip(np.stack([gf(c[:,j],s) for j in range(3)],1)[w:w+n4],0,1))
        near=np.array([np.interp(y,R0,np.arange(len(R0))).round().astype(int) for y in R]); PR=pred[R0][near]; mt=idx[R]==PR[:,X]; ens=[set(PR[max(0,i-3):i+4].ravel()) for i in range(n4)]
        dans=np.stack([np.isin(idx[R[i]],list(ens[i])) for i in range(n4)]); melee=np.array([len(set(PR[i]))>1 for i in range(n4)]); d=uf(mt.astype(float),7,mode='nearest'); u5=mx((uni[R]&melee[:,None]).astype(int),5)>0
        # degrade en biais : la teinte differe entre la gauche et la droite ; moyenne locale au lieu de la rangee
        ec=[]
        for y in range(y0,y1+1,4):
            m_=reg[y:y+4]&np.isin(idx[y:y+4],pred[ys]); xs=np.nonzero(m_)[1]
            if len(xs)<60: continue
            mi=np.median(xs); Lm=pal[idx[y:y+4]]; gx=np.broadcast_to(np.arange(W)<mi,m_.shape); ec.append(np.abs(Lm[m_&gx].mean(0)-Lm[m_&~gx].mean(0)).max() if (m_&gx).any() and (m_&~gx).any() else 0)
        if ec and np.median(ec)>9.5:
            Y0,Y1=0,H; coul=set(pred[ok].ravel()); w=((q[Y0:Y1]>0)&np.isin(idx[Y0:Y1],list(coul))&(mx(uni[Y0:Y1].astype(int),3)==0)).astype(float)
            n_=gf(w,5.); t=np.stack([gf(L[Y0:Y1][...,j]*w,5.)/np.maximum(n_,1e-6) for j in range(3)],2); gg=(uf(w,13)>.25)&(mx(uni.astype(int),3)==0)&np.isin(idx,list(coul)); f[Y0:Y1]=np.where(gg[...,None],INV(np.clip(t,0,1)),f[Y0:Y1]); g[Y0:Y1]|=gg; break
        gg=dans&(d>.62)&~u5
        # filets poses sur le degrade : ecarts au motif, d'un seul tenant et d'une seule couleur
        fil=np.zeros_like(gg)
        for col in set(PR.ravel()):
            e2=~mt&(idx[R]==col)&dans; z2,m2=label(mx(e2.astype(int),3)); t2=np.bincount(z2[e2],minlength=m2+1); fil|=(t2[z2]>=12)&(t2[z2]<350)&(z2>0)&(mn(mx(e2.astype(int),3),3)>0)&(idx[R]==col)
        f[R]=np.where((fil&gg)[...,None],pal[idx[R]],f[R]); gg&=~fil; f[R]=np.where(gg[...,None],c[:,None,:],f[R]); g[R]|=gg
        tr=~dans&(d>.45); f[R]=np.where(tr[...,None],pal[idx[R]],f[R])      # traits du dessin poses sur le degrade
    return f,g
def paires(P,dmax=1):
    """motifs 2x2 : couleur seule, damier, un point sur quatre ; couleurs voisines seulement"""
    P=np.asarray(P)[1:]; N=np.round(P/36.43).astype(int); C=[tuple(c) for c in P]; I=[(i+1,)*4 for i in range(len(P))]; Q=[0]*len(P)
    for i in range(len(P)):
        for j in range(len(P)):
            d=np.abs(N[i]-N[j])
            if i!=j and 0<d.max()<=dmax:
                if i<j: C.append(tuple(INV((LIN(P[i])+LIN(P[j]))/2))); I.append((i+1,j+1,j+1,i+1)); Q.append(4)
                C.append(tuple(INV(LIN(P[i])*.75+LIN(P[j])*.25))); I.append((i+1,i+1,i+1,j+1)); Q.append(6)
    return np.array(C),np.array(I),np.array(Q,float)
cutm=lambda q:q.reshape(22,8,40,8,-1).transpose(0,2,1,3,4).reshape(880,8,8,-1)
unc=lambda t:t.reshape(22,40,8,8,-1).transpose(0,2,1,3,4).reshape(176,320,-1)
YX=(np.indices((8,8))[0]&1)*2+(np.indices((8,8))[1]&1)
def cases(v,g,PP):
    T=cutm(v)@MET.T; M=cutm(g[...,None])[...,0].astype(bool); E=[];X=[]
    for P in PP:
        C,I,Q=paires(P); n=len(P)-1; dd=(T[...,None,:]-C@MET.T)**2; e=dd.sum(-1)+2*dd[...,1:].sum(-1)*M[...,None]; e+=Q;      # degrades : un ecart de teinte se voit plus qu'un ecart de clarte
        e[~M,n:]=1e9; k=e.argmin(-1); E.append(e.min(-1).sum((1,2))); X.append(np.take_along_axis(I[k],np.broadcast_to(YX[None,...,None],k.shape+(1,)),-1)[...,0])
    a=np.stack(E).argmin(0); return np.stack(X)[a,np.arange(880)],a
def image(ix,a,PP): return unc(np.array(PP)[a[:,None,None],ix]).astype(np.uint8)
FX=[(0,0,0),(255,255,255),(255,219,182),(219,182,146)]; BAN=((219,219,182),(219,182,182),(182,182,146),(219,219,146))
def src(z): return source(*z)
def palettes(a):
    """trois palettes pour les images V d'une sequence ; les zones de degrade comptent triple. Rend l'erreur moyenne, les palettes et les cases."""
    g,sd,V=a; T=np.concatenate([cutm(v) for v,_ in V]); M=np.concatenate([cutm(m[...,None]) for _,m in V])[...,0]; i=np.unique(np.round(T/6).astype(np.uint8).reshape(len(T),-1),axis=0,return_index=True)[1]; T,M=T[i],M[i]
    o=np.random.default_rng(1).permutation(len(T)); m=min(4000,len(o)//40*40)//40; o=o[:m*40]; im=T[o].reshape(m,40,8,8,3).transpose(0,2,1,3,4).reshape(m*8,320,3); w=(1+2*M[o]).reshape(m,40,8,8).transpose(0,2,1,3).reshape(m*8,320).astype(np.float32)
    P=quantSH(im,3,FX,graine=sd,ban=BAN,poids=w,seuil=[128,110,150,95][sd],sh=False)[3]; R=[cases(v,k,P) for v,k in V]; e=0; flou=lambda q:INV(np.stack([gf(LIN(q)[...,c],.8) for c in range(3)],2))
    for (v,_),(ix,c) in zip(V,R): e+=(((flou(image(ix,c,P).astype(float))-flou(v))@MET.T)**2).sum(2).mean()
    return g,sd,e/len(V),P,R
if __name__=='__main__':
    L=pickle.load(open(sys.argv[1],'rb'))          # (index, palette, sequence)
    with Pool(min(12,os.cpu_count() or 1)) as p:
        U={}; [U.setdefault((x.tobytes(),str(q)),(x,q)) for x,q,_ in L]; V=dict(zip(U,p.map(src,U.values(),chunksize=1))); G=sorted({s for _,_,s in L}); K={g:[k for k,z in enumerate(L) if z[2]==g] for g in G}
        Z=p.map(palettes,[(g,sd,[V[L[k][0].tobytes(),str(L[k][1])] for k in K[g]]) for g in G for sd in range(4)],chunksize=1)
    P=[]; O=[None]*len(L)
    for g in G:
        z=min((z for z in Z if z[0]==g),key=lambda z:(z[2],z[1])); P+=z[3]
        for k,r in zip(K[g],z[4]): O[k]=r
    pickle.dump((P,O),open(sys.argv[2],'wb'),4)
