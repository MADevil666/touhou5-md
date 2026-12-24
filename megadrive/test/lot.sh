#!/bin/bash
# bash test/lot.sh "mode:perso ..." "mode:perso ..." : plusieurs lots de run.sh en meme temps (chaque lot : 6 emulateurs au plus)
i=0; for l in "$@"; do i=$((i+1)); bash "$(dirname "$0")/run.sh" $l > "$(dirname "$0")/res/lot$i.txt" 2>&1 & sleep 1; done; wait
for k in $(seq $i); do cat "$(dirname "$0")/res/lot$k.txt"; done
