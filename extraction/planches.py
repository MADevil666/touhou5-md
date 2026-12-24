from gfx98 import *
s,P=mpn(rd('ST00.MPN')); P=P.astype(np.uint8)
def paint(items,W,trans=0,bg=(60,0,60)):
    x=y=h=0; pos=[]
    for a in items:
        if x+a.shape[1]>W: x=0;y+=h+4;h=0
        pos.append((x,y)); x+=a.shape[1]+4; h=max(h,a.shape[0])
    o=np.zeros((y+h,W,3),np.uint8); o[:]=bg
    for a,(x,y) in zip(items,pos):
        r=o[y:y+a.shape[0],x:x+a.shape[1]]; m=a!=trans; r[m]=P[a][m]
    return Image.fromarray(o)
def B(n): return list(bfnt(rd(n))[0])
if __name__=='__main__':
    print('pal BFNT',bfnt(rd('ST00.BB1'))[1].tolist()); print([ (n,bfnt(rd(n))[2][-1]) for n in('ST00.BB1','MIKO16.BFT','REIMU.BFT')])
    paint(B('ST00.BB1')+B('ST00.BFT')+B('ST00.BMT'),840).save('planches/st00.png')
    it=[]
    for n in('REIMU','MARI','MIMA','YUKA'): it+=B(n+'.BFT')
    for n in('REIMU16','MARI16','MIMA16','YUKA16'): it+=B(n+'.BFT')
    paint(it+B('MIKO32.BFT')+B('MIKO16.BFT')+B('MIKOD.BFT'),440).resize((880,-1) if 0 else (880,2*paint(it+B('MIKO32.BFT')+B('MIKO16.BFT')+B('MIKOD.BFT'),440).size[1]),0).save('planches/miko.png')
    paint(list(s),640,trans=99).save('planches/mpn.png')
