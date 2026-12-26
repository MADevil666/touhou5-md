-- MODE = n<niveau> (musique du niveau) ou b<niveau> (boss), PAUSES = nombre : met en pause a des instants varies ; test/pause.py verifie que la musique continue pendant la pause
local D=os.getenv("TESTDIR"); dofile(D.."addr.lua"); local M=os.getenv("MODE"); local NV=tonumber(M:sub(2,2)); local log=io.open(D..M..".txt","w")
local function r(a) return mainmemory.read_u16_be(a) end; local function w(a,v) mainmemory.write_u16_be(a,v) end
local function step(n,b) for i=1,n do joypad.set(b or {},1); emu.frameadvance() end end
local function etat(v,b) for i=1,2400 do if r(A.dbg+14)==v then break end; step(1,i%8<3 and b or {}) end step(8) end
client.unpause(); client.speedmode(6400); etat(0xA100,{Start=true})
if NV==7 then for i=0,3 do mainmemory.write_u8(A.cleared+4+i,1) end; step(3,{Down=true}); step(4) else w(A.optStage,NV-1) end
step(3,{Start=true}); etat(0xA200); step(16); step(3,{Start=true}); for i=1,900 do if r(A.dbg+14)<0xA000 then break end; step(1) end
local function jeu(n,b) for i=1,n do w(A.inv,21); step(1,b) end end
jeu(200); if M:sub(1,1)=="b" then w(A.testJump,2); jeu(40); for i=1,45 do jeu(3,{B=true}); jeu(9) end end
for k=1,tonumber(os.getenv("PAUSES") or "20") do
  jeu(60+k*37%50); step(3,{Start=true}); log:write("P "..emu.framecount().."\n"); step(40); local z=function(a) memory.usememorydomain("Z80 RAM"); return memory.read_u8(a) end; local e=""; for i=0x100,0x10F do e=e..string.format(" %02X",z(i)) end; dbgl=(dbgl or "")..string.format("%d etat %d pc%s\n",k,r(A.dbg+14),e); if k<8 then client.screenshot(D..M.."_p"..k..".png") end; step(tonumber(os.getenv("DUREE") or "45")); log:write("R "..emu.framecount().."\n"); step(3,{Start=true}); jeu(8) end
log:write("F "..emu.framecount().."\n"); log:close(); local g=io.open(D..M.."_z.txt","w"); g:write(dbgl); g:close(); while true do emu.frameadvance() end
