import re,os
r=os.path.dirname(os.path.dirname(os.path.abspath(__file__))); d={}
for l in open(r+'/out/symbol.txt'):
    p=l.split(); p=p[:2]+[p[2].split('.')[0]] if len(p)>2 else p
    if len(p)>=3 and p[2] in('dbg','gath','inv','power','stageT','testJump','bo','b2','chr','dream','points','ctx','over','tr','paused','triche','missT','bossPhase','seCount','startStage','stageN','lives','bombs','contN','optStage','optRank','pn','optLives','playperf','saveState','lang','score','cleared','overflow','items','clearT','dropN','lockT','las','lasFz','demoNum','demoP','demoC','px','py','dSeed','optSlow','slowOn','res','circ','decN','decT','spk','spl','hiTop','shield','beamF','ball','rib','tr','booms','shS'): d[p[2]]=int(p[0],16)&(0xFFFFFF if p[2]=='bullet_tab' else 0xFFFF)
open(r+'/test/addr.lua','w').write('A={'+','.join(f'{k}={v}' for k,v in d.items())+'}\n'); print(d)
