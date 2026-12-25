-- demos du titre : attend sans rien toucher, puis rejoue la demo CHAR avec le hasard SEED ; compte morts et score. IMG=1 : captures ; STOP=1 : coupe au bouton
local D=os.getenv("TESTDIR"); dofile(D.."addr.lua"); local T=os.getenv("TAG"); local d=tonumber(os.getenv("CHAR")); local seed=os.getenv("SEED"); local IMG=os.getenv("IMG")
local r,w=mainmemory.read_u16_be,mainmemory.write_u16_be; local log=io.open(D..T..".txt","w")
local function step(n,b) for i=1,n do joypad.set(b or {},1); emu.frameadvance() end end
client.unpause(); client.speedmode(6400); for i=1,2400 do if r(A.dbg+14)==0xA100 then break end; step(1,i%8<3 and {Start=true} or {}) end
w(A.demoNum,d); if seed then for i=0,3 do w(A.dSeed+i*2,tonumber(seed)) end end
if os.getenv("LG") then mainmemory.write_u8(A.lang,tonumber(os.getenv("LG"))) end
if os.getenv("SLOW") then mainmemory.write_u8(A.optSlow,1) end
local n=0; while r(A.dbg+14)==0xA100 and n<1500 do step(1); n=n+1 end; log:write("attente "..n.."\n"); while r(A.stageT)==0 or r(A.dbg+14)>=0xA000 do step(1) end
local m,f,l0,fin=0,0,r(A.dbg+10),{}; local sc,t=0,0
while r(A.dbg+14)<0xA000 and f<9000 do step(1); f=f+1; if r(A.res)~=m then m=r(A.res); fin[#fin+1]=r(A.stageT) end; if r(A.stageT)>=t then t=r(A.stageT); sc=r(A.score)*65536+r(A.score+2) end
  if IMG and (f<400 and f%60==0 or f%600==0) then client.screenshot(D..T..string.format("_%04d.png",f)) end
  if os.getenv("STOP") and f==700 then step(3,{Up=true}); if r(A.dbg+14)>=0xA000 then log:write("ERREUR la croix arrete la demo\n") end; step(3,{Start=true}) end end
log:write(string.format("demo %d hasard %s : morts %d (%s) score %d images %d t=%d perdues %d bombes %d\n",d,seed or "-",m,table.concat(fin," "),sc,f,t,(r(A.dbg+10)-l0)%65536,r(A.res+2)))
if IMG then step(200); client.screenshot(D..T.."_retour.png"); log:write(string.format("retour etat %x rang %d\n",r(A.dbg+14),r(A.optRank))) end
if os.getenv("JEU") then local function ap(b) step(3,b); step(6) end; for i=1,600 do if r(A.dbg+14)==0xA100 then break end; step(1) end; step(60); ap({Start=true}); for i=1,900 do if r(A.dbg+14)==0xA200 then break end; step(1) end; step(30); ap({Start=true}); for i=1,900 do if r(A.dbg+14)<0xA000 and r(A.stageT)>0 and r(A.stageT)<60 then break end; step(1) end; step(240); client.screenshot(D..T.."_jeu.png")
  log:write(string.format("partie apres demo : niveau %d perso %d vies %d bombes %d puissance %d rang %d score %d t=%d\n",r(A.stageN)+1,r(A.chr),r(A.lives),mainmemory.read_u8(A.bombs),r(A.power),r(A.optRank),r(A.score+2),r(A.stageT))) end
log:close(); client.exit()
