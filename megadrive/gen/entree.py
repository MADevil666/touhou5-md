# Motifs d'entree des boss (ST00.BB a ST05.BB : 16 etapes de 32x32 cases de 16 pixels, un bit par case) -> src/entree_data.h
# Le terrain fait 24x23 cases de 16 pixels, affichees sur 28 colonnes de 8 : colonnes etirees ici, rangees dans entree.h
import os
ROOT=os.path.dirname(os.path.dirname(os.path.abspath(__file__))); D=ROOT+'/../extraction/data/D2/'
v=[]
for n in range(6):
    b=open(D+'ST%02d.BB'%n,'rb').read(); assert len(b)==2048
    for c in range(16):
        for r in range(23):
            w=int.from_bytes(b[c*128+r*4:c*128+r*4+4],'big'); v.append(sum(1<<(31-x) for x in range(28) if w>>(31-(2*x+1)*24//56)&1))
with open(ROOT+'/src/entree_data.h','w') as f:
    f.write('// GENERE par gen/entree.py\nstatic const u32 entree_mask[6 * 16 * 23] = {\n'+''.join('  '+','.join('0x%08X'%q for q in v[i:i+8])+',\n' for i in range(0,len(v),8))+'};\n')
print('motifs d\'entree :',len(v)*4,'octets')
