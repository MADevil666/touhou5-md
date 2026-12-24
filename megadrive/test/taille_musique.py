import sys; sys.path.insert(0,'gen'); import music as M, xgm2, collections
from concurrent.futures import ProcessPoolExecutor
def un(f):
    import io,contextlib; s=io.StringIO(); B=M.Banque()
    with contextlib.redirect_stdout(s): F,P,d=M.convert(f,B,seuil=-20 if f=='OP' else -6)
    a=len(xgm2.flux(F,d,False)); b=len(xgm2.flux(P,d,True)); n={B.l[i-1] for k,i in B.i.items() if k[0]=='note'}; return s.getvalue().strip(),a,b,sum(len(x)+128 for x in n),{k:len(B.l[i-1]) for k,i in B.i.items() if k[0]=='bat'}
if __name__=='__main__':
    L='ST00 ST00B ST01 ST01B ST02 ST02B ST03 ST03B ST03C ST03D ST04 ST04B ST05 ST05B ST06 ST06B LOGO OP EXED ED00 ED01 ED02 STAFF NAME'.split()+[l.split('|')[1].strip() for l in open('gen/musiques.txt')]; ba={}; s=[0,0,0]
    with ProcessPoolExecutor(8) as e:
        for r in e.map(un,L):
            ba.update(r[4]); s=[s[0]+r[1],s[1]+r[2],s[2]+r[3]]; ' 6 FM' in r[0] and print(r[0][:150],r[1]//1024,r[2]//1024,r[3]//1024)
    print('FM %d PSG %d notes %d Ko'%tuple(x//1024 for x in s),'batterie',len(ba),sum(ba.values())//1024)
