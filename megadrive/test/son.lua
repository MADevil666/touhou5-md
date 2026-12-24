-- enregistrement audio par la salle de musique : MODE = titre | niveau | sara | niveau2 | ... | generique (le son est ecrit par l'option --dump-type de BizHawk)
local D=os.getenv("TESTDIR"); dofile(D.."addr.lua"); local M=os.getenv("MODE")
local N={"titre","niveau","sara","niveau2","louise","niveau3","alice","niveau4","duo","yuki","mai","niveau5","yumeko","niveau6","shinki","niveau7","exalice","fin0","fin1","fin2","galerie","generique","nom"}
local function step(n,b) if b and b.A then b={B=true} end; for i=1,n do joypad.set(b or {},1); emu.frameadvance() end end
local function etat(v,b) for i=1,2400 do if mainmemory.read_u16_be(A.dbg+14)==v then break end; step(1,i%8<3 and b or {}) end step(8) end
client.unpause(); client.speedmode(6400); etat(0xA100,{Start=true}); for i=1,2 do step(3,{Down=true}); step(4) end; step(3,{A=true}); etat(0xA300); step(30)
local J,K=M:match("^j(%d)_(%d+)$")          -- j1_3 : jeu 1, morceau 3
if J then for i=1,tonumber(J) do step(3,{Right=true}); step(12) end; for i=2,tonumber(K) do step(3,{Down=true}); step(6) end
else for i,n in ipairs(N) do if n==M then break end; step(3,{Down=true}); step(6) end end
step(3,{A=true}); step(20); client.screenshot(D..M.."_salle.png"); for i=1,12000 do step(1) end
