#!/bin/bash
# bash test/demo.sh "demo:hasard ..." : rejoue les demos du titre (demo 0 a 3 ; hasard - = celui de la ROM), 6 a la fois. REG=2 : console europeenne 50 Hz ; IMG=1 ; STOP=1 ; SLOW=1 ; LG=1..4 ; JEU=1 : partie lancee ensuite ; LG=1..4 langue ; JEU=1 : lance une partie ensuite
P=$(cd "$(dirname "$0")/.." && pwd); W=$(cygpath -m "$P"); BIZ=${BIZHAWK:-$HOME/Touhou5/tools/bizhawk}; R=res/demo; mkdir -p "$P/test/$R"; python "$W/test/addr.py" >/dev/null; cp "$P/test/addr.lua" "$P/test/$R/"; cd "$BIZ" || exit 1
for j in $*; do d=${j%%:*}; s=${j#*:}; t=d${d}_$s${REG:+_r$REG}; while [ $(jobs -rp | wc -l) -ge 6 ]; do wait -n; done; rm -f "$P/test/$R/$t.txt"
  sed "s#\./SaveRAM#$W/test/$R/sav_$t#; s/\"Region\": 0,/\"Region\": ${REG:-0},/" "$P/test/cfg.ini" > "$P/test/$R/cfg_$t.ini"; [ "$s" = - ] && unset SEED || export SEED=$s
  TAG=$t CHAR=$d TESTDIR="$W/test/$R/" timeout 75 ./EmuHawk.exe --config="$W/test/$R/cfg_$t.ini" --lua="$W/test/demo.lua" "$W/mdt5.bin" >/dev/null 2>&1 &
done; wait; for j in $*; do cat "$P/test/$R/d${j%%:*}_${j#*:}${REG:+_r$REG}.txt" || echo "PAS DE RESULTAT $j"; done
