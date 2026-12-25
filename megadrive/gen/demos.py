# Démos de TH05 (DEMO0.REC à DEMO3.REC : 5000 images de touches, puis 5000 images de « lent ») -> src/demo_data.h, en suites (durée, touches)
# Le hasard et les boulettes ne sont pas ceux du PC-98 : gen/demos.txt (démo, image, durée, touches) remplace les touches là où le joueur serait touché ; calculé par test/demofix.sh
import os,sys
R=os.path.dirname(os.path.dirname(os.path.abspath(__file__))); N=4996     # l'original s'arrête à DEMO_N - 4
def rec(i): d=open(f'{R}/../extraction/data/D2/DEMO{i}.REC','rb').read(); return bytearray(k&63|(64 if s else 0) for k,s in zip(d[:N],d[5000:]))
def runs(b,m=10**9):
    r=[]
    for v in b:
        if r and r[-1][1]==v and r[-1][0]<m: r[-1][0]+=1
        else: r.append([1,v])
    return r
T=R+'/gen/demos.txt'; fix=[tuple(map(int,l.split())) for l in open(T)] if os.path.exists(T) else []
if sys.argv[1:2]==['rec']:
    for i in range(4): open(f'{sys.argv[2]}/rec{i}.bin','wb').write(rec(i))
    sys.exit()
if sys.argv[1:2]==['fix']:
    for i in map(int,sys.argv[3:]):
        a,b=rec(i),open(f'{sys.argv[2]}/fix{i}.bin','rb').read(); fix=[q for q in fix if q[0]!=i]; p=0
        for n,v in runs([y if x!=y else -1 for x,y in zip(a,b)]):
            if v>=0: fix.append((i,p,n,v))
            p+=n
    fix.sort(); open(T,'w',newline='\n').write(''.join('%d %d %d %d\n'%q for q in fix))
out='// GENERE par gen/demos.py - ne pas editer : duree, touches (1 haut 2 bas 4 gauche 8 droite 16 bombe 32 tir 64 lent), 0 = fin\n'
for i in range(4):
    d=rec(i)
    for q,p,n,v in fix:
        if q==i: d[p:p+n]=bytes([v])*n
    r=runs(d,255); out+='static const u8 demo%d[] = {%s,0,0};\n'%(i,','.join('%d,%d'%tuple(q) for q in r)); print('demo',i,len(r)*2+2,'octets,',sum(q[2] for q in fix if q[0]==i),'images corrigees')
open(R+'/src/demo_data.h','w').write(out+'static const u8* const demo_rec[4] = {demo0, demo1, demo2, demo3};\n')
