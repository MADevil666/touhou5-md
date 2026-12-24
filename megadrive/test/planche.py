"""python test/planche.py sortie.png img1 img2 ... : planche-contact des captures de test/res"""
import sys
from PIL import Image
L=sys.argv[2:]; o=Image.new('RGB',(4*324,((len(L)+3)//4)*228))
for i,n in enumerate(L): o.paste(Image.open(f'test/res/{n}.png').convert('RGB').resize((320,224)),(i%4*324,i//4*228))
o.save(sys.argv[1])
