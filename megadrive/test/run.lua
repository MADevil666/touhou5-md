-- Test BizHawk. MODE = niveau | mid | sara (= boss) | reel | bombe, suivi de 2 a 6 pour ce niveau ; CHAR = personnage. Un processus par scenario.
local D=os.getenv("TESTDIR"); local M=os.getenv("MODE"); local CH=tonumber(os.getenv("CHAR") or "0"); local TAG=M..CH; local NV=tonumber(M:match("[2-7]$")) or 1; M=M:gsub("[2-7]$",""); local N2=NV==2; local N3=NV==3; local N4=NV==4; local N5=NV==5; local N6=NV==6   -- suffixe : niveau
dofile(D.."addr.lua"); local log=io.open(D..TAG..".txt","w")
local function r(a) return mainmemory.read_u16_be(a) end
local function w(a,v) mainmemory.write_u16_be(a,v) end
local mx,sum,cnt,mt,ms,l0
local H,HS=nil,{50,42,36,30,24}; if os.getenv("HISTO") then H={0,0,0,0,0} end      -- HISTO=1 : part des images avec au moins 50, 42... boulettes (Slow Mode)
local function reset() if H then H={0,0,0,0,0} end; mx,sum,cnt,mt,ms=0,0,0,0,0; l0=r(A.dbg+10) end
local function step(n,b) if b then local c={}; for k,v in pairs(b) do c[k=='A' and 'B' or k=='B' and 'A' or k]=v end; b=c end      -- dans ce fichier A = tir et valider, B = lent : sur la manette, l'inverse
  for i=1,n do joypad.set(b or {},1); emu.frameadvance()
  if mx then local c=r(A.dbg); mx=math.max(mx,c); sum=sum+c; cnt=cnt+1; mt=math.max(mt,r(A.dbg+2)); if H then for q=1,5 do if r(A.dbg+2)>=HS[q] then H[q]=H[q]+1 end end end; ms=math.max(ms,r(A.dbg+4)) end end end
local function rep(tag) log:write(string.format("%-14s cpu moy %5.1f max %3d | balles %3d | sprites %2d | perdues %3d/%d | t=%d phase=%x pv=%d puis=%d reve=%d pts=%d\n",tag,sum/cnt,mx,mt,ms,(r(A.dbg+10)-l0)%65536,cnt,r(A.stageT),r(A.dbg+14),r(A.dbg+12),r(A.power),r(A.dream),r(A.points))); if H then local t={}; for q=1,5 do t[q]=string.format("%d+ %.0f%%",HS[q],100*H[q]/cnt) end; log:write("   boulettes "..table.concat(t," | ").."\n") end; log:flush(); reset() end
local function shot(n) client.screenshot(D..TAG.."_"..n..".png") end
local function sons() local t={}; for i=1,15 do t[#t+1]=i..":"..r(A.seCount+2*i) end; log:write("bruitages "..table.concat(t," ").."\n") end
local function etat(v,b) for i=1,2400 do if r(A.dbg+14)==v then step(6); return end; step(1,i%8<3 and b or {}) end; error(string.format("etat %x jamais atteint",v)) end
local function appui(b) step(3,b); step(4) end
local function perso(c) etat(0xA200); step(16); if c%2==1 then appui({Right=true}) end; if c>=2 then appui({Down=true}) end end
local function pret() for i=1,600 do if r(A.dbg+14)<0xA000 then break end; step(1) end; step(20) end
local function rejoue() etat(0xA100); appui({Start=true}); perso(CH); shot("choix2"); appui({Start=true}); pret() end   -- le curseur du menu est deja sur Start (ou Extra Start)
local ok,err=pcall(function()
  client.unpause(); client.speedmode(6400); 
  if M=="logo" then                  -- logo ZUN Soft : une capture toutes les 8 images, puis passage au bouton (CHAR=1)
    for i=1,400 do if r(A.dbg+14)==0xA000 then break end; step(1) end; reset(); for i=1,48 do step(8); shot(string.format("l%02d",i)); if CH==1 and i==20 then step(3,{Start=true}) end; if r(A.dbg+14)~=0xA000 then log:write("fin du logo "..i.."\n"); break end end
    rep("logo"); etat(0xA100); shot("titre"); log:close(); client.exit(); return end
  if M=="menu" then                -- intro et tous les ecrans du menu
    for i=1,24 do step(15); if i%2==0 then shot(string.format("intro%02d",i)) end end; for i=1,14 do step(8); shot(string.format("titre%02d",i)) end; for i=15,84 do step(2); shot(string.format("titre%02d",i)) end
    etat(0xA100); step(40); shot("menu"); for i=1,3 do appui({Down=true}) end; shot("menu5"); appui({Start=true}); step(20); shot("options"); appui({Right=true}); appui({Right=true}); step(5); shot("lunatic"); appui({Down=true}); appui({Right=true}); for i=1,4 do appui({Down=true}) end; appui({Right=true}); step(5); shot("options2")
    appui({B=true}); appui({Up=true}); appui({A=true}); etat(0xA300); step(60); shot("musique"); for i=1,3 do appui({Down=true}) end; appui({A=true}); step(60); shot("musique2"); appui({B=true}); etat(0xA100); appui({Up=true}); appui({A=true}); step(200); shot("records"); for i=1,4 do appui({Right=true}); step(60); shot("records"..i) end; appui({Start=true}); etat(0xA100)
    appui({Up=true}); appui({A=true}); etat(0xA200); step(16); for c=0,3 do step(8); shot("perso"..c); appui(c%2==0 and {Right=true} or {Down=true}) end; appui({B=true}); etat(0xA100); shot("retour"); appui({A=true}); etat(0xA200); step(20); appui({A=true}); step(60); shot("jeu")
    log:write(string.format("niveau %d vies %d\n",r(A.stageN)+1,r(A.lives))); log:close(); client.exit(); return end
  if M=="retour" then                -- retour des records au titre (CHAR 0 : C, 1 : A lent, 2 : Start), une capture par image
    etat(0xA100,{Start=true}); step(40); appui({Down=true}); appui({A=true}); step(200); shot("table"); local b=({[0]="C",[1]="B",[2]="Start"})[CH]
    for i=1,110 do step(1,i<4 and {[b]=true} or {}); shot(string.format("%03d",i)); log:write(string.format("%d etat %x\n",i,r(A.dbg+14))) end; log:close(); client.exit(); return end
  if M=="passage" then               -- CHAR 0 : du choix du personnage au jeu, 1 : du titre a la demo ; une capture par image
    etat(0xA100,{Start=true}); if CH==0 then appui({A=true}); etat(0xA200); step(30); step(3,{A=true}) else step(560); for i=1,300 do if r(A.dbg+14)~=0xA100 then break end; step(1) end end
    for i=1,110 do step(1); shot(string.format("%03d",i)) end; log:write("ok\n"); log:close(); client.exit(); return end
  if M=="lis" then etat(0xA100,{Start=true}); step(40); shot("menu"); if os.getenv("LG") then mainmemory.write_u8(A.lang,tonumber(os.getenv("LG"))) end
    for i=1,2 do appui({Down=true}) end; shot("menu3"); appui({Down=true}); appui({Start=true}); step(20); shot("options"); for i=1,5 do appui({Down=true}) end; appui({Right=true}); step(5); shot("options2"); appui({B=true}); step(4); for i=1,3 do appui({Up=true}) end; appui({A=true}); etat(0xA200); step(20)
    for c=0,3 do step(8); shot("perso"..c); appui(c%2==0 and {Right=true} or {Down=true}) end; log:write("ok\n"); log:close(); client.exit(); return end
  if M=="lent" then                  -- option Turbo / Slow Mode dans les cinq langues, puis Reset
    etat(0xA100,{Start=true}); step(8); for i=1,3 do appui({Down=true}) end; appui({Start=true}); step(20); for i=1,5 do appui({Down=true}) end; step(4); shot("turbo"); appui({Right=true}); step(4); shot("slow0"); log:write("slow "..mainmemory.read_u8(A.optSlow).."\n")
    for l=1,4 do appui({Down=true}); appui({Down=true}); appui({Right=true}); step(30); appui({Up=true}); step(8); appui({Up=true}); step(12); shot("slow"..l) ; appui({A=true}); step(4); shot("turbo"..l); appui({A=true}); step(4) end
    log:write("slow "..mainmemory.read_u8(A.optSlow).."\n"); for i=1,3 do appui({Down=true}); step(8) end; appui({A=true}); step(4); log:write("apres reset "..mainmemory.read_u8(A.optSlow).."\n"); shot("reset"); log:close(); client.exit(); return end
  if M=="jukebox" then               -- salle de musique : liste des cinq jeux
    etat(0xA100,{Start=true}); step(8); for i=1,2 do appui({Down=true}) end; appui({Start=true}); etat(0xA300); step(200); for j=5,1,-1 do appui({A=true}); step(400); shot("j"..j); appui({Left=true}); step(40) end; log:close(); client.exit(); return end
  if M=="langue" then                -- option Language : les cinq langues, puis salle de musique en japonais
    etat(0xA100,{Start=true}); step(8); for i=1,3 do appui({Down=true}) end; appui({Start=true}); step(20); for i=1,3 do appui({Up=true}) end; step(4); shot("l0")
    for i=1,4 do appui({Right=true}); step(20); shot("l"..i); for k=1,3 do appui({Down=true}); step(4); shot("l"..i.."_"..k) end; for k=1,3 do appui({Up=true}) end end
    appui({B=true}); step(10); shot("menu"); appui({Up=true}); appui({A=true}); etat(0xA300); step(60); shot("musique"); log:close(); client.exit(); return end
  etat(0xA100,{Start=true}); step(8)
  if os.getenv("LG") and os.getenv("LG")~="" then mainmemory.write_u8(A.lang,tonumber(os.getenv("LG"))) end
  if M=="salle" then                 -- salle de musique : CHAR = nombre d'appuis a gauche (jeu) ; cadence des polygones, clavier synchronise, defilement, retour au titre puis partie
    for i=1,2 do appui({Down=true}) end; appui({Start=true}); etat(0xA300); step(90); for i=1,CH do appui({Left=true}); step(25) end; step(60); shot("a")
    local function mes(t) local f0,e0,m=r(A.dbg+6),r(A.dbg+2),0; for i=1,300 do step(1); m=math.max(m,math.abs(r(A.dbg+2)-r(A.dbg))); if os.getenv('PROF') and i%23==0 then log:write(string.format('   %d %d %d %d\n',r(A.dbg),r(A.dbg+2),r(A.dbg+8),r(A.dbg+10))) end end; log:write(string.format("%s : %d ciels en 300 images, ticks lus %d, joues %d, retard max %d | %d %d\n",t,r(A.dbg+6)-f0,r(A.dbg),r(A.dbg+2),m,r(A.dbg+8),r(A.dbg+10))) end
    mes("debut"); shot("b"); for i=1,3 do appui({Down=true}); step(4) end; appui({A=true}); step(40); shot("c"); mes("morceau 4"); shot("d"); step(100,{Down=true}); shot("bas"); if os.getenv("DEFIL") then for i=1,8 do step(1,{Down=true}); shot("z"..i) end end; step(20); appui({A=true}); step(60); shot("e")
    for i=1,(tonumber(os.getenv("TOUS") or "0")) do appui({Up=true}); step(3); appui({A=true}); step(45); shot(string.format("m%02d",i)); if i%6==0 then mes("m"..i) end end; if os.getenv("SUITE") then for i=1,12 do step(7); shot("s"..i) end end
    appui({B=true}); etat(0xA100); step(40); shot("titre"); for i=1,2 do appui({Up=true}); step(4) end; appui({A=true}); etat(0xA200); step(20); appui({A=true}); step(200); shot("jeu"); log:write("ok\n"); log:close(); client.exit(); return end
  if M=="verrou" then local s=""     -- sauvegarde de SRC (essai precedent) : Extra ouvert ou non, portraits verrouilles, choix refuse
    for i=0,19 do s=s..mainmemory.read_u8(A.cleared+i)..(i%4==3 and " " or "") end; step(20); shot("menu"); appui({Down=true}); step(8); shot("bas"); appui({A=true}); step(150); shot("choix")
    log:write(string.format("finis E/N/H/L/X %s etat %04X niveau %d perso %d\n",s,r(A.dbg+14),r(A.startStage),r(A.chr)))
    if r(A.dbg+14)==0xA200 then for i=1,4 do appui(i%2==1 and {Right=true} or {Down=true}); step(8); local c=r(A.chr); if c~=CH then appui({A=true}); step(20); log:write(string.format("verrouille %d : etat %04X\n",c,r(A.dbg+14))) end end; shot("fin"); for i=1,4 do if r(A.chr)==CH then break end; appui(i%2==1 and {Right=true} or {Down=true}); step(8) end; shot("ouvert"); appui({A=true}); step(500); shot("jeu"); log:write(string.format("choisi %d : etat %04X niveau %d\n",r(A.chr),r(A.dbg+14),r(A.stageN)+1)) end
    log:close(); client.exit(); return end
  if M=="fini" then                  -- marque Cleared!! : les quatre personnages finis en Normal, puis meme ecran en Hard (aucune marque attendue)
    for i=0,3 do mainmemory.write_u8(A.cleared+4+i,1) end; appui({Start=true}); etat(0xA200); step(20); for k=0,3 do shot("n"..r(A.chr)); appui(k%2==0 and {Right=true} or {Down=true}); step(8) end
    appui({B=true}); etat(0xA100); step(8); w(A.optRank,2); appui({Start=true}); etat(0xA200); step(20); shot("hard"); appui({B=true}); etat(0xA100); step(8); w(A.optRank,1); for i=0,1 do mainmemory.write_u8(A.cleared+16+i,1) end; appui({Down=true}); appui({Start=true}); etat(0xA200); step(20); shot("extra"); log:write("ok\n"); log:close(); client.exit(); return end
  if M=="relangue" then log:write("langue relue "..mainmemory.read_u8(A.lang).."\n"); step(60); shot("menu"); log:close(); client.exit(); return end
  if M=="oeil" then                  -- image de chargement : du choix du personnage au debut du niveau
    w(A.optStage,NV-1); appui({Start=true}); perso(CH); step(3,{Start=true}); for i=1,600 do if r(A.dbg+14)<0xA000 then break end; step(1) end; for i=1,24 do step(5); shot(string.format("%02d",i)) end; log:write("ok\n"); log:close(); client.exit(); return end
  if M=="titres" then end
  if M=="relire" then log:write("sauvegarde "..r(A.saveState).."\n"); appui({Down=true}); appui({A=true}); step(200); shot("table"); log:close(); client.exit(); return end
  if NV==7 then for i=0,3 do mainmemory.write_u8(A.cleared+4+i,1) end; appui({Down=true}) else w(A.optStage,NV-1); if os.getenv("RANG") then w(A.optRank,tonumber(os.getenv("RANG"))) end end; appui({Start=true}); perso(CH); shot("choix"); if os.getenv("LENT") then mainmemory.write_u8(A.optSlow,1) end; if M=="fin" or M=="mal" or M=="generique" or M=="galerie" then w(A.testJump,M=="mal" and 4 or 3) end; step(3,{Start=true}); pret(); reset()
  local f=0
  local function play(n,noinv,extra) for i=1,n do f=f+1; if not noinv then w(A.inv,21) end
    local b={A=true,Left=(f%200<45),Right=(f%200>=100 and f%200<145)}; if extra then for k,v in pairs(extra) do b[k]=v end end; step(1,b) end end
  local function suite(tir)                    -- apres un boss : dialogue, bonus, sortie (au tir si tir), puis titres du niveau suivant
    local n0=r(A.stageN); if os.getenv("SURPLUS") then w(A.power,128); w(A.overflow,tonumber(os.getenv("SURPLUS"))) end; for k=1,60 do play(20,false,{A=false,B=true}); if k%4==0 then shot("b"..string.format("%02d",k//4)) end; if r(A.stageN)~=n0 or r(A.dbg+14)>=0xA000 then break end
      if tir and r(A.over)==3 then play(100,false,{A=false}); shot("fin"); rep("fin"); step(3,{A=true}); for i=1,200 do step(1); if r(A.stageN)~=n0 then log:write("sortie au tir en "..i.." images\n"); break end end; break end end
    if r(A.stageN)~=n0 then for i=1,4 do step(45); shot("titre"..i) end; play(300); shot("suite"); rep("suite"); log:write("niveau en cours "..(r(A.stageN)+1).." surplus de puissance "..r(A.overflow).."\n") end end
  local function passe()          -- table des records apres une partie : valide sans nom et revient au titre
    for i=1,900 do if r(A.dbg+14)>=0xF000 and r(A.dbg+14)<0xF100 then break end; step(1) end
    log:write(string.format("records : place %d\n",r(A.dbg+14)%256+1)); step(60); shot("records"); step(3,{Start=true}); for i=1,2400 do if r(A.dbg+14)==0xA100 then break end; step(1,i%90<3 and {Start=true} or {}) end; step(8) end
  local function touche(b,n) for i=1,n or 1 do step(2,b); step(3) end end
  local gn=0
  local function perdu()             -- game over : l'annonce attend une touche avant le menu ; GO=1 : une capture toutes les 4 images
    if os.getenv("GO") and gn==0 and r(A.dbg+14)==0xBE00 then for i=1,38 do shot(string.format("go%02d",i)); step(4) end; gn=1 end
    if r(A.dbg+14)==0xBE01 then step(12); step(3,{A=true}) end end
  local function meurt(i,choix)      -- vraie mort a la derniere vie, puis menu de continue
    w(A.lives,0); for k=1,3500 do if r(A.dbg+14)>=0xC000 then break end; perdu(); w(A.inv,0); step(1) end
    if r(A.dbg+14)<0xC000 then shot("bloque"); log:write(string.format("pas de mort %x ovN %d\n",r(A.dbg+14),A.ovN and r(A.ovN) or -1)); log:close(); client.exit(); return end
    step(20); shot("menu"..i); step(3,{Down=true}); step(4); shot("non"..i); step(3,{Down=true}); step(30)
    if choix=="non" then step(3,{Down=true}); step(4) end; step(3,{A=true}); step(4); for k=1,400 do if r(A.dbg+14)<0xBE00 then break end; step(1) end
    log:write(string.format("mort %d : continues %d vies %d puissance %d\n",i,r(A.contN),r(A.lives),r(A.power))); step(16); shot("reprise"..i); play(100); shot("apres"..i); rep("apres "..i) end
  if M=="record" then             -- partie perdue, saisie de "MD5" + coeur, puis consultation ; MODE=relire : meme pile, autre lancement
    step(300); play(900); for i=1,NV>1 and 1 or 2 do w(A.lives,0); if A.score and (i==2 or NV>1) then w(A.score,9); w(A.score+2,0) end;   -- 589824 : assez pour entrer dans la table
      for k=1,3500 do if r(A.dbg+14)>=0xC000 then break end; perdu(); w(A.inv,0); step(1,{A=true}) end
      if i==1 and NV==1 then step(60); step(3,{A=true}); step(4); play(1500) else step(60); if NV==1 then step(3,{Down=true}); step(4) end; step(3,{A=true}) end end
    for i=1,900 do if r(A.dbg+14)>=0xF000 then break end; step(1) end; step(60); shot("vide"); log:write(string.format("place %d sauvegarde %d\n",r(A.dbg+14)%256+1,r(A.saveState)))
    touche({Right=true},12); touche({A=true}); step(12); shot("boule"); step(60); shot("lettre"); touche({Left=true},9); touche({A=true}); touche({Down=true},2); touche({Right=true},2); touche({A=true}); touche({A=true}); step(100); touche({B=true}); touche({Up=true}); touche({Right=true},6); touche({A=true}); step(120); shot("nom"); step(3,{Start=true})
    for i=1,1500 do step(1); if r(A.dbg+14)==0xE002 then break end end; step(60); shot("bilan"); etat(0xA100,{Start=true}); shot("titre2"); appui({Down=true}); appui({A=true}); step(200); shot("table"); step(3,{Right=true}); step(100); shot("table2"); step(3,{Start=true}); etat(0xA100); shot("titre3")
  elseif M=="continue" then
    if NV>1 then play(20); w(A.testJump,2); step(40); for i=1,50 do step(12,{B=true}) end end
    for i=1,3 do meurt(i) end
    if os.getenv("TITRE") then play(20); w(A.testJump,2); step(40); for i=1,50 do step(12,{B=true}); if i%3==0 then shot("titre"..i//3) end end; log:close(); client.exit(); return end      -- titre du boss apres un continue
    w(A.lives,0); for k=1,3500 do if r(A.dbg+14)>=0xC000 then break end; perdu(); w(A.inv,0); step(1) end; step(60); shot("perdu"); step(3,{Start=true}); passe(); shot("titre2"); rejoue(); play(300); rep("nouvelle "..r(A.contN)); shot("nouvelle")
  elseif M=="ciel" then               -- niveau 2 : bombe a l'image PHASE de l'ouverture du ciel (256 a 330), captures pendant et apres
    local T0=tonumber(os.getenv("PHASE") or "270"); for i=1,900 do if r(A.stageT)>=T0 then break end; play(1) end; w(A.bombs,3); reset(); play(2,false,{C=true}); local f0=2
    for _,f in ipairs{10,30,50,80,120,180,230,300} do play(f-f0); f0=f; shot(string.format("f%03d",f)) end; log:write("bombe a "..T0.." restantes "..r(A.bombs).."\n"); rep("ciel"); play(500); shot("f800"); rep("apres")
  elseif M=="perdu" then              -- partie perdue : continue refuse, records, bilan, titre, puis nouvelle partie (perdu7 : Extra, sans continue)
    if os.getenv("BOSS") then play(20); w(A.testJump,2); step(40); for i=1,50 do step(12,{B=true}) end end
    play(1500); if os.getenv("BOMBES") then w(A.res+2,9); if os.getenv("BOMBES")=="2" then w(A.res+12,400) end end; w(A.lives,0); for k=1,3500 do if r(A.dbg+14)>=0xC000 then break end; perdu(); w(A.inv,0); step(1) end; step(60)
    if NV~=7 then step(3,{Down=true}); step(4) end; shot("choix"); log:write(string.format("morts %d bombes %d niveau %d points %d\n",r(A.res),r(A.res+2),r(A.stageN),r(A.res+12))); step(3,{A=true})
    for i=1,900 do if r(A.dbg+14)>=0xF000 then break end; step(1) end; step(60); shot("records"); step(3,{Start=true})
    local n=0; for i=1,1500 do if r(A.dbg+14)==0xE002 then n=i; break end; step(1) end; log:write("bilan apres "..n.." images\n"); step(120); shot("bilan"); step(3,{Start=true})
    for i=1,900 do if r(A.dbg+14)==0xA100 then break end; step(1) end; step(30); shot("titre"); rejoue(); play(300); shot("rejeu"); rep("rejeu")
  elseif M=="refus" then w(A.testJump,2); step(60); for i=1,30 do step(12,{B=true}) end; w(A.lives,0); meurt(1,"non"); passe(); shot("titre2")
  elseif M=="fin" or M=="mal" or M=="generique" then local vu,k,pg=-1,0,0      -- testJump=3 avant START (voir plus bas) ; une image par page
    if os.getenv("FONDU") then for i=1,48 do step(4); shot(string.format("i%02d",i)) end; step(60); for k=1,3 do step(40); shot("k"..k.."_00"); step(1,{B=true}); for i=1,14 do step(1); shot(string.format("k%d_%02d",k,i)) end end; for i=1,4 do step(8); shot("t"..i) end; log:write("ok\n"); log:close(); client.exit(); return end      -- blanc du debut, trois changements de page, touche Retour
    if M~="generique" then local old,same=-1,0
      for i=1,30000 do step(1); local v=r(A.dbg+12); if v==old then same=same+1 else old=v; same=0; nq=(nq or 0)+1; shot(string.format("q%03d",nq)) end
        if r(A.dbg+14)>=0xD000 then break end
        if same==45 and v>0 then pg=pg+1; shot(string.format("p%03d",pg)); step(2,{A=true}); step(1); old=-1; same=0 end end
      rep("scenes "..pg)
      if os.getenv("LENT") or os.getenv("STATS") then for k,v in ipairs({4,3,400,340,500,400,200,150,1,0}) do w(A.res+(k-1)*2,v) end end      -- statistiques vraisemblables : bilan chiffre au lieu de "indefini"
    else for i=1,30000 do step(1,{B=true}); if r(A.dbg+14)>=0xE000 then break end end end
    if NV==7 then for i=1,24000 do step(1,{B=true}); if r(A.dbg+14)>=0xE000 then break end end; for i=1,900 do if r(A.dbg+14)==0xE002 then break end; step(1) end; step(20); shot("bilan"); step(3,{Start=true}); passe(); shot("retour"); rejoue(); reset(); play(400); shot("rejeu"); rep("rejeu"); log:close(); client.exit(); return end; reset(); step(2); local t=r(A.dbg+8)
    if os.getenv("ORBE") then local n=0; for i=1,3700 do step(1); local g=r(A.dbg+8); if g%8==0 and ((g>=704 and g<=776) or (g>=960 and g<=1000) or (g>=3190 and g<=3420 and g%16==0)) then n=n+1; shot(string.format("o%02d",n)) end end; log:close(); client.exit(); return end      -- naissance de l'orbe, virage de la camera, eclatement
    if M=="generique" then for i=1,22 do step(300); shot(string.format("g%02d",i)); if i%4==0 then rep("generique "..i) end end
    else step(30); step(3,{Start=true}); step(120) end
    step(200); shot("bilan"); step(3,{Start=true}); step(60); shot("scores"); step(3,{Start=true}); passe(); shot("retour"); rejoue(); play(400); shot("rejeu"); rep("rejeu")
  elseif M=="bombe" or M=="bombeboss" then                                    -- trois bombes ; bombeboss : pendant le boss du niveau
    if M=="bombeboss" then play(20); w(A.testJump,2); step(40,{}); for i=1,60 do if r(A.dbg+14)>>8>1 and i>3 and r(A.bo+10)>0 then break end; play(20,false,{A=false,B=true}) end; play(200); shot("avant") end
    play(60); w(A.bombs,3); reset(); play(2,false,{C=true}); local f0=2; for _,f in ipairs{8,16,24,30,36,44,60,76,90,110,140,170,200,230} do play(f-f0); f0=f; shot(string.format("f%03d",f)) end; rep("bombe 1")
    for k=1,2 do play(60); play(2,false,{C=true}); play(230) end; play(100,true); shot("apres"); rep("bombes")
  elseif M=="regles" then             -- regles de TH05 : jauge de reve (mort, bombe) dans le niveau puis contre le boss, objets gardes a l'arrivee du boss, points des tirs pendant une bombe
    local function objets() local n=0; for i=0,39 do if mainmemory.read_u8(A.items+i*10+9)~=0 then n=n+1 end end; return n end
    local function sc() return r(A.score)*65536+r(A.score+2) end
    local function mesure(tag)
      play(150); w(A.lives,2); w(A.dream,100); w(A.missT,34); step(1); local d0=r(A.dream); for i=1,45 do if r(A.missT)==0 then break end; w(A.inv,21); step(1) end; log:write(string.format("%s mort : reve %d -> %d\n",tag,d0,r(A.dream)))
      play(150); w(A.bombs,3); w(A.dream,100); play(2,true,{A=false,C=true}); play(4,true,{A=false}); local s0,n0=sc(),r(A.dbg+2); play(120,true,{A=false}); log:write(string.format("%s bombe : reve 100 -> %d, points %d, effacement %d, balles %d\n",tag,r(A.dream),sc()-s0,r(A.clearT),n0)); play(150) end
    log:write("tirage "..mainmemory.read_u8(A.dropN).."\n"); play(900); mesure("niveau")
    for i=1,600 do if objets()>=3 then break end; play(1) end; shot("avant"); local o=objets(); w(A.testJump,2); for i=1,30 do step(1); if r(A.dbg+14)>>8>1 or r(A.bo+10)>0x200 then break end end; log:write(string.format("objets avant %d, a l'arrivee du boss %d\n",o,objets())); step(20); shot("dialogue")
    for i=1,90 do local K=r(A.dbg+14)>>8; if K>1 and i>3 and r(A.bo+10)>0 and r(A.bossPhase)>0 then break end; play(8,false,{A=false,B=true}); if i==40 then shot("arrivee") end end; shot("combat"); w(A.bo+4,30000); play(100); w(A.bo+4,30000)
    log:write(string.format("phase du boss %d\n",r(A.bossPhase))); mesure("boss"); rep("regles")
  elseif M=="fige" then              -- duo (fige4) : la serie change pendant le laser de Mai, qui doit rester fige puis disparaitre a la fin du duo
    play(20); w(A.testJump,2); step(40,{}); for i=1,90 do if r(A.dbg+14)>>8==7 and i>3 and r(A.bo+10)>0 then break end; play(20,false,{A=false,B=true}) end
    local function pv(v) w(A.bo+4,v); w(A.b2+4,v) end; local n=0; local L=function(t) log:write(string.format("%s : laser %d fige %d phase %d\n",t,mainmemory.read_u8(A.las),mainmemory.read_u8(A.lasFz),r(A.bossPhase))) end
    for i=1,6000 do pv(2700); play(1); if mainmemory.read_u8(A.las)==1 then n=n+1; if n>50 then break end end end
    L("laser ouvert"); shot("avant"); pv(1100); play(4); L("serie 14"); for i=1,4 do pv(1100); play(40); shot("fige"..i); L("apres "..i) end
    w(A.bo+4,0); play(10); L("fin du duo"); shot("fin"); rep("fige")
  elseif M=="ouverture" then for i=1,34 do play(10); if i>=24 then shot(string.format("%03d",i*10)) end end; rep("ouverture")
  elseif M=="anneau" then              -- tirs a concentration des ennemis : etat des huit anneaux, captures du premier groupe
    local function g() local t,n={},0; for i=0,7 do local v=mainmemory.read_u8(A.gath+i*24); t[#t+1]=v; if v>0 and v<33 then n=n+1 end end; return table.concat(t," "),n end
    local best,seen,k=0,0,0; for i=1,5200 do play(1); local t,n=g(); if n>best then best=n end
      if n>0 and k<26 then k=k+1; if k%3==1 or k>18 then log:write(string.format("t=%d anneaux %s | boulettes %d | sprites %d\n",r(A.stageT),t,r(A.dbg+2),r(A.dbg+4))); shot(string.format("a%02d",k)) end end
      if r(A.stageT)>1700 and n>=4 and i%7==0 and seen<12 then seen=seen+1; log:write(string.format("t=%d anneaux %s | boulettes %d | sprites %d\n",r(A.stageT),t,r(A.dbg+2),r(A.dbg+4))); shot("b"..seen) end end
    log:write("anneaux en meme temps au plus : "..best.."\n")
  elseif M=="niveau" then for i=1,(N2 and 14 or N3 and 19 or N4 and 24 or N5 and 18 or N6 and 7 or NV==7 and 24 or 17) do play(500); rep("t "..i*500); shot(string.format("%05d",i*500)) end; play(300); shot("dialogue"); rep("dialogue")
  elseif M=="mid" then w(A.power,72); play(20); w(A.testJump,1); play(300); rep("mid debut"); for i=1,(NV>1 and 14 or 6) do play(150); rep("mid "..i); shot(i) end
  elseif M=="effet" then               -- mini-boss : boulettes dissoutes par une bombe, puis gerbe d'etincelles a sa fin
    w(A.testJump,1); play(20); for i=1,400 do if r(A.dbg+14)&255==1 then break end; play(1) end; play(260); w(A.bombs,3); w(A.bo+4,900); play(1,false,{C=true})
    local n=0; for i=1,24 do if r(A.decN)>0 and i%4==2 then n=n+1; shot("d"..n); log:write(string.format("dissolution %d : %d boulettes, reste %d\n",n,r(A.decN),r(A.decT))) end; play(1) end
    play(240); w(A.bo+4,1); for i=1,400 do if r(A.dbg+14)&255~=1 or r(A.bo+10)==0 or r(A.bo+4)>60000 then break end; play(1) end; for i=1,8 do shot("g"..i); play(3) end; play(200); rep("effet")
  elseif M=="cercle" then              -- boss du niveau : captures quand un cercle est a mi-course et quand des boulettes se dissolvent
    w(A.power,128); play(20); w(A.testJump,2); step(40,{}); for i=1,60 do if r(A.dbg+14)>>8>1 and i>3 and r(A.bo+10)>0 then break end; step(4,{B=true}); step(8,{}) end
    local n,d,v=0,0,0; if N4 then for i=1,900 do if r(A.bossPhase)==1 and r(A.circ)>0 then break end; w(A[CH<2 and "bo" or "b2"]+4,0); play(1,false,{A=true,B=i%12<4}); if r(A.circ)>>8>0 then break end end end; for i=1,(N4 and 600 or 3600) do w(A.lives,3); play(1); local t=r(A.circ)>>8; if t>v then log:write(string.format("cercle a %d, phase %d\n",i,r(A.bossPhase))) end; v=t
      if n<9 and (t==14 or t==9 or t==4) then n=n+1; shot("c"..n) end; if d<4 and r(A.decN)>8 and r(A.decT)%4==1 then d=d+1; shot("d"..d) end end; rep("cercle")
  elseif M=="entree" then              -- motif d'entree du boss, apres le niveau entier (SAUT=n : des l'image n, 400 au niveau 2 pour avoir le ciel) ; BOMBEF=n : bombe a l'image n de la phase 1 (negatif : pendant la phase 0) ; SOLO=1 : aussi la soeur restante
    local KB={[2]=1,[3]=1,[5]=1,[7]=1,[11]=1,[13]=1,[15]=1}; w(A.power,128); local bf=tonumber(os.getenv("BOMBEF") or "999"); local st=tonumber(os.getenv("SAUT") or "0"); play(math.max(20,st)); if st>0 then w(A.testJump,2); step(30); shot("dlg") end
    local function voir(t,ks)
      for i=1,14000 do if ks[r(A.dbg+14)>>8] or r(A.dbg+14)>=0xA000 then break end; if r(A.dbg+14)>>8==0 and i>7000 then w(A.inv,21); step(1,{B=i%8<3}) else play(1,false,i%40>30 and {B=true} or {}) end end
      rep(t.." arrivee"); reset(); local nb,f0=0,0
      for i=1,900 do local ph=r(A.bossPhase); f0=r(A.bo+10); if ph==0 and nb<2 and (f0==4 or f0==50) then nb=nb+1; shot(t.."_a"..f0) end; if ph>=1 then break end; if bf<0 and f0==-bf then w(A.bombs,3); step(1,{C=true}) else w(A.inv,21); step(1) end end
      for i=0,(NV==1 and 40 or 76) do if bf>=0 and i==bf then w(A.bombs,3) end; if i%(NV==1 and 4 or 6)==1 then shot(string.format("%s_e%02d",t,i)) end; w(A.inv,21); step(1,(bf>=0 and i==bf) and {C=true} or {}) end
      rep(t.." entree"); if bf~=999 then for i=1,12 do w(A.inv,21); step(24); shot(string.format("%s_f%02d",t,i)) end end end
    voir("b",KB); if os.getenv("SOLO") then for i=1,2000 do if r(A.bossPhase)>=2 then break end; w(A.inv,21); step(1) end; w(A[CH<2 and "bo" or "b2"]+4,0); for i=1,400 do if r(A.bossPhase)==4 then break end; play(1) end; play(30); shot("duofin"); voir("s",{[8]=1,[9]=1}) end
  elseif M=="cielfin" then             -- niveau 2 : fin de Louise, ciel et etoiles de retour (explosion, dialogue, bonus) ; BOMBEF=1 : bombe pendant le combat ; ENTIER=1 : apres le niveau entier
    w(A.power,128); if os.getenv("ENTIER") then for i=1,9000 do if r(A.stageT)>=7050 then break end; play(1) end else play(400); w(A.testJump,2) end; step(30); for i=1,200 do if r(A.dbg+14)>>8==3 and r(A.bo+10)>0 then break end; step(4,{A=true}); step(8) end
    for i=1,600 do if r(A.bossPhase)>=2 then break end; w(A.inv,21); step(1) end; if os.getenv("BOMBEF") then w(A.bombs,3); play(300,false,{C=true}); shot("apresbombe") end
    for i=1,6000 do if r(A.bossPhase)>=8 then break end; w(A.bo+4,r(A.bo+8)); play(1) end; reset()
    for i=1,10 do step(10); if i>3 and i<9 or i%2==0 then shot("m"..i) end end; rep("explosion"); for i=1,40 do if r(A.over)==3 then break end; step(4,{A=true}); step(8); if i%4==1 then shot(string.format("d%02d",i)) end end; reset(); for i=1,4 do step(40); shot("n"..i) end; rep("bonus")
  elseif M=="impact" then              -- boss du niveau : huit images de suite pendant que les tirs touchent (nuages, impacts, etincelles)
    w(A.power,128); play(20); w(A.testJump,2); step(40,{}); for i=1,60 do if r(A.dbg+14)>>8>1 and i>3 and r(A.bo+10)>0 then break end; step(4,{B=true}); step(8,{}) end; play(420); for i=1,8 do shot("i"..i); play(3) end; rep("impact")
  elseif M=="fx" then                  -- effets de combat : mini-boss (cercle, touche, defaite), puis boss (anneaux de charge, chaque changement de phase, grande explosion), mort du joueur. QUOI=mid|boss|mort
    local q=os.getenv("QUOI") or "boss"; w(A.power,128); play(20); local function serie(t,n,p) for i=1,n do shot(string.format("%s_%02d",t,i)); w(A.inv,21); step(p,{A=true}) end end
    if q=="mid" then w(A.testJump,1); step(4); for i=1,900 do if r(A.bossPhase)>=1 or r(A.dbg+14)>>8==0 then break end; play(1,false,{}) end; serie("a",4,24); for i=1,900 do if r(A.bossPhase)>=(NV==1 and 2 or 1) then break end; play(1) end; play(60); serie("t",6,3); rep("mid combat")
      for i=1,3000 do if r(A.dbg+14)>>8==0 then break end; w(A.bo+4,1); play(1) end; serie("z",20,7); rep("mid defaite")
    elseif q=="mort" then play(300); w(A.lives,2); w(A.inv,0); w(A.missT,34); for i=1,14 do shot(string.format("m%02d",i)); step(3) end; step(60); for i=1,6 do shot("i"..i); step(1) end; rep("mort")
    else w(A.testJump,2); step(40); for i=1,400 do if r(A.dbg+14)>>8>1 and r(A.bo+10)>0 then break end; step(3,{A=true}); step(5) end
      for i=1,900 do if r(A.bossPhase)>=1 then break end; if NV==1 and r(A.bo+10)>=228 and r(A.bo+10)%8==0 then shot(string.format("a%03d",r(A.bo+10))) end; w(A.inv,21); step(1) end; rep("arrivee")
      for i=1,900 do if r(A.bossPhase)>=2 then break end; w(A.inv,21); step(1) end; play(100); serie("t",8,3); rep("combat"); local ph,n,k0=r(A.bossPhase),0,r(A.dbg+14)>>8
      for i=1,9000 do local p=r(A.bossPhase); local dy=mainmemory.read_u8(A.bo+20)
        if p~=ph then ph=p; n=n+1; reset(); serie(string.format("p%02d",p),(dy~=0 or (NV==4 and p>=3 and p<5 and n<3)) and 14 or 6,dy~=0 and 5 or 4); rep(string.format("phase %d",p)) end
        if r(A.over)>=2 then break end; w(A.bo+4,r(A.bo+8)); if NV==4 and r(A.dbg+14)>>8==7 then w(A[CH<2 and "bo" or "b2"]+4,0) end; local t0=r(A.stageT); play(1); if r(A.stageT)==t0 then step(3,{A=true}); step(5) end; if r(A.dbg+14)>>8~=k0 then k0=r(A.dbg+14)>>8; for j=1,200 do if r(A.bo+10)>0 and j>3 then break end; step(3,{A=true}); step(5) end; ph=0 end end
      serie("z",4,8); rep("fin") end
  elseif M=="meilleur" then            -- record de 3 000 000 enregistre, puis meilleur score affiche : meme personnage, puis un autre
    local function top(t) step(40); shot(t); log:write(string.format("%s : perso %d rang %d meilleur %d\n",t,r(A.chr),r(A.optRank),r(A.hiTop)*65536+r(A.hiTop+2))) end
    top("avant"); play(200); w(A.lives,0); w(A.score,45); w(A.score+2,50880); for k=1,3500 do if r(A.dbg+14)>=0xC000 then break end; perdu(); w(A.inv,0); step(1) end; step(60); step(3,{Down=true}); step(4); step(3,{A=true}); passe(); for i=1,1500 do if r(A.dbg+14)==0xA100 then break end; step(1,i%90<3 and {Start=true} or {}) end; step(8)
    rejoue(); top("meme")
  elseif M=="ecart" then               -- petits effets de combat : QUOI=objet | score | mid (division, niveau 4) | miroir (Alice) | laser | trait (lasers detaches) | boule (Shinki) | ruban
    local q=os.getenv("QUOI"); local u8=mainmemory.read_u8; w(A.power,128); play(20); local function serie(t,n,p,b) for i=1,n do shot(string.format("%s_%02d",t,i)); w(A.inv,21); step(p,b or {A=true}) end end
    if q=="objet" then w(A.power,40); for k=1,3 do for i=1,3000 do local z=false; for j=0,7 do local y=mainmemory.read_s16_be(A.spl+j*6+4); if u8(A.spl+j*6)==2 and y>20 and y<150 and i>200 then z=true end end; if z then break end; play(1) end; serie("o"..k,17,2) end; rep("objet")
    elseif q=="valeur" then local n=0; for i=1,4000 do local v=0; for k=0,55 do local z=A.pn+k*10; if u8(z)>4 and u8(z)<33 and u8(z+2)==0 then v=v+1 end end; if v>0 then n=n+1; shot("v"..n); log:write("valeurs blanches "..v.."\n"); if n==6 then break end; play(45) else play(2) end end
    elseif q=="score" then w(A.bombs,3); play(300); for i=1,60 do local v=r(A.score)*65536+r(A.score+2); local a=r(A.shS)*65536+r(A.shS+2); log:write(v.." "..a..(i%10==0 and "\n" or " | ")); play(5) end; shot("score"); step(600); log:write(string.format("fin %d %d\n",r(A.score)*65536+r(A.score+2),r(A.shS)*65536+r(A.shS+2))); shot("fin")
    elseif q=="mid" then w(A.testJump,1); for i=1,1500 do if r(A.bossPhase)==1 and i>50 then break end; play(1) end; for i=1,400 do if u8(A.bo+22)==0 then break end; play(1) end; serie("d",12,5); rep("division")
    else w(A.testJump,2); step(40); for i=1,400 do if r(A.dbg+14)>>8>1 and r(A.bo+10)>0 then break end; step(3,{A=true}); step(5) end
      local n,l0,seen=0,0,0; for i=1,14000 do if r(A.over)>=2 then break end; local c=false
        if q=="miroir" then local s=u8(A.shield+1); c=(s==1 or s==2) and s~=l0; l0=s
          if r(A.bossPhase)%3==0 or r(A.bossPhase)<3 then w(A.bo+4,r(A.bo+8)) end
        elseif q=="laser" then local e=u8(A.las+11); c=e==1 and l0==0; l0=e; if NV==4 and i>40 then w(A.bo+4,2000); w(A.b2+4,2000) end
        elseif q=="trait" then local e=0; for k=0,23 do if u8(A.tr+k*26)==2 or u8(A.tr+k*26)==3 then e=1 end end; c=e==1 and l0==0; l0=e; local g=false; for k=0,23 do if u8(A.tr+k*26)==1 then g=true end end; if g and i%60==0 then w(A.bombs,3); play(1,false,{C=true}) elseif not g and i%600==0 then w(A.bo+4,r(A.bo+8)) end
        elseif q=="boule" then local e=0; for k=0,39 do if u8(A.ball+k*14)==3 then e=e+1 end end; c=e>seen; if c then seen=e end; if i%300==0 then w(A.bo+4,r(A.bo+8)) end
        elseif q=="ruban" then local e=0; for k=0,6 do if u8(A.rib+k*94)>0 then e=e+1 end end; c=e>seen; if c then seen=e; play(40) end; if NV==4 then w(A.bo+4,4000); w(A.b2+4,4000) else if i%60==0 then w(A.bo+4,r(A.bo+8)) end end end
        if c and n<5 then n=n+1; log:write(string.format("%s %d : t=%d phase %d\n",q,n,r(A.stageT),r(A.bossPhase))); reset(); serie(q..n,q=="miroir" and 10 or q=="ruban" and 3 or 9,q=="miroir" and 3 or q=="ruban" and 20 or 2); rep(q..n) end
        if n>=5 then break end; if r(A.dbg+10)==nil then end; play(1); if i%400==0 then w(A.lives,3) end end; rep("fin") end
  elseif M=="midbombe" then            -- mini-boss : bombes pendant ses tirs, puis fin par les points de vie
    local function sc() return r(A.score)*65536+r(A.score+2) end
    w(A.testJump,1); play(20); for i=1,400 do if r(A.dbg+14)&255==1 then break end; play(1) end; play(60)
    if NV==7 then w(A.bo+4,1100); for i=1,900 do if r(A.bo+4)<1000 then break end; w(A.bo+4,990); play(1) end; play(260); shot("moitie"); rep("sous 1000") end
    for k=1,3 do w(A.bombs,3); w(A.bo+4,900); local s0=sc(); play(2,false,{C=true}); play(200); log:write(string.format("bombe %d : %d points\n",k,sc()-s0)); rep("bombe "..k); w(A.bo+4,900); play(150); shot("b"..k); rep("apres "..k) end
    w(A.bo+4,1); play(200); rep("fin"); shot("fin")
  elseif M=="dia" then play(20); w(A.testJump,2); step(4); local n=0; local function s1(k,b) step(k,b); n=n+1; shot(string.format("p%03d",n)) end      -- deux boites, trames, texte progressif, eclair
    for i=1,14 do s1(5) end; for i=1,40 do s1(3); s1(14); s1(45,{A=true}); if r(A.dbg+14)>>8~=0 and r(A.dbg+14)<0xA000 and n>30 then break end; step(3); step(2,{A=true}); for j=1,4 do s1(4) end end; step(60); shot("fin"); log:write(string.format("images %d etat %x\n",n,r(A.dbg+14)))
  elseif M=="pause" then play(300,true); step(4); appui({Start=true}); step(30); shot("a"); appui({Down=true}); step(10); shot("b"); log:write(string.format("menu %x\n",r(A.dbg+14))); appui({Up=true}); step(4); shot("c"); if os.getenv("LONG") then step(tonumber(os.getenv("LONG"))) end; appui({A=true}); step(20); shot("reprise"); rep("reprise")
    appui({Start=true}); step(4); appui({Start=true}); play(100,true); rep("start"); appui({Start=true}); step(4); appui({Down=true}); appui({A=true}); step(30); shot("noir"); for i=1,1500 do if r(A.dbg+14)==0xA100 then break end; step(1) end; step(60); shot("titre"); log:write(string.format("titre %x\n",r(A.dbg+14))); appui({Start=true}); perso(CH); appui({Start=true}); pret(); step(250); shot("rejoue"); rep("rejoue")
  elseif M=="dial" then play(20); w(A.testJump,2); step(30); local n=0; for i=1,30 do step(24); n=n+1; shot(string.format("p%02d",n)); if r(A.dbg+14)>>8~=0 and r(A.dbg+14)<0xA000 and r(A.bo+10)>0 and n>12 then break end; step(3,{A=true}); step(4) end
  elseif M=="reel" then for i=1,20 do play(150,true); rep("reel "..i) end; shot("fin")
  elseif M=="sara" and NV==7 then local P0=tonumber(os.getenv("PHASE") or "2")          -- Alice : PHASE = premiere phase observee, quatre par essai
    play(20); w(A.testJump,2); step(40,{}); shot("dlg1"); for i=1,60 do if r(A.dbg+14)>>8==15 and i>3 and r(A.bo+10)>0 then break end; play(20,false,{A=false,B=true}) end
    play(150); shot("entree"); if os.getenv("MORT") then w(A.lives,0); for k=1,3500 do if r(A.dbg+14)>=0xC000 then break end; perdu(); w(A.inv,0); step(1) end; step(60); shot("perdu"); log:write(string.format("credits %x\n",r(A.dbg+14))) end
    local vu=0
    for k=1,3000 do local ph=r(A.bossPhase); if ph>=18 then break end
      if ph>=P0 and vu<3 and (ph%4==2 or ph%4==0 or ph==17) and ph>0 then vu=vu+1; reset()
        for s=1,((ph==17 or ph==16) and 10 or 8) do for i=1,8 do local lo=r(A.bo+8); w(A.bo+4,ph==17 and math.max(3400-s*350,300) or lo+1500); play(10,false,{A=false}) end; shot(string.format("ph%02d_%d",ph,s)) end
        rep("phase "..ph) end
      if ph>0 and (ph%4==2 or ph%4==0 or ph==17) then w(A.bo+4,r(A.bo+8)) end; play(4) end
    if P0>=14 then play(60); shot("explose"); for k=1,16 do play(20,false,{A=false,B=true}); if k%4==0 then shot("b0"..k//4) end end; shot("fin"); rep("fin")
      local sc=0; for i=1,24000 do step(1,{B=true}); local d=r(A.dbg+14); if d>=0xE000 then break end; if d>=0xD000 and d~=sc then sc=d; shot(string.format("cast%d",d-0xD000)) end end
      step(200); shot("bilan"); step(3,{Start=true}); step(60); shot("scores"); step(3,{Start=true}); passe(); shot("retour"); rejoue(); play(400); rep("rejeu") end
  elseif M=="bonus" then             -- bonus de fin de niveau : VIES=4..6 (vies de depart), CONT=1..3
    play(20); w(A.testJump,2); step(40); for i=1,60 do if r(A.dbg+14)>>8~=0 and i>3 and r(A.bo+10)>0 then break end; play(20,false,{A=false,B=true}) end
    if os.getenv("VIES") then mainmemory.write_u8(A.optLives,tonumber(os.getenv("VIES"))) end; if os.getenv("CONT") then w(A.contN,tonumber(os.getenv("CONT"))) end
    local vj=0; for i=1,2500 do if r(A.over)==3 then break end; if r(A.bo+10)>0 and i%5==0 then w(A.bo+4,r(A.bo+8)) end; w(A.inv,99); step(3,{A=i%2==0}); step(2); if vj<6 then for q=0,55 do local z=A.pn+q*10; if mainmemory.read_u8(z)>4 and mainmemory.read_u8(z)<33 and mainmemory.read_u8(z+2)~=0 then vj=vj+1; shot("j"..vj); break end end end end      -- j1 a j6 : une valeur jaune est a l'ecran
    log:write("over "..r(A.over).."\n"); step(20); shot("b1"); reset(); step(50); shot("b2"); rep("bonus"); for i=1,900 do step(1); if r(A.over)~=3 or r(A.dbg+14)>=0xA000 then break end end; step(260); shot("suite")
  elseif M=="galerie" then local sc,n=0,0; if os.getenv("APP") then for i=1,24000 do local d=r(A.dbg+14); step(1,{B=d<0xD000}); if d>=0xD000 then break end end; for i=1,3000 do step(1); local z=true; for k=2,30,2 do if memory.read_u16_be(k,"CRAM")~=0 then z=false end end; if z then break end end; for i=1,30 do shot(string.format("a%02d",i)); step(4) end;      -- APP=1 : apparition de la deuxieme image
    log:close(); client.exit(); return end; for i=1,24000 do local d=r(A.dbg+14); step(1,{B=d<0xD000}); if d>=0xD000 and d~=sc then n=n+1; sc=d; shot("e"..n); log:write(string.format("ecran %x image %d\n",d,i)) end; if d>=0xE000 then break end end
  elseif M=="sara" and N4 then w(A.power,128); play(20); w(A.testJump,2); step(40,{}); shot("dlg1")      -- duo, puis Yuki seule (perso 0-1) ou Mai seule (2-3)
    local function wait(ks) for i=1,90 do local K=r(A.dbg+14)>>8; if ks[K] and i>3 and r(A.bo+10)>0 then break end; play(20,false,{A=false,B=true}) end end
    wait({[7]=true}); reset(); local win=CH<2 and "yuki" or "mai"
    for g,hp in ipairs({4500,2700,1100}) do for s=1,4 do for k=1,20 do w(A.bo+4,hp); w(A.b2+4,hp); play(12) end; shot("duo"..g.."_"..s) end; rep("duo serie "..g) end
    w(A[CH<2 and "bo" or "b2"]+4,0); play(60); shot("chute"); wait({[8]=true,[9]=true}); shot(win.."0"); rep("transition")
    for _,ph in ipairs({3,5,7,9}) do for k=1,400 do if r(A.bossPhase)>=ph then break end; play(1) end
      local lo=r(A.bo+8); if ph==9 and os.getenv("QUOI")=="fixe" then local u8,n,l0=mainmemory.read_u8,0,8; for i=1,1200 do w(A.bo+4,lo+1000); w(A.inv,21); local e=u8(A.las+10); if u8(A.las)==1 and e==8 and l0<8 then n=n+1; play(4); for k=1,4 do shot("l"..n.."_"..k); play(12) end; if n==3 then break end end; l0=e; play(1) end; log:write("lasers "..n.."\n") end      -- lasers fixes de Mai
      for s=1,4 do for k=1,(ph==5 and 24 or 16) do w(A.bo+4,lo+1000); play(12) end; shot(win..ph.."_"..s) end; rep(win.." phase "..ph); w(A.bo+4,lo); play(6); reset() end
    play(60); suite(CH%2==0)
  else w(A.power,128); play(tonumber(os.getenv("VAGUES") or "20")); w(A.testJump,2); step(40,{}); shot("dlg1")
    for i=1,60 do local K=r(A.dbg+14)>>8; if (K==2 or K==3 or K==5 or K==11 or K==13) and i>3 and r(A.bo+10)>0 then break end; play(20,false,{A=false,B=true}) end; reset()
    if os.getenv("MORT") then meurt(1) end
    if N2 or N5 or N6 then play(N5 and 40 or 100); shot("entree") end
    for _,ph in ipairs(N6 and {2,3,5,6,7,8,9,10,12} or N5 and {2,4,5,7,8,10} or N3 and {2,3,5,6,8,9,11,12,14} or N2 and {2,4,5,7} or {2,3,4}) do for k=1,700 do if r(A.bossPhase)>=ph then break end; play(1) end
      local lo=r(A.bo+8); for s=1,(N2 and 6 or N6 and ((ph==5 or ph==8) and 1 or ph==10 and 6) or N3 and (ph==2 and 1 or ph%3==2 and ph<14 and 2 or 3) or 4) do for k=1,20 do w(A.bo+4,lo+(N6 and (ph==10 and (s<3 and 4000 or s<5 and 2000 or 900) or 1500) or N3 and 2000 or N5 and s<3 and 700 or 400)); play(12); if N6 and ph==5 and k==8 then shot("rayons") end end; shot("ph"..ph.."_"..s) end
      rep("sara phase "..ph); if not (N6 and (ph==5 or ph==8) or N3 and (ph==2 or ph%3==2 and ph<14)) then w(A.bo+4,lo) end; play(60); reset() end
    play(60); shot("explose"); if NV<6 then suite(CH%2==0) else for k=1,16 do play(20,false,{A=false,B=true}); if k%4==0 then shot("b0"..k//4) end end; shot("fin"); rep("fin") end
    if N6 then for i=1,20000 do step(1,{B=true}); if r(A.dbg+14)>=0xE000 then break end end; step(30); step(3,{Start=true}); step(300); shot("bilan"); step(3,{Start=true}); step(60); shot("scores"); step(3,{Start=true}); passe(); shot("retour") end
    end
end)
sons(); if not ok then log:write("ERREUR "..tostring(err).."\n") end
log:close(); client.exit()
