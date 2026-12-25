#!/bin/bash
# bash test/demofix.sh [0 1 2 3] : recalcule les corrections de trajectoire des demos (gen/demos.txt), une demo par emulateur. A refaire si les regles du jeu, les tirs ou les niveaux changent. DUREE=secondes au plus
P=$(cd "$(dirname "$0")/.." && pwd); W=$(cygpath -m "$P"); BIZ=${BIZHAWK:-$HOME/Touhou5/tools/bizhawk}; R=test/res/demo; mkdir -p "$P/$R"; cd "$P"; python test/addr.py >/dev/null; cp test/addr.lua $R/; python gen/demos.py rec $R; cd "$BIZ" || exit 1
for d in ${*:-0 1 2 3}; do sed "s#\./SaveRAM#$W/$R/sav_fix$d#" "$P/test/cfg.ini" > "$P/$R/cfg_fix$d.ini"; rm -f "$P/$R/fix$d.bin" "$P/$R/fix$d.txt"
  CHAR=$d TESTDIR="$W/$R/" timeout $((${DUREE:-240}+40)) ./EmuHawk.exe --config="$W/$R/cfg_fix$d.ini" --lua="$W/test/demofix.lua" "$W/mdt5.bin" >/dev/null 2>&1 & done; wait
cd "$P"; for d in ${*:-0 1 2 3}; do echo "== demo $d"; cat $R/fix$d.txt; done; python gen/demos.py fix $R ${*:-0 1 2 3}
