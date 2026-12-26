#!/bin/bash
# bash test/pause.sh dossier mode... : modes n1..n7 (niveau) b1..b7 (boss) ; enregistre le jeu mis en pause plusieurs fois et verifie que la musique continue
P=$(cd "$(dirname "$0")/.." && pwd); W=$(cygpath -m "$P"); BIZ=${BIZHAWK:-$HOME/Touhou5/tools/bizhawk}; mkdir -p "$1"; O=$(cygpath -m "$1"); shift; mkdir -p "$O" "$P/test/res"; R=${ROM:-$W/mdt5.bin}
python "$W/test/addr.py" >/dev/null; cp "$P/test/addr.lua" "$P/test/res/"; cd "$BIZ" || exit 1
for n in "$@"; do while [ $(jobs -rp | wc -l) -ge 6 ]; do wait -n; done; rm -f "$O/$n.wav"; cp "$P/test/cfg.ini" "$P/test/res/cfg_p$n.ini"
  MODE=$n TESTDIR=$W/test/res/ timeout 110 ./EmuHawk.exe --config=$W/test/res/cfg_p$n.ini --dump-type=wave --dump-name=$O/$n.wav --dump-close --dump-length=${LEN:-9000} --lua=$W/test/${LUA:-pause}.lua $R >/dev/null 2>&1 &
done; wait; cd "$P"; python test/${LUA:-pause}.py "$O" "$@"
