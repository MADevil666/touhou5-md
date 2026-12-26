"""Langues -> src/lang_data.c/.h : dialogues, fins, bilan, bonus, menus en francais, espagnol, portugais et japonais (gen/lang/*.txt, numeros de gen/langx.py).
A lancer apres gen/th05.py et gen/end.py (les textes anglais servent de trame). Lettres accentuees : elles prennent la place de signes inutilises de la police.
Japonais : polices libres k8x12 (dialogues et fins) et Misaki 8x8 (menus, bonus, bilan), gen/fonts. Dialogues japonais : _DM0x.TX2 d'origine s'ils existent
(sourcejp/*.DAT), sinon la traduction provisoire gen/lang/jp_dlg.txt."""
import sys; sys.dont_write_bytecode=True
import os,re,json,unicodedata
ROOT=os.path.dirname(os.path.dirname(os.path.abspath(__file__))); sys.path[:0]=[os.path.join(ROOT,'gen')]
import numpy as np
from PIL import Image
from langx import dialogs,ends,para,TI
GDK=os.environ.get('GDK') or os.path.join(os.path.expanduser('~'),'Touhou5','tools','sgdk')
rdl=lambda f:open(os.path.join(ROOT,'gen','lang',f),encoding='utf-8').read().splitlines()
LAT=('fr','es','pt'); SYM='①②③④⑤'; err=[]
num=lambda f:{int(a):b for a,b in(l.split('|',1) for l in rdl(f) if l)}
EN,EE=dialogs(),ends()
def order(it):
    r={}
    for t in it: r.setdefault(t,len(r)+1)
    return r
KD=order(t for k,p in sorted(EN.items()) for s,fc,l in p if s!=255 for t in[para(l)] if t); KE=order(q[3] for o in EE for q in o if q[0]=='LINE' and '===' not in q[3])
NB='\u00a0'
def wrap(s,n):
    s=re.sub(r' ([!?:»])',NB+r'\1',s).replace('« ','«'+NB); r=[]; l=''
    for w in s.split(' '):
        if l and len(l)+len(w)+1>n: r.append(l); l=w
        else: l=(l+' '+w).strip(' ')
    r.append(l)
    if max(map(len,r))>n: err.append(('trop long',n,s))
    return [q.replace(NB,' ') for q in r]
# ---------- latin
def latin(L):
    d,e=num(L+'_dlg.txt'),num(L+'_end.txt'); assert set(d)==set(KD.values()) and set(e)==set(KE.values()),(L,set(KD.values())^set(d),set(KE.values())^set(e)); D={}
    for k,p in EN.items():
        o=[]
        for s,fc,l in p:
            t=para(l); q=[] if s==255 or not t else [x for u in d[KD[t]].split('/') for x in wrap(u,19)]
            o.append((s,fc,q))
        D[k]=o
    E=[]
    for ops in EE:
        o=[]; shown=0
        for q in ops:
            if q[0]!='LINE': o.append(tuple(q[:4])); shown=0 if q[0]=='CLEAR' else shown; continue
            _,a,new,s,c=q; t=s if '===' in s else e[KE[s]]; b=c or '===' in s; l=[t] if b else wrap(t,38)
            if b: l=[' '*((38-len(x))//2)+x for x in l]
            if new: shown=0
            for i,x in enumerate(l):
                if shown==4 and '===' in x: continue            # filet du bas : il partirait seul sur une page de plus
                if shown==4: o.append(('KEY',0,0,None)); new=1; shown=0
                o.append(('LINE',a,int(bool(new)) if i==0 or shown==0 else 0,x)); shown+=1; new=0
        E.append(o)
    return D,E
# ---------- japonais
def jwrap(s,n):
    r=[]
    while len(s)>n:
        k=n
        while s[k] in '、。！？・ー～）」っゃゅょぁぃぅぇぉ': k-=1
        r.append(s[:k]); s=s[k:]
    return r+[s]
LARG=99
GAIJI={3:'♪',5:'\ue005',6:'②',7:'！',8:'？',9:'①',10:'！！',11:'！？',12:'…',18:'♪',19:'☆',20:'④'}      # symboles des dialogues (th05/sprites/gaiji.bmp de ReC98)
ORIG=False                        # vrai : texte japonais, symboles et retraits gardes
def tx2(b,solo=False):             # meme format que gen/th05.py : dialog(), mais les lignes d'origine sont gardees
    cur=[]; i=b[0]|b[1]<<8; side=0; face=[15,15]; lines=[]; buf=None; parts=[]; mus=0
    def flush():
        nonlocal lines,buf,mus
        if buf is not None: lines.append(buf)
        buf=None; q=[x for l in lines if l.strip('\u3000 ') for x in jwrap(l.rstrip('\u3000 ') if ORIG else l.strip('\u3000 '),LARG)]; lines=[]
        if q: cur.append((side|mus,face[0]|face[1]<<4,q)); mus=0
    def endpart():
        nonlocal cur
        flush(); parts.append(cur); cur=[]
    while i<len(b):
        c=b[i]
        if c==0xFF:
            flush(); n=b[i+1] if i+1<len(b) else 0xFF; i+=2
            if n==0xFF: endpart(); face=[15,15]
            elif n==5 and solo: i=b.index(0,i)+1; mus=0x40
            elif n==5: i=b.index(0,i)+1; endpart(); face=[15,15]
            elif n==9: mus|=0x20 if b[i] else 0x10; i=b.index(b'\x0a',i)+2; side=1
            else: side=n
        elif c in(0,1): side=c; i+=1
        elif c==5: mus|=0 if b[i+1]==0x24 else 0x40; i=b.index(0,i)+1
        elif c==2: face[side]=min(b[i+1],15); i+=2
        elif c==0x0c:
            if ORIG: buf=(buf or '')+GAIJI[b[i+1]]
            i+=2
        elif c==0x0e: i+=2
        elif c in(0x0d,0x0b):
            if buf is not None: lines.append(buf)
            buf='' if c==0x0d else None; i+=1
        elif 0x81<=c<=0x9f or 0xe0<=c<=0xea: buf=(buf or '')+b[i:i+2].decode('cp932'); i+=2
        else: buf=(buf or '')+chr(c); i+=1
    return parts
def original(d):                   # dossier des _DM0x.TX2 -> memes numeros que l'anglais
    R=lambda n:open(os.path.join(d,'_DM%02d.TX2'%n),'rb').read(); D={}
    for n in range(7):
        q=tx2(R(n))
        if n==3: q=[x for p in q[:4] for x in(p,[])]+tx2(R(9),True)[:8]+tx2(R(8),True)[:8]
        if n==5: q=[x for p in q[:4] for x in(p,[])]
        for k,p in enumerate(q): D[n+1,k]=p+[(255,0,[])]
    return D
JD=None; JX=os.path.join(ROOT,'..','extraction','data','JP')      # sourcejp n'est jamais modifie : les archives sont extraites a part
JS=os.path.join(ROOT,'..','sourcejp')
if os.path.isdir(JS) and any(x.upper().endswith('.DAT') for x in os.listdir(JS)):
    import subprocess; os.makedirs(JX,exist_ok=True); subprocess.run([sys.executable,'-X','utf8',os.path.join(ROOT,'..','extraction','dat.py'),JS,JX],check=True,stdout=subprocess.DEVNULL)
def kana(d):
    return all(len(re.findall('[\u3041-\u30f6]',''.join(x for s,f,l in tx2(open(os.path.join(d,'_DM%02d.TX2'%n),'rb').read())[0] for x in l)))>20 for n in range(7))
for d,_,fs in os.walk(JX):         # l'archive du patch anglais porte le meme nom : seul un texte en kana est accepte
    if '_DM00.TX2' in fs and kana(d): JD=d
T0=original(os.path.join(ROOT,'..','extraction','data','D2')); assert {k:[q[:2] for q in p] for k,p in T0.items()}=={k:[q[:2] for q in p] for k,p in EN.items()},'lecteur TX2 : ecart avec gen/th05.py'
LARG=18; ORIG=True
def japanese():
    fins=[[tuple(q) for q in o] for o in json.load(open(os.path.join(ROOT,'gen','lang','jp_end.json'),encoding='utf-8'))]
    if JD: D=original(JD); assert set(D)==set(EN); print('dialogues japonais d origine :',JD); return D,fins
    print('dialogues japonais : traduction provisoire (pas de _DM0x.TX2 japonais dans sourcejp)')
    d=num('jp_dlg.txt'); assert set(d)==set(KD.values()); D={}
    for k,p in EN.items():
        o=[]
        for s,fc,l in p:
            t=para(l); q=[] if s==255 or not t else [x for u in d[KD[t]].split('/') for x in jwrap(u,18)]
            o.append((s,fc,q))
        D[k]=o
    return D,fins
TXT={L:latin(L) for L in LAT}; TXT['jp']=japanese()
ui=[l.split('|') for l in rdl('ui.txt') if l and l[0]!='#']; assert all(len(q)==6 for q in ui),[q for q in ui if len(q)!=6]
for q in ui:
    m=27 if q[0][0]=='B' else 39 if q[0][0] in 'DO' else 14 if q[0][:3]=='V_L' else 38
    for t in q[1:]:
        if len(t)>m: err.append((q[0],len(t),t))
o=open(ROOT+'/src/end_data.c',encoding='latin1').read(); ct=[s for s in re.findall(r'"([^"]*)"',o[o.index('cast_text[47]'):o.index('const EndOp* const endings')])]; assert len(ct)==47
role=dict((l.split('|')[0],l.split('|')) for l in rdl('cast.txt') if l); role['Asst. Professor']=role['Asst. Professor']
titles=[l.split('|') for l in rdl('titles.txt') if l and l[0]!='#']; titles=[q[:3]+[q[2] if v=='=' else v for v in q[3:6]]+q[6:] for q in titles]
assert [(int(q[0]),q[1]) for q in titles]==[(s,k) for s in range(1,8) for k in 'NMB']
for q in titles:
    for v in q[2:]:
        for l in v.split('/'):
            if len(l)>(28 if q[1]=='N' else 25): err.append(('titre trop long',l))
for s in range(7):                 # place des signes japonais des titres : gen et ovTile (src/overlay.h)
    k=len({c for q in titles[s*3:s*3+3] for c in q[6] if ord(c)>126}); assert k<=30,('trop de signes',s+1,k)
def castl(i):
    r=[]
    for t in ct:
        s=t.strip(); m=re.match(r' (\S.*?)\s{2,}\(?(.*?)\)?$',t) if t[0]==' ' and t[1]!=' ' else None
        if m and m[1] in role: r.append(' '+role[m[1]][i]+t[t.index(m[2])-(0):].rjust(39-len(role[m[1]][i])))
        elif t.rstrip().endswith(')') and t.rstrip()[:-1].split('(')[-1] in role: a,b=t.rsplit('(',1); b='('+role[b.rstrip()[:-1]][i]+')'; a=a.rstrip(); r.append(a+b.rjust(40-len(a)))
        elif s in role and role[s][i]: r.append(role[s][i].center(40).rstrip())
        else: r.append(t)
    for q in r:
        if len(q)>40: err.append(('galerie',q))
    return r
def castj():                       # comme l'original : noms en anglais, titres des jeux en japonais
    J=dict(zip('12345',('靈異伝','封魔録','夢時空','幻想郷','怪綺談'))); r=[]
    for q in ct:
        m=re.match(r'No\.(\d) .*?([\d,]+)$',q); l='No.%s 「東方%s」'%(m[1],J[m[1]]) if m else ''; r.append(l+m[2].rjust(40-len(l)) if m else q)
    return r
CAST=[castl(1),castl(2),castl(3),castj()]
MUSJ=[' 1  怪綺談　～ Mystic Square',' 2  Dream Express',' 3  魔法陣　～ Magic Square',' 4  夢想時空',' 5  霊天　～ Spiritual Heaven',' 6  Romantic Children',' 7  プラスチックマインド',' 8  メイプルワイズ',' 9  禁断の魔法　～ Forbidden Magic','10  真紅の少女　～ Crimson Dead!!','11  裏切りの少女　～ Judas Kiss','12  the Last Judgement','13  悲しき人形　～ Doll of Misery',"14  世界の果て　～ World's End",'15  神話幻想　～ Infinite Being','16  不思議の国のアリス','17  the Grimoire of Alice','18  神社','19  Endless','20  久遠の楽園','21  Mystic Dream','22  Peaceful Romancer','23  魂の休らむ所']
# ---------- lettres accentuees dans la police de SGDK (blanc sur noir, 16 signes par rangee a partir de l'espace)
F=np.asarray(Image.open(os.path.join(GDK,'res','image','font_default.png')).convert('L')); F=(F>100).astype(int); F=np.stack([F[y:y+8,x:x+8] for y in range(0,48,8) for x in range(0,128,8)])
ch=lambda c:F[ord(c)-32].copy(); pat=lambda s:np.array([[int(c=='X') for c in r] for r in s.split(',')])
ACC={'\u0301':'....XX..,...X....','\u0300':'..XX....,....X...','\u0302':'...XX...,..X..X..','\u0303':'..XX.X..,.X.XX...','\u0308':'.X...X..,........'}
SP={'Ú':'....X...,XX.X..XX,XX....XX,XX....XX,XX....XX,XX....XX,.XXXXXX.,........','«':'........,..X..X..,.X..X...,X..X....,.X..X...,..X..X..,........,........','»':'........,X..X....,.X..X...,..X..X..,.X..X...,X..X....,........,........','º':'.XXX....,X...X...,X...X...,.XXX....,........,XXXXX...,........,........','°':'.XXX....,XX.XX...,.XXX....,........,........,........,........,........'}
def accent(c):
    if c in SP: return pat(SP[c])
    if c in '¿¡': return np.roll(ch({'¿':'?','¡':'!'}[c])[::-1,::-1],1 if ch('?')[7].sum()==0 else 0,0)
    b,m=unicodedata.normalize('NFD',c); g=ch(b)
    if m=='\u0327': g[7]=pat('...XX...')[0]; return g
    if b.islower():
        g[:2]=0
        if b=='i': g[2]=0
    else: g=np.vstack([np.zeros((2,8),int),g[[1,2,3,5,6]] if b=='A' else g[[1,2,3,4,6]],g[7:]])
    g[:2]=pat(ACC[m]); return g
FREE='$&;<@[\\]^`{|}#_*"'
code={}; fonts=[]
for i,L in enumerate(LAT):
    a=''.join([x for p in TXT[L][0].values() for s,f,l in p for x in l]+[q[3] for o in TXT[L][1] for q in o if q[3]]+[q[2+i] for q in ui]+[q[3+i] for q in titles]+CAST[i]); s=sorted({c for c in a if ord(c)>126}-set(SYM)); bad=[c for c in FREE if c in a]
    if bad: err.append((L,'signes reserves utilises',bad))
    if len(s)>len(FREE): err.append((L,len(s),'accents',s))
    code[L]=dict(zip(s,FREE)); fonts.append([(FREE[j],accent(c)) for j,c in enumerate(s) if j<len(FREE)]); print(L,len(s),'lettres',''.join(s))
def lat(L):
    def f(s): return ''.join(chr(SYM.index(c)+1) if c in SYM else code[L].get(c,c) if L in code else c for c in s)
    return f
# ---------- glyphes japonais
def bdf(f,asc):
    g={}
    for m in re.finditer(r'ENCODING (\d+)\n(?:.*\n){2}BBX (\d+) (\d+) (-?\d+) (-?\d+)\nBITMAP\n((?:[0-9A-F]+\n)*)ENDCHAR',open(os.path.join(ROOT,'gen','fonts',f)).read()):
        w,h,x,y=map(int,m.groups()[1:5]); o=[0]*asc[0]; t=asc[1]-y-h
        for i,l in enumerate(m[6].split()):
            if 0<=t+i<asc[0]: o[t+i]=(int(l[:2],16)>>max(x,0))&255
        g[chr(int(m[1]))]=o
    return g
G12,G8=bdf('k8x12.bdf',(12,10)),bdf('misaki_gothic.bdf',(8,6)); S5=['.....X..,....XX..,...XX..X,..XX..XX,......X.,...XXX..,..XX....,........','.XX.XX..,XXXXXXX.,XXXXXXX.,XXXXXXX.,.XXXXX..,..XXX...,...X....,........','...X....,..XXX...,XXXXXXX.,.XXXXX..,.XXXXX..,XX...XX.,........,........','..XXXX..,.X....X.,X.....XX,.XXXXXX.,........,.X.X.X..,X.X.X...,........','........,XXXXXXX.,.XXXXX..,..XXX...,...X....,........,........,........']
S5.append('...X.X..,...X.X..,.XXX.XXX,........,.XXX.XXX,...X.X..,...X.X..,........')      # colere
for c,s in zip(SYM+'\ue005',S5): G12[c]=[0,0]+[int(''.join('1' if x=='X' else '0' for x in r),2) for r in s.split(',')]+[0,0]
norm=lambda s:s.replace('〜','～')
class Glyphs:
    def __init__(s,font,h): s.f,s.t,s.h,s.i=font,[],h,{}
    def enc(s,x):
        o=''
        for c in norm(x):
            if ord(c)<127: o+=c; continue
            if c not in s.i:
                if c not in s.f: err.append(('glyphe absent',c)); continue
                s.i[c]=len(s.t); s.t.append(s.f[c])
            k=s.i[c]; o+=chr(0x80|k>>6)+chr(0x40|k&63)
        return o
J12,J8=Glyphs(G12,12),Glyphs(G8,8); J12.enc('\u3000'+SYM)
full=lambda s:''.join(chr(ord(c)+0xFEE0) if 33<=ord(c)<127 else '\u3000' if c==' ' else c for c in s)
j12=lambda s:J12.enc(full(s))
# ---------- ecriture
def cs(q): return '0' if q is None else '"'+''.join('\\%03o'%ord(c) if ord(c)<32 or ord(c)>126 or c in '"\\?' else c for c in q)+'"'
out=['// GENERE par gen/lang.py - ne pas editer\n#include "lang_data.h"\n']; langs=list(LAT)+['jp']
for n,L in enumerate(langs):
    f=lat(L) if L!='jp' else j12; D,E=TXT[L]
    for (st,k),p in D.items(): out.append('static const Page %s%d_%d[] = {%s};\n'%(L,st,k,','.join('{%d,%d,%s}'%(s,fc,cs('\n'.join(f(x) for x in l)) if l else '0') for s,fc,l in p)))
    for st in range(1,8): out.append('static const Page* const %s%d[] = {%s};\n'%(L,st,','.join('%s%d_%d'%(L,st,k) for k in range(len([1 for q in D if q[0]==st])))))
    for k,o in enumerate(E): out.append('static const EndOp %se%d[] = {%s};\n'%(L,k,',\n'.join('{E_%s,%d,%d,%s}'%(a,b,c,cs(e if e is None else f(e))) for a,b,c,e in o)))
    out.append('static const char* const %sc[47] = {%s};\n'%(L,','.join(cs(lat(L)(q) if L!='jp' else J8.enc(q)) for q in CAST[n])))
out.append('const Page* const* const lang_dlg[4][7] = {%s};\n'%','.join('{'+','.join(L+str(s) for s in range(1,8))+'}' for L in langs))
out.append('const EndOp* const lang_end[4][12] = {%s};\n'%','.join('{'+','.join('%se%d'%(L,k) for k in range(12))+'}' for L in langs))
out.append('const char* const* const lang_cast[5] = {cast_text,%s};\n'%','.join(L+'c' for L in langs))
OLD=[l.split('|') for l in open(ROOT+'/gen/musiques.txt',encoding='utf8').read().split('\n') if l and l[0]!='#']; rang=[sum(q[0]==o[0] for o in OLD[:i])+1 for i,q in enumerate(OLD)]
out.append('const char* const mus_old[2][84] = {{%s},\n{%s}};\n'%(','.join(cs('%2d  %s'%(k,q[2])) for k,q in zip(rang,OLD)),','.join(cs(J8.enc('%2d  %s'%(k,q[3]))) for k,q in zip(rang,OLD))))
JEUX=['第１弾　東方靈異伝','第２弾　東方封魔録','第３弾　東方夢時空','第４弾　東方幻想郷','第５弾　東方怪綺談']; out.append('const char* const mus_game_jp[5] = {%s};\n'%','.join(cs(J8.enc(q)) for q in JEUX))
out.append('const char* const mus_jp[23] = {%s};\n'%','.join(cs(J8.enc(q)) for q in MUSJ))
out.append('const char* const ui_text[5][N_TX] = {\n%s};\n'%',\n'.join('{'+','.join(cs(q[1] if i==0 else lat(langs[i-1])(q[1+i]) if i<4 else J8.enc(q[5])) for q in ui)+'}' for i in range(5)))
out.append('const char* const stage_titles[5][7][3] = {%s};\n'%',\n'.join('{'+','.join('{'+','.join(cs((q[2] if i==0 else lat(langs[i-1])(q[2+i]) if i<4 else J8.enc(q[6])).replace('/','\n')) for q in titles[s*3:s*3+3])+'}' for s in range(7))+'}' for i in range(5)))
px=lambda r:'0x%08X'%int(''.join('F' if v else '0' for v in r),16)
for i,f in enumerate(fonts): out.append('static const Accent acc%d[] = {%s,{0,{0}}};\n'%(i,','.join('{%d,{%s}}'%(ord(c)-32,','.join(px(r) for r in g)) for c,g in f)))
out.append('const Accent* const lang_acc[5] = {0,acc0,acc1,acc2,0};\n')
NJ=len(J8.t); import salle; salle.ecrire(J8,cs,''.join(c for L in langs[:3] for c in code[L])); print('signes 8x8',NJ,'->',len(J8.t))      # les signes des commentaires viennent apres ceux du jeu
out.append('const u8 jp12[N_JP12][12] = {%s};\nconst u8 jp8[][8] = {%s};\n'%tuple(',\n'.join('{'+','.join('%d'%v for v in g)+'}' for g in J.t) for J in(J12,J8)))
bi=''.join(''.join(q[1:5]) for q in ui if q[0][:2] in('V_','U_')); assert all(c in salle.RANG for c in bi),[c for c in bi if c not in salle.RANG]      # textes du bilan
o=['static const u8 etr%s[] = {%s0};\n'%(L,''.join('%d,%d,'%(ord(q)-32,salle.RANG[c]) for c,q in code[L].items() if c in salle.RANG)) for L in langs[:3]]; assert max(salle.RANG[c] for L in langs[:3] for c in code[L] if c in salle.RANG)<256
out.append(''.join(o)+'const u8* const lang_etr[5] = {0,%s,0};      // police etroite : signe remplace, rang de la lettre accentuee\n'%','.join('etr'+L for L in langs[:3]))
assert not err,'\n'.join(map(str,list(dict.fromkeys(err))[:60]))
open(ROOT+'/src/lang_data.c','w',encoding='ascii').write(''.join(out))
open(ROOT+'/src/lang_data.h','w',encoding='ascii').write('// GENERE par gen/lang.py\n#pragma once\n#include <genesis.h>\n#include "gfx_data.h"\n#include "end_data.h"\nenum { EN, FR, ES, PT, JP, N_LANG };\nenum { %s, N_TX };\ntypedef struct { u8 c; u32 t[8]; } Accent;\n#define N_JP12 %d\n#define N_JP8 %d\nextern const u8* const lang_etr[5];\nextern const char* const mus_old[2][84], *const mus_game_jp[5];\nextern const char* const stage_titles[5][7][3];\nextern const Page* const* const lang_dlg[4][7];\nextern const EndOp* const lang_end[4][12];\nextern const char* const* const lang_cast[5];\nextern const char* const mus_jp[23];\nextern const char* const ui_text[5][N_TX];\nextern const Accent* const lang_acc[5];\nextern const u8 jp12[N_JP12][12];\nextern const u8 jp8[][8];\n'%(', '.join(q[0] for q in ui),len(J12.t),NJ))
print('japonais :',len(J12.t),'signes 8x12,',len(J8.t),'signes 8x8')
if len(sys.argv)>1:
    g=[(c,a) for i in range(3) for c,a in fonts[i]]; im=np.zeros((9*8,16*9),int)
    for i,(c,a) in enumerate(g): y,x=i//16*9,i%16*9; im[y:y+8,x:x+8]=a
    w='怪綺談靈夢魔界難易度'; 
    for i,c in enumerate(w): im[40:52,i*9:i*9+8]=[[b>>(7-k)&1 for k in range(8)] for b in G12[c]]; im[56:64,i*9:i*9+8]=[[b>>(7-k)&1 for k in range(8)] for b in G8[c]]
    Image.fromarray((im*255).astype(np.uint8)).resize((im.shape[1]*6,im.shape[0]*6),0).save(sys.argv[1])
