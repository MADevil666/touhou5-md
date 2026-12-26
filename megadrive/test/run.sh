#!/bin/bash
# bash test/run.sh [mode:perso ...]   modes : effet (boulettes dissoutes, gerbe du mini-boss) cercle (boss : cercles fins) impact record (saisie du nom) relire (apres record : relit la pile) niveau mid sara(boss) reel bombe ouverture2, + 2 a 7 pour ce niveau (7 = Extra ; sara7 : variable PHASE) (sara2 = Louise, sara3 = Alice, sara4 = Mai et Yuki, sara5 = Yumeko, sara6 = Shinki) ; perso : 0 Reimu 1 Marisa 2 Mima 3 Yuuka
# ecart[2-6] avec QUOI=objet|score|mid|miroir|laser|trait|boule|ruban : petits effets de combat, images serrees ; meilleur : record garde puis reaffiche
# LG=1..4 : langue (1 francais 2 espagnol 3 portugais 4 japonais), resultats dans test/res/lgN ; RANG=0..3 ; REG=2 : console europeenne 50 Hz ; modes langue (menu des options) et dial[2-7] (dialogues du boss)
RD=res${LG:+/lg$LG}${REG:+/reg$REG}; P=$(cd "$(dirname "$0")/.." && pwd); W=$(cygpath -m "$P"); BIZ=${BIZHAWK:-$HOME/Touhou5/tools/bizhawk}
python "$W/test/addr.py" >/dev/null; mkdir -p "$P/test/$RD"; cp "$P/test/addr.lua" "$P/test/$RD/"; cd "$BIZ" || exit 1
L=${@:-reel:0 mid:0 mid:3 sara:0 sara:1 sara:2 sara:3 niveau:0}
for j in $L; do m=${j%%:*}; c=${j#*:}; ph=; case $c in *:*) ph=${c#*:}; c=${c%:*};; esac; while [ $(jobs -rp | wc -l) -ge 6 ]; do wait -n; done
  rm -f "$P/test/$RD/$m$c.txt" "$P/test/$RD/$m$c"_*.png; t=$m$c; case $m in relangue) t=langue$c;; verrou) t=${SRC:-fin$c};; relire*) t=record${m#relire}$c;; *) rm -rf "$P/test/$RD/sav_$t";; esac; sed "s#\./SaveRAM#$W/test/$RD/sav_$t#; s/\"Region\": 0,/\"Region\": ${REG:-0},/" "$P/test/cfg.ini" > "$P/test/$RD/cfg_$m$c.ini"
  PHASE=$ph MODE=$m CHAR=$c TESTDIR="$W/test/$RD/" timeout 100 ./EmuHawk.exe --config="$W/test/$RD/cfg_$m$c.ini" --lua="$W/test/run.lua" "$W/mdt5.bin" >/dev/null 2>&1 &
done; wait
for j in $L; do echo "== $j"; m=${j%%:*}; c=${j#*:}; cat "$P/test/$RD/$m${c%%:*}.txt" || echo "PAS DE RESULTAT"; done
