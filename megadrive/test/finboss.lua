-- MODE = f<niveau> : bat le boss, laisse passer dialogue, bonus et sortie vers le niveau suivant (ou la fin) ; note l'etat du son a chaque image ; analyse par test/finboss.py
local D=os.getenv("TESTDIR"); dofile(D.."addr.lua"); local M=os.getenv("MODE"); local NV=tonumber(M:sub(2,2)); local log=io.open(D..M..".txt","w")
local function r(a) return mainmemory.read_u16_be(a) end; local function w(a,v) mainmemory.write_u16_be(a,v) end
local function z(a) memory.usememorydomain("Z80 RAM"); return memory.read_u8(a) end
local tk=io.open(D..M.."_tic.txt","w"); local ol; local suit=false; local old=""
local function step(n,b) for i=1,n do joypad.set(b or {},1); emu.frameadvance(); if suit then local el=z(0x165)+z(0x166)*256; if emu.framecount()%30==0 then tk:write(string.format("%d avance %d attente %d manques %d statut %02X\n",emu.framecount(),el-(ol or 0),z(0x164),z(0x168),z(0x102))); ol=el end; local e=string.format("etat %04X fin %d niveau %d statut %02X att %02X/%02X",r(A.dbg+14),r(A.over),r(A.stageN)+1,z(0x102),z(0x10C),z(0x16B)); e=e:gsub(" ","_"); if e~=old then old=e; log:write(e.." "..emu.framecount().."\n") end end end end
local function etat(v,b) for i=1,2400 do if r(A.dbg+14)==v then break end; step(1,i%8<3 and b or {}) end step(8) end
client.unpause(); client.speedmode(6400); etat(0xA100,{Start=true})
if NV==7 then for i=0,3 do mainmemory.write_u8(A.cleared+4+i,1) end; step(3,{Down=true}); step(4) else w(A.optStage,NV-1) end
step(3,{Start=true}); etat(0xA200); step(16); step(3,{Start=true}); for i=1,900 do if r(A.dbg+14)<0xA000 then break end; step(1) end
local function jeu(n,b) for i=1,n do w(A.inv,21); step(1,b) end end
jeu(60); w(A.testJump,2); jeu(40); suit=true
for i=1,2200 do w(A.power,128); if r(A.over)>=2 then break end; if i%6==0 and r(A.bo+4)>40 and r(A.bo+4)<20000 then w(A.bo+4,math.max(r(A.bo+8)+4,20)) end; jeu(3,{B=i%2==0}) end
for i=1,40 do jeu(24,{}); jeu(3,{B=true}) end
log:write("F "..emu.framecount().."\n"); log:close(); tk:close(); while true do emu.frameadvance() end
