#!/bin/bash
# REF=dossier_du_rendu bash test/ecoute.sh dossier images "mode:fichier" ... : enregistre des morceaux de la salle de musique et les compare au rendu PC-98 (test/musique.py)
cd "$(dirname "$0")/.."; O=$1; N=$2; shift 2; L=""; for q in "$@"; do L="$L ${q%%:*}:$N"; done
SON=0 bash test/son.sh "$O" $L >/dev/null 2>&1
for q in "$@"; do python test/musique.py "$O/${q%%:*}/${q%%:*}.wav" ${q#*:} > "$O/${q%%:*}.txt" 2>&1 & done; wait; for q in "$@"; do cat "$O/${q%%:*}.txt"; done
