-- garde la trajectoire de ZUN et ne la corrige que la ou le joueur serait touche : essais au hasard depuis un etat sauvegarde, puis retour sur la trajectoire. Resultat : fix<demo>.bin (une touche par image)
local D=os.getenv("TESTDIR"); dofile(D.."addr.lua"); local d=tonumber(os.getenv("CHAR")); local LIM=tonumber(os.getenv("DUREE") or "240"); local log=io.open(D.."fix"..d..".txt","w")
local r,w,u8=mainmemory.read_u16_be,mainmemory.write_u16_be,mainmemory.read_u8; local B=0x3FA000; local N=4996; math.randomseed(7+d)
local function put(i,k) memory.write_u8(B+2*i,1,"MD CART"); memory.write_u8(B+2*i+1,k,"MD CART") end
local function step(b) joypad.set(b or {},1); emu.frameadvance() end
local function idx() return (mainmemory.read_u32_be(A.demoP)-B)//2 end
client.unpause(); client.speedmode(6400); for i=1,2400 do if r(A.dbg+14)==0xA100 then break end; step(i%8<3 and {Start=true} or {}) end
local f=io.open(D.."rec"..d..".bin","rb"); local s=f:read("a"); f:close(); local O={}; for i=0,N-1 do O[i]=s:byte(i+1) end
for i=0,N*2+8 do if memory.read_u8(B+i,"MD CART")~=0 and memory.read_u8(B+i,"MD CART")~=255 then log:write("place occupee\n"); log:close(); client.exit() end end
local P={}; for i=0,N-1 do P[i]=O[i]; put(i,O[i]) end; memory.write_u8(B+2*N,0,"MD CART"); assert(memory.read_u8(B+1+2*3000,"MD CART")==O[3000])
w(A.demoNum,d); while mainmemory.read_u32_be(A.demoP)==0 do step() end; mainmemory.write_u32_be(A.demoP,B); local start=memorysavestate.savecorestate()
local RX,RY={},{}; w(A.triche,1); while r(A.dbg+14)<0xA000 do local i=idx(); if i<0 or i>N then break end; RX[i]=r(A.px); RY[i]=r(A.py); step() end      -- trajectoire voulue, sans mourir
for i=1,N do if not RX[i] then RX[i]=RX[i-1]; RY[i]=RY[i-1] end end; log:write("trajectoire lue "..os.clock().."\n"); log:flush()
memorysavestate.loadcorestate(start); w(A.triche,0)
local SP={[0]=33,37,42,33}; local DG={[0]=23,28,30,23}
local function cl(v,a,b) return v<a and a or v>b and b or v end
local function sim(x,y,fr,k) local h=k&12; local v=k&3; local q=(h~=0 and v~=0) and DG[d] or SP[d]; if k&64~=0 then q=q>>1 end; q=q+fr; local p=q>>4
  if k&4~=0 then x=x-p end; if k&8~=0 then x=x+p end; if k&1~=0 then y=y-p end; if k&2~=0 then y=y+p end; return cl(x,5,219),cl(y,5,205),q&15 end
local function setk(i,k) if i<N and P[i]~=k then P[i]=k; put(i,k) end end
local function plan(segs) local x,y,fr=r(A.px),r(A.py),0; local i=idx()+2; local far=i       -- segments imposes, puis retour vers la trajectoire
  for _,g in ipairs(segs) do for n=1,g[1] do if i<N then local k=(O[i]&32)|g[2]; setk(i,k); x,y,fr=sim(x,y,fr,k); i=i+1 end end end
  for n=1,160 do if i>=N then break end; local dx,dy=RX[i]-x,RY[i]-y; if math.abs(dx)<=2 and math.abs(dy)<=2 then break end
    local k=(O[i]&32)|(dx>2 and 8 or dx<-2 and 4 or 0)|(dy>2 and 2 or dy<-2 and 1 or 0); setk(i,k); x,y,fr=sim(x,y,fr,k); i=i+1 end
  for j=i,math.min(i+400,N-1) do setk(j,O[j]) end end
local function charge(id) memorysavestate.loadcorestate(id); local a=idx(); for i=a,math.min(a+600,N-1) do put(i,P[i]) end end      -- un etat contient aussi l'ancienne liste de touches
local function touche() return r(A.missT)>0 or r(A.dbg+14)>=0xA000 end
local DIR={0,1,2,4,8,5,6,9,10}; local st={{0,start}}; local hits,tries,top=0,0,0
local function vide(n) while #st>n do memorysavestate.removestate(st[#st][2]); st[#st]=nil end end
while true do
  local i=idx(); if i>=N-1 or r(A.dbg+14)>=0xA000 then break end; if os.clock()>LIM then log:write("temps ecoule a "..i.."\n"); break end
  if touche() then hits=hits+1; local T=i; local ok=false; local bi,bseg,bs=T+1; local base={}; for j=0,N-1 do base[j]=P[j] end
    for n=1,90 do tries=tries+1; local R=14+math.random(10+math.min(n*4,170)); local q=#st; while q>1 and st[q][1]>T-R do q=q-1 end
      for j=0,N-1 do P[j]=base[j] end; charge(st[q][2]); local g={}; for c=1,math.random(3) do g[c]={math.random(3,c==1 and 30 or 24),DIR[math.random(9)]|(math.random(2)==1 and 64 or 0)} end
      if math.random(3)==1 then table.insert(g,1,{math.random(1,20),O[math.min(idx()+2,N-1)]&79}) end
      plan(g); local z=T+60; while idx()<z and idx()<N-1 and not touche() do step() end; local e=idx()
      if e>bi then bi=e; bseg={}; for j=0,N-1 do bseg[j]=P[j] end; bs=q end
      if e>=z or e>=N-1 then break end; if n>=40 and bi>T+25 then break end; if os.clock()>LIM then break end end
    if not bseg then log:write("bloque a "..T.."\n"); break end
    for j=0,N-1 do setk(j,bseg[j]) end; vide(bs); charge(st[bs][2]); log:write(string.format("contact %d -> %d (%d essais, %.0f s)\n",T,bi,tries,os.clock())); log:flush()
    local z=bi-1; while idx()<z and not touche() do step(); if idx()-st[#st][1]>=15 then st[#st+1]={idx(),memorysavestate.savecorestate()} end end; step()
  else step(); i=idx(); if i-st[#st][1]>=15 then st[#st+1]={i,memorysavestate.savecorestate()}; if #st>40 then memorysavestate.removestate(st[2][2]); table.remove(st,2) end
      if i+1<N and P[i+1]==O[i+1] and (math.abs(r(A.px)-RX[i])>4 or math.abs(r(A.py)-RY[i])>4) then plan({}) end end end
end
local c=0; f=io.open(D.."fix"..d..".bin","wb"); for i=0,N-1 do f:write(string.char(P[i])); if P[i]~=O[i] then c=c+1 end end; f:close()
log:write(string.format("fin a %d : %d contacts, %d essais, %d touches changees sur %d, %.0f s, score %d\n",idx(),hits,tries,c,N,os.clock(),r(A.score)*65536+r(A.score+2))); log:close(); client.exit()
