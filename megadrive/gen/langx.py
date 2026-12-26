"""Exporte les textes anglais (relus dans src/gfx_data.c et src/end_data.c) en listes numerotees : gen/lang/en_dlg.txt, en_end.txt. Lu aussi par gen/lang.py."""
import re,os
ROOT=os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MARK='①②③④⑤'
def uns(s): return re.sub(r'\\([0-7]{3})',lambda m:MARK[int(m[1],8)-1],s).replace('\\"','"').replace('\\\\','\\')
def dialogs():
    g=open(ROOT+'/src/gfx_data.c',encoding='latin1').read(); D={}
    for m in re.finditer(r'static const Page dlg(\d+)_(\d+)\[\] = \{\n(.*?)\n\};',g,re.S):
        D[int(m[1]),int(m[2])]=[(int(a,0),int(b),[uns(q).replace('\n',' ') for q in l.replace('\\n','\n').split('\\013')]) for a,b,l in re.findall(r'\{(\w+),(\d+),(?:0|"((?:[^"\\]|\\.)*)")\}',m[3])]
    return D
TI=re.compile(r'^(Gatekeeper|Makai Person|Witch of Death|Black Witch|White Witch|Makai Maid|The Goddess of Makai|.*Gatekeeper)')
def para(l):
    l=[q for q in l if q]; return ('/' if l and TI.match(l[0]) and len(l)>1 else ' ').join(l)
SP=re.compile(r'\s*(Reimu|Marisa|Mima|Yuuka|Shinki):')
def ends():
    e=open(ROOT+'/src/end_data.c',encoding='latin1').read(); R=[]
    for k in range(12):
        b=re.search(r'const EndOp ed%d\[\] = \{\n(.*?)\n\};'%k,e,re.S)[1]; ops=[]
        for m in re.finditer(r'\{E_(\w+),(\d+),(\d+),(0|"(?:[^"\\]|\\.)*")\}',b):
            o,a,n,s=m[1],int(m[2]),int(m[3]),None if m[4]=='0' else uns(m[4][1:-1])
            if o!='LINE': ops.append([o,a,n,s]); continue
            c=s.startswith('  '); s=s.strip(); p=ops[-1] if ops else None
            if p and p[0]=='LINE' and not n and p[1]==a and not c and not p[4] and not SP.match(s): p[3]+=' '+s
            else: ops.append(['LINE',a,n,s,c])
        R.append(ops)
    return R
if __name__=='__main__':
    seen=[]; f=open(ROOT+'/gen/lang/en_dlg.txt','w',encoding='utf-8')
    for k,p in sorted(dialogs().items()):
        if k[0]==4 and k[1]>=0: pass
        f.write('# niveau %d dialogue %d\n'%k)
        for s,fc,l in p:
            t=para(l)
            if s==255 or not t or t in seen: continue
            seen.append(t); f.write('%d|%s|%s\n'%(len(seen),'B' if s&1 else 'J',t))
    f.close(); seen=[]; f=open(ROOT+'/gen/lang/en_end.txt','w',encoding='utf-8')
    for k,o in enumerate(ends()):
        f.write('# fin %d\n'%k)
        for q in o:
            if q[0]=='LINE' and q[3] not in seen and '===' not in q[3]: seen.append(q[3]); f.write('%d|%s\n'%(len(seen),q[3]))
    f.close()
