#!/bin/bash
# REG=2 : 50 Hz ; bash test/son.sh dossier mode:images ... : enregistre les musiques en parallele puis les compare aux partitions (test/son.py)
P=$(cd "$(dirname "$0")/.." && pwd); W=$(cygpath -m "$P"); BIZ=${BIZHAWK:-$HOME/Touhou5/tools/bizhawk}; O=$(cygpath -m "$1"); shift; mkdir -p "$O" "$P/test/res"
python "$W/test/addr.py" >/dev/null; cp "$P/test/addr.lua" "$P/test/res/"; cd "$BIZ" || exit 1
for m in "$@"; do n=${m%:*}; rm -f "$O/$n.wav"; cp "$P/test/cfg.ini" "$P/test/res/cfg_s$n${REG:-}.ini"; sed -i "s/\"Region\": 0,/\"Region\": ${REG:-0},/" "$P/test/res/cfg_s$n${REG:-}.ini"; [ -z "$BRUT" ] || sed -i 's/"Filter": 1,/"Filter": 0,/; s/"GenesisFMSoundChip": 0/"GenesisFMSoundChip": 1/' "$P/test/res/cfg_s$n${REG:-}.ini"
  MODE=$n TESTDIR=$W/test/res/ timeout 110 ./EmuHawk.exe --config=$W/test/res/cfg_s$n${REG:-}.ini --dump-type=wave --dump-name=$O/$n.wav --dump-close --dump-length=${m#*:} --lua=$W/test/son.lua $W/mdt5.bin >/dev/null 2>&1 &
done; wait
for m in "$@"; do mkdir -p "$O/${m%:*}"; mv "$O/${m%:*}.wav" "$O/${m%:*}/"; [ "$SON" = 0 ] || python "$W/test/son.py" "$O/${m%:*}" & done; wait
