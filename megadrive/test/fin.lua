-- MODE = g0 (bonne fin, lue normalement) g1 (lue en maintenant B) ; enregistre le son, note l'avancement ; analyse : test/fin.py
local D=os.getenv("TESTDIR"); dofile(D.."addr.lua"); local M=os.getenv("MODE"); local log=io.open(D..M..".txt","w")
local function r(a) return mainmemory.read_u16_be(a) end; local function w(a,v) mainmemory.write_u16_be(a,v) end
local function z(a) memory.usememorydomain("Z80 RAM"); return memory.read_u8(a) end
local old=""; local function step(n,b) for i=1,n do joypad.set(b or {},1); emu.frameadvance(); local e=string.format("e%04X_%d_st%02X_fm%02X",r(A.dbg+14),0,z(0x102)&0x10,z(0x138)); if e~=old then old=e; log:write(emu.framecount().." "..e.." ligne "..r(A.dbg+12).."\n"); log:flush() end end end
local function etat(v,b) for i=1,2400 do if r(A.dbg+14)==v then break end; step(1,i%8<3 and b or {}) end step(8) end
client.unpause(); client.speedmode(6400); etat(0xA100,{Start=true}); step(3,{Start=true}); etat(0xA200); step(16); w(A.testJump,3); step(3,{Start=true})
local o,s=-1,0; for i=1,30000 do step(1,M=="g1" and {A=true} or {}); local v=r(A.dbg+12); if v==o then s=s+1 else o=v; s=0 end; if s==50 and v>0 and M=="g0" and r(A.dbg+14)<0xD000 then step(2,{B=true}); step(1); s=0 end end
