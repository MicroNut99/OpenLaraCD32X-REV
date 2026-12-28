#!/bin/bash
# fix_fmv_sound.sh <FMV folder with *.RPL> <folder with *.ROQ> <out folder> - OpenLara32X_SDFX: every movie's sound
# encoded again from the PC game's movie (tools/roq_snd.c); the pictures and the files' sizes do not change.
# Needs ffmpeg (to read the .RPL's sound) and cc.
set -e
SRC="$1"; ROQ="$2"; OUT="$3"; HERE="$(cd "$(dirname "$0")" && pwd)"
[ -d "$SRC" ] && [ -d "$ROQ" ] && [ -n "$OUT" ] || { echo "usage: bash fix_fmv_sound.sh <FMV folder> <ROQ folder> <out folder>"; exit 1; }
mkdir -p "$OUT"; T=$(mktemp -d); cc -O2 -o "$T/roq_snd" "$HERE/roq_snd.c" -lm
for r in "$ROQ"/*.ROQ; do
  n=$(basename "$r" .ROQ); s="$SRC/$n.RPL"; [ -f "$s" ] || s="$SRC/$(echo $n | tr A-Z a-z).rpl"
  [ -f "$s" ] || { echo "*** $n: no $n.RPL in $SRC"; continue; }
  ffmpeg -v error -y -i "$s" -vn -ar 22050 -ac 1 -f s16le "$T/s.raw"
  echo "before: $("$T/roq_snd" check "$r" "$T/s.raw" | sed 's|.*: ||')"
  echo "after : $("$T/roq_snd" fix "$r" "$T/s.raw" "$OUT/$n.ROQ" | sed "s|.*ROQ: |$n: |")"
done
rm -rf "$T"
