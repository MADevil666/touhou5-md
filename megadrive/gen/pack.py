"""Tuiles compressees (LZ4W de SGDK) par blocs de 128 tuiles au plus : u16 longueur du bloc, donnees... ; lues par pkTiles() (src/lang.h)."""
import os,subprocess,struct,hashlib,tempfile
from concurrent.futures import ThreadPoolExecutor
GDK=os.environ.get('GDK') or os.path.join(os.path.expanduser('~'),'Touhou5','tools','sgdk')
ROOT=os.path.dirname(os.path.dirname(os.path.abspath(__file__))); BLOC=128*32
def lz(b):
    k=hashlib.md5(b).hexdigest(); d=ROOT+'/gen/rendu/'; f=d+k+'.lz4w'
    if not os.path.exists(f):
        open(d+k+'.raw','wb').write(b); subprocess.run(['java','-jar',GDK+'/bin/lz4w.jar','p',d+k+'.raw',f,'-s'],check=True,capture_output=True); os.remove(d+k+'.raw')
    r=open(f,'rb').read(); return r+b'\0'*(len(r)&1)
def pack(words):                                                # mots de 32 bits -> liste d'octets alignee sur 2
    b=struct.pack('>%dI'%len(words),*words); B=[b[i:i+BLOC] for i in range(0,len(b),BLOC)]
    with ThreadPoolExecutor(4) as e: Z=list(e.map(lz,B))
    return b''.join(struct.pack('>H',len(z))+z for z in Z)
def u16s(b): return [b[i]<<8|b[i+1] for i in range(0,len(b),2)]
