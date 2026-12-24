import subprocess,wave,numpy as np,os
from concurrent.futures import ThreadPoolExecutor
HERE=os.path.dirname(os.path.abspath(__file__)); D=HERE+'/../../../extraction/data/'
def load(f):
    w=wave.open(f); return np.frombuffer(w.readframes(w.getnframes()),'<i2').reshape(-1,2).astype(float).mean(1)
def ref(m,secs,mask,tag=''):
    o=f'{HERE}/w/r_{os.path.basename(m)}_{mask:x}_{secs}{tag}.wav'
    if not os.path.exists(o): subprocess.run([HERE+'/ref_fmgen.exe',D+m+'.M2',o,str(secs),str(mask)],cwd=HERE,check=True,capture_output=True)
    return load(o)
def md(v,secs,mask,pg=1.,tag=''):
    o=f'{HERE}/w/m_{os.path.basename(v)}_{mask:x}_{secs}_{pg}{tag}.wav'; r=subprocess.run([HERE+'/vgm.exe',v,o,str(secs),str(mask),str(pg)],cwd=HERE,capture_output=True)
    assert r.returncode==0,(r.returncode,r.stdout); return load(o)
def par(fs): 
    with ThreadPoolExecutor(8) as e: return [f.result() for f in [e.submit(f) for f in fs]]
