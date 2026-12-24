"""Fin du jeu (Good Endings 1 a 4, Bad Endings 1 a 4, Extra Endings 1 a 4), galerie de l'Extra et generique -> src/end_data.*
Images .PI a l'echelle 1:1 (320x176 en haut de l'ecran sur 320x200), scripts _ED1x.TXT et _ED0x.TXT anglais remis en page sur 38 colonnes, textes STFxx.CDG aux 3/4."""
import sys; sys.dont_write_bytecode=True
import os,re,unicodedata,json,pickle,subprocess,tempfile
ROOT=os.path.dirname(os.path.dirname(os.path.abspath(__file__))); sys.path[:0]=[os.path.join(ROOT,'gen'),os.path.join(ROOT,'..','extraction')]
import numpy as np
from PIL import Image
from gfx98 import pi,rd,bfnt
from pmd import Song
md=lambda c:sum(int(round(int(v)*7/255))<<s for v,s in zip(c,(1,5,9)))
words=lambda t:[int(''.join('%X'%v for v in r),16) for r in t]
W,H=40,22; tiles=[]; idx={}; pics=[]; pid={}; pals=[]
def tile(t):
    k=t.astype(np.uint8).tobytes()
    if k not in idx: idx[k]=len(tiles); tiles.append(t)
    return idx[k]
CUT={('ed02',2):24,('ed03',2):24,('ed03',3):24}      # lignes coupees en haut plutot qu'en bas : texte manuscrit dans le bas de l'image
def picture(name,q):                 # q : quart 0-3, None = zone du fond situee sous l'image
    k=(name,q)
    if k not in pid:
        im,p=pi(rd(name.upper()+'.PI','D1')); x=im[64:240,160:480] if q is None else im[(q>>1)*200+CUT.get(k,0):(q>>1)*200+CUT.get(k,0)+176,(q&1)*320:(q&1)*320+320]
        if name=='white': x=np.full((176,320),15); p=pi(rd('ED06.PI','D1'))[1]
        pid[k]=len(pics); pics.append((x,p,name.startswith('ex')))
    return pid[k]
# ---------- scripts
GL={'t':1,'h':2,'5':2,'19':3,'20':4}; NAME=re.compile(r'\s*(Reimu|Marisa|Mima|Yuuka|Shinki):'); MUS={'ed01':0,'ed02':1,'ed00':2}
def script(c,k=1):                # k : 1 bonne fin, 0 mauvaise fin, 2 fin de l'Extra
    t=rd('_ED%d%d.TXT'%(k,c),'D1').decode('cp932'); t=re.sub('[\r\n\x20]','',t).replace('\uf8f0',' '); i=0; ops=[]; col=15; paras=[]; seg=''; nl=True; new=True; pic=None; shown=0
    def arg(d):
        nonlocal i
        m=re.match(r'\d+',t[i:]); 
        if not m: return d
        i+=m.end(); return int(m[0])
    def endseg():
        nonlocal seg
        if seg.strip():
            s=''.join(ch if ord(ch)<32 else '.' if ch=='・' else unicodedata.normalize('NFKC',ch) for ch in seg); assert all(ord(q)<127 for q in s),s
            b='===' in s or ' ENDING #' in s or s.startswith(('BAD ENDING','GOOD ENDING')) or 'Congratulations' in s or 'without using continues' in s
            if paras and not NAME.match(s) and not b and paras[-1][0]==col and not paras[-1][2] and paras[-1][3]==0: paras[-1][1]+=' '+s.strip()
            else: paras.append([col,s.strip(),b,0])
        seg=''
    def flush():                      # ecrit les paragraphes ; decoupe toutes les 4 lignes
        nonlocal new,shown,paras
        endseg(); out=[]
        for co,s,b,_ in paras:
            s=re.sub(' +([\x01-\x04])',r'\1',s)
            if b: L=['='*30] if '===' in s else ['Try to clear the game','without using continues!'] if 'continues' in s else [s]; L=[' '*((38-len(q))//2)+q for q in L]
            else:
                L=[]; l=''
                for w in s.split():
                    if len(l)+len(w)+1>38: L.append(l); l=w
                    else: l=(l+' '+w).strip()
                L.append(l)
            out+=[(co,q) for q in L]
        if new: shown=0
        if out and shown+len(out)>4 and not(paras and paras[-1][2]): assert new,(c,shown,out); per=-(-len(out)//-(-len(out)//4))
        else: per=5
        for k,(co,q) in enumerate(out):
            if k and k%per==0: ops.append(('KEY',0,0,None)); new=True; shown=0
            ops.append(('LINE',{15:0,11:1,14:2}[co],int(new),q)); new=False; shown+=1
        paras=[]
    while i<len(t):
        ch=t[i]; i+=1
        if ch=='\\':
            o=t[i].lower(); i+=1
            if o=='n': endseg()
            elif o=='s':
                flush()
                if t[i]=='-': i+=1
                else: arg(0); ops.append(('KEY',0,0,None))
                new=True
            elif o=='k': flush(); ops.append(('KEY',0,0,None))
            elif o=='c': endseg(); col=arg(15)
            elif o=='t': arg(100)
            elif o=='v': flush(); ops.append(('SPEED',0,arg(2),None))
            elif o=='m': flush(); m=re.match(r',(\w+)',t[i:]); i+=m.end(); ops.append(('MUSIC',MUS[m[1]],0,None))
            elif o=='p':
                if t[i]=='=': i+=1; flush(); ops.append(('CLEAR',0,0,None)); ops.append(('PIC',picture(pic,None),0,None)); new=True
                else: m=re.match(r',(\w+)\.pi',t[i:]); i+=m.end(); pic=m[1]
            elif o=='=':
                flush(); sp=0
                if t[i]=='=': i+=1; q=arg(0); i+=t[i]==','; sp=arg(1)
                else: q=arg(4)
                ops.append(('PIC',picture(pic,q),sp,None))
            elif o in 'fw':
                flush(); n=t[i].lower()
                if n in 'io': i+=1; ops.append(('FADE',(o=='w')*2+(n=='o'),arg(1),None))
                elif n=='m': i+=1; arg(1); ops.append(('MUSOFF',0,0,None))
                else: ops.append(('WAIT',0,arg(64),None))
            elif o=='$': break
            else: raise ValueError('commande \\'+o)
        elif ch=='@':
            m=re.match(r'\d+|!!|[?!]|[tThH]',t[i:]); i+=m.end(); g=m[0].lower(); seg+=chr(GL[g]) if g in GL else g
        else: seg+=ch
    ops.append(('END',0,0,None)); return ops
picture('white',None); S=[script(c,k) for k in(1,0,2) for c in range(4)]
def script_jp(c,k):                # meme script, texte japonais d'origine (archive $_ du dossier sourcepc98) : ses propres lignes, une page par \\s ; couleur choisie par le premier caractere
    t=rd('_ED%d%d.TXT'%(k,c),'Dold1').decode('cp932'); t=re.sub('[\r\n\x20]','',t); i=0; ops=[]; cm={}; col=15; seg=''; new=True; pic=None
    def arg(d):
        nonlocal i
        m=re.match(r'\d+',t[i:])
        if not m: return d
        i+=m.end(); return int(m[0])
    def flush():
        nonlocal seg,new,col
        if seg.strip('\u3000 '):
            col=cm.get(seg[0],col); s=seg.rstrip('\u3000 '); s='\u3000'*8+'\uff1d'*20 if '====' in s else s
            while s:                      # 38 colonnes ; suite alignee sous le texte, jamais de ponctuation en tete de ligne
                n=38
                while n<len(s) and s[n] in '\u3001\u3002\uff01\uff1f\u30fb\u30fc\uff5e\uff09\u2460\u2461\u2462\u2463\u3063\u3083\u3085\u3087\u3041\u3043\u3045\u3047\u3049': n-=1
                ops.append(('LINE',{15:0,11:1,14:2,5:2}[col],int(new),s[:n])); new=False; s=s[n:]; s=s and '\u3000'*4+s
        seg=''
    while i<len(t):
        ch=t[i]; i+=1
        if ch=='\\':
            o=t[i].lower(); i+=1
            if o=='n': flush()
            elif o in 'sk':
                flush()
                if t[i]=='-': i+=1
                elif not new: arg(0); ops.append(('KEY',0,0,None)); new=o=='s'
                else: arg(0)
            elif o=='c':
                if t[i]=='=': m=re.match(r'=(.),(\d+)',t[i:]); i+=m.end(); cm[m[1]]=int(m[2])
                else: col=arg(15)
            elif o=='t': arg(100)
            elif o=='v': ops.append(('SPEED',0,arg(2),None))
            elif o=='m': flush(); m=re.match(r',(\w+)',t[i:]); i+=m.end(); ops.append(('MUSIC',MUS[m[1]],0,None))
            elif o=='p':
                if t[i]=='=': i+=1; flush(); ops.append(('CLEAR',0,0,None)); ops.append(('PIC',picture(pic,None),0,None)); new=True
                else: m=re.match(r',(\w+)\.pi',t[i:]); i+=m.end(); pic=m[1]
            elif o=='=':
                flush(); sp=0
                if t[i]=='=': i+=1; q=arg(0); i+=t[i]==','; sp=arg(1)
                else: q=arg(4)
                ops.append(('PIC',picture(pic,q),sp,None))
            elif o in 'fw':
                n=t[i].lower()
                if n in 'io': flush(); i+=1; ops.append(('FADE',(o=='w')*2+(n=='o'),arg(1),None))
                elif n=='m': i+=1; arg(1); ops.append(('MUSOFF',0,0,None))
                else: ops.append(('WAIT',0,arg(64),None))
            elif o=='$': break
            else: raise ValueError('commande \\'+o)
        elif ch=='@':
            m=re.match(r'\d+|!!|[?!]|[tThH]',t[i:]); i+=m.end(); g=m[0].lower(); seg+='\u2460\u2461\u2462\u2463'[GL[g]-1] if g in GL else {'!!':'\uff01\uff01','!':'\uff01','?':'\uff1f'}[g]
        else: seg+=ch
    flush(); ops.append(('END',0,0,None)); return ops
n0=len(pics); SJ=[script_jp(c,k) for k in(1,0,2) for c in range(4)]; print('images en plus pour le japonais',len(pics)-n0)
# ---------- sequences : les images enchainees par un fondu partagent trois palettes ; une sequence par fin ou presque, une image commune a plusieurs fins existe dans chacune
SCR=(2,5,3,6, 4,1,0,1, 1,1,3,3); noms={n:k for k,n in pid.items()}; SEQ={}; vari={}
def variante(n,t):
    if (n,t) not in vari:
        if n in SEQ: pics.append(pics[n]); noms[len(pics)-1]=noms[n]; vari[n,t]=len(pics)-1
        else: vari[n,t]=n
        SEQ[vari[n,t]]=t
    return vari[n,t]
def sequence(n,q,c): return 0 if n in('white','edbk0') or (n,q) in(('ed06',0),('ed01',0)) else 1 if n=='edbk1' else 3 if n=='edbk2' else SCR[c]
for L in(S,SJ):
    for c,ops in enumerate(L):
        cur=None; noir=True
        for i,o in enumerate(ops):
            if o[0]=='FADE': noir=bool(o[1]&1)
            if o[0]=='PIC':
                n=variante(o[1],sequence(*noms[o[1]],c)); ops[i]=(o[0],n)+tuple(o[2:])
                assert cur is None or noir or noms[cur][0]=='white' or SEQ[cur]==SEQ[n],('fondu entre deux sequences',c,cur,n); cur=n
json.dump(SJ,open(ROOT+'/gen/lang/jp_end.json','w',encoding='utf-8'),ensure_ascii=False,indent=0)
# ---------- galerie de l'Extra (allcast) : 7 ecrans par personnage, tables et textes de MAINE.EXE
CF=((1,7,8,9,10,16,15),(1,11,11,11,3,16,15),(1,12,12,13,4,16,15),(1,14,5,14,6,16,15)); CQ=((1,0,1,3,0,0,0),(1,0,1,2,1,1,1),(1,2,0,1,0,2,2),(1,0,0,2,0,3,3)); CN=(1,2,6,10,9,12,7)
cast=[picture('exed%02d'%f,q) for a,b in zip(CF,CQ) for f,q in zip(a,b)]
exe=open(os.path.join(ROOT,'..','sourcepc98','MAINE.EXE'),'rb').read(); exe=exe[exe.rfind(b'EXED15.pi\0')+10:].split(b'\0')[:sum(CN)]; ctxt=[]
for q in exe:
    q=q.decode('cp932'); m=re.match(r'(No\.\d) .*?～ (.*?)\s+([\d,]+)$',q)
    q=q.replace('Assistant Professor','Asst. Professor')
    if m: l,r=m[1]+' '+m[2].replace('Dim. Dream...','Dim. Dream'),m[3].replace('1996,1997','96,97')
    else:
        q=q.replace('( ','(').replace(' )',')').strip(); l,r=(re.split(r'\s{3,}',q)+[''])[:2]
        if r and len(l)+len(r)<39: l=' '+l
    if q.startswith('Touhou'): l,r='Touhou Project  -  All Cast',''
    if not r: ctxt.append(' '*((40-len(l))//2)+l if not q.startswith('Amusement') else l.rjust(40))
    else: assert len(l)+len(r)<40,(l,r); ctxt.append(l+' '*(40-len(l)-len(r))+r)
assert len(ctxt)==47 and max(map(len,ctxt))<=40
# ---------- images japonaises d'origine (texte dessine) : ajoutees a la fin, end_jp donne la remplacante de chaque image
nen=len(pics); pjp=list(range(nen)); JPD=os.path.join(ROOT,'..','extraction','data','JP','D1')
if os.path.isdir(JPD):
    for n,(name,q) in sorted({**{n:k for k,n in pid.items()},**noms}.items()):
        f=name.upper()+'.PI'
        if name=='white' or q is None or rd(f,'D1')==rd(f,'JP/D1'): continue
        im,p=pi(rd(f,'JP/D1')); c=CUT.get((name,q),0); x=im[(q>>1)*200+c:(q>>1)*200+c+176,(q&1)*320:(q&1)*320+320]
        if (x!=pics[n][0]).any(): pjp[n]=len(pics); pics.append((x,p,pics[n][2])); SEQ.update({pjp[n]:SEQ[n]} if n in SEQ else {})
print('images japonaises',len(pics)-nen)
# ---------- couleurs : degrades refaits et trois palettes par sequence (gen/degrades.py) ; la galerie sepia garde les 16 couleurs et le grain du dessin
cut=lambda q:q.reshape(H,8,W,8,-1).transpose(0,2,1,3,4).reshape(H*W,8,8,-1)
seen={}; L=[]
for n,(x,p,g) in enumerate(pics):
    if not g and (x.tobytes(),str(p),SEQ[n]) not in seen: seen[x.tobytes(),str(p),SEQ[n]]=len(L); L.append((x,p,SEQ[n]))
with tempfile.TemporaryDirectory() as d:
    a,b=os.path.join(d,'e.pkl'),os.path.join(d,'s.pkl'); pickle.dump(L,open(a,'wb')); subprocess.run([sys.executable,os.path.join(ROOT,'gen','degrades.py'),a,b],check=True)
    with open(b,'rb') as f: PE,R=pickle.load(f)
pals=[[md(c) for c in q] for q in PE]; SETS=len(pals)//3; assert SETS==max(SEQ.values())+1 and all(p[2]==0xEEE for p in pals); maps=[]; cell=[]; attr=[]
for n,(x,p,g) in enumerate(pics):
    if g:
        pp=[md(c) for c in p]
        if pp not in pals: pals.append(pp)
        attr.append(pals.index(pp)); cell+=[0]*(H*W); maps.append([tile(t[...,0]) for t in cut(x)]); continue
    ix,a=R[seen[x.tobytes(),str(p),SEQ[n]]]; attr.append(SEQ[n]*3); cell+=a.tolist(); maps.append([tile(t) for t in ix])
assert len(tiles)<1<<16
# ---------- symboles 8x8 : goutte, coeur, etoile, colere, touche
G=['.....X..,....XX..,...XX..X,..XX..XX,......X.,...XXX..,..XX....,........','.XX.XX..,XXXXXXX.,XXXXXXX.,XXXXXXX.,.XXXXX..,..XXX...,...X....,........','...X....,..XXX...,XXXXXXX.,.XXXXX..,.XXXXX..,XX...XX.,........,........','..XXXX..,.X....X.,X.....XX,.XXXXXX.,........,.X.X.X..,X.X.X...,........','........,XXXXXXX.,.XXXXX..,..XXX...,...X....,........,........,........']
glyph=[np.array([[15 if q=='X' else 1 for q in r] for r in g.split(',')]) for g in G]
# ---------- generique
P=pi(rd('ED01.PI','D1'))[1].astype(float); st=[]; sidx={bytes(64):-1}; stf=[]
def cdg(n):
    b=rd(n,'D1'); w=lambda o:b[o]|b[o+1]<<8; ps,w_,h=w(0),w(2),w(4); return sum(np.unpackbits(np.frombuffer(b[16+(k+1)*ps:16+(k+2)*ps],np.uint8)).reshape(h,w_)[::-1].astype(int)<<k for k in range(4))
prev=[]
for i in range(11):
    a=cdg('STF%02d.CDG'%i); a=np.where(a==1,0,P.mean(1)[a]); ys,xs=np.nonzero(a); a=a[ys.min():ys.max()+1,xs.min():xs.max()+1]; h,w=a.shape; nh,nw=round(h*.75),round(w*.75)
    a=np.asarray(Image.fromarray(a.astype(np.float32)).resize((nw,nh),Image.BOX)); a=np.clip(a/200,0,1); cw,ch=-(-nw//8),-(-nh//8); o=np.zeros((ch*8,cw*8)); o[(ch*8-nh)//2:(ch*8-nh)//2+nh,(cw*8-nw)//2:(cw*8-nw)//2+nw]=a
    v=np.round(o*7).astype(np.uint8); v=np.where(v>0,v+1,0).astype(np.uint8); prev.append(v); m=[]         # rampe : indices 2 a 8
    for y in range(ch):
        for x in range(cw):
            t=v[y*8:y*8+8,x*8:x*8+8]; k=t.tobytes()
            if k not in sidx: sidx[k]=len(st); st.append(t)
            m.append(sidx[k])
    stf.append((cw,ch,m))
orb=bfnt(rd('STF00.BFT','D1'))[0]; part=bfnt(rd('STF01.BFT','D1'))[0]
def small(im):                       # 32 -> 24 : couleur la plus proche de la moyenne
    r=np.zeros((24,24),int); u=im.repeat(3,0).repeat(3,1).reshape(24,4,24,4).transpose(0,2,1,3).reshape(24,24,16)
    for y in range(24):
        for x in range(24):
            q=u[y,x]; q=q[q>0]
            if len(q)>7: r[y,x]=1+((P[1:]-P[q].mean(0))**2).sum(1).argmin()
    return r
spr=[t for f in orb for q in [small(f)] for t in [q[y:y+8,x:x+8] for x in(0,8,16) for y in(0,8,16)]]+list(part)
s=Song(os.path.join(ROOT,'..','extraction','data','D1','STAFF.M2')).run(); bars=[int(round(s.time[k*s.bar]*60)) for k in(30,48,76,92,120,172,188,204,220,236)]
u=rd('_UDE.TXT','D1').decode('cp932'); ude=[u[i:i+28].strip() for i in range(0,1050,30)]; assert len(ude)==35 and all(ude),ude
# ---------- ecriture
def arr(t_,n,v,f,per=16): return f'const {t_} {n}[{len(v)}] = {{\n'+''.join('  '+','.join(f%q for q in v[i:i+per])+',\n' for i in range(0,len(v),per))+'};\n'
tw=lambda T:[w for t in T for w in words(t)]
def cs(q): return '0' if q is None else '"'+''.join('\\%03o'%ord(c) if ord(c)<32 else '\\'+c if c in '"\\' else c for c in q)+'"'
gp=[md(c) for c in P.astype(int)]
D=[('u32','end_tiles',tw(tiles),'0x%08X',8),('u16','end_maps',[v for m in maps for v in m],'%d',40),('u8','end_cell',[cell[i]|cell[i+1]<<2|cell[i+2]<<4|cell[i+3]<<6 for i in range(0,len(cell),4)],'%d',40),('u8','end_picpal',attr,'%d',30),('u8','end_jp',pjp,'%d',30),('u16','end_pal',[v for p in pals for v in p],'0x%04X',16),
 ('u32','end_glyphs',tw(glyph),'0x%08X',8),('u32','staff_tiles',tw(st),'0x%08X',8),('u32','staff_spr',tw(spr),'0x%08X',8),('s16','staff_map',[v for w,h,m in stf for v in m],'%d',40),('u16','staff_pal',gp,'0x%04X',16),('u16','staff_bars',bars,'%d',16),('u8','cast_pic',cast,'%d',7),('u8','cast_lines',list(CN),'%d',7)]
o=0; txt=[]
for w,h,m in stf: txt.append((w,h,o)); o+=w*h
with open(ROOT+'/src/end_data.c','w') as f:
    f.write('// GENERE par gen/end.py - ne pas editer\n#include "end_data.h"\n')
    for g in D: f.write(arr(*g))
    f.write('const StaffText staff_text[%d] = {%s};\n'%(len(txt),','.join('{%d,%d,%d}'%q for q in txt)))
    f.write('const char* const ude[35] = {%s};\n'%','.join(map(cs,ude)))
    for c,q in enumerate(S): f.write('static const EndOp ed%d[] = {\n'%c+''.join('  {E_%s,%d,%d,%s},\n'%(a,b,d,cs(e)) for a,b,d,e in q)+'};\n')
    f.write('const char* const cast_text[47] = {\n%s};\n'%''.join('  %s,\n'%cs(q) for q in ctxt)); f.write('const EndOp* const endings[12] = {ed0, ed1, ed2, ed3, ed4, ed5, ed6, ed7, ed8, ed9, ed10, ed11};      // 4 bonnes, 4 mauvaises, 4 de l\'Extra\n')
with open(ROOT+'/src/end_data.h','w') as f:
    f.write('// GENERE par gen/end.py\n#pragma once\n#include <genesis.h>\nenum { E_END, E_PIC, E_LINE, E_KEY, E_CLEAR, E_MUSIC, E_MUSOFF, E_FADE, E_WAIT, E_SPEED };\ntypedef struct { u8 op, a; u16 b; const char* s; } EndOp;\ntypedef struct { u8 w, h; u16 map; } StaffText;\n')
    f.write(f'#define END_W {W}\n#define END_H {H}\n#define END_SETS {SETS}\n#define N_GLYPHS {len(glyph)}\n#define N_STAFF {len(st)}\n#define N_STAFFSPR {len(spr)}\n')
    for g in D: f.write(f'extern const {g[0]} {g[1]}[{len(g[2])}];\n')
    f.write('extern const StaffText staff_text[];\nextern const char* const ude[35];\nextern const EndOp* const endings[12];\nextern const char* const cast_text[47];\n')
print(len(pics),'images,',len(tiles),'tuiles',len(tiles)*32//1024,'Ko,',len(pals),'palettes ; generique',len(st),'tuiles ; mesures',bars); print([len(q) for q in S],'operations ; titres',len(ude)); assert 16+len(st)+len(spr)<1424
if __name__=='__main__' and len(sys.argv)>1:
    y=0; o=np.zeros((500,300),np.uint8)
    for v in prev: o[y:y+v.shape[0],:v.shape[1]]=v*31; y+=v.shape[0]+2
    q=np.zeros((24,300),np.uint8)
    for i,f in enumerate(orb): q[:,i*26:i*26+24]=small(f)*16
    o[470:494]=q; Image.fromarray(o).resize((900,1500),0).save(sys.argv[1])
    for q in S[0]+S[2]: print(q)
