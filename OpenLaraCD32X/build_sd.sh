#!/bin/bash
# OpenLara32X_SDFX - the game from the Mega EverDrive PRO's SD card, no Sega CD and no boot stack:
#   VERSION=V1 bash build_sd.sh        -> sd_out/OpenLara32X_SDFX/  (copy that folder to the root of the SD card)
#   SDCART=X5 VERSION=V5 bash build_sd.sh -> sd_out_x5/OpenLara32X_SDFX_X5/  for the Mega EverDrive X5
#   SDCART=X7 VERSION=V5 bash build_sd.sh -> sd_out_x7/OpenLara32X_SDFX_X7/  for the Mega EverDrive X7
#                                         the card by SPI (sd/ol_x7.h), the music as CD audio from a Sega CD with the music
#                                         disc in it (tools/make_music_cd.py; the OpenLara CD32X disc does too); no sound
#                                         core, no MUSnn.BIN.  The two are one program (4 MB of the cart is all it uses);
#                                         each has its own name and its own folder on the card (the owner, 29 Dec 2026)
#
# The folder: OpenLara32X_SDFX_<VERSION>.32x (start this one from the EverDrive's menu), mega-pro.rbf (the sound
# core: fpga/doomsfx kit 4, fpga/doomsfx4 here - RBF=<file>), the levels (*.PKD, with their sound
# banks), the pictures (IMAGEnn.RAW), the movies (*.ROQ), the music (MUSnn.BIN, from soundtrack_wav/ by
# music_map.txt) and OPENLARA.SAV (the saves: made empty here only if the folder has none - never overwritten).
# No .cue goes beside the .32x: with one the EverDrive turns MD+ on and its MCU stops answering the card's commands.
#
# The engine is the CD32X one (make CD32X=1) with SD=1: the same commands, answered by the game's own 68000 program
# (OpenLara-src/src/platform/32x/src-md/ol_sd.c) instead of the Sub-CPU.  The CD build (build.sh) is not touched:
# run build.sh again after this for a disc (both rebuild the engine).
set -e -o pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
VERSION="${VERSION:-V1}"
ENGINE="$HERE/OpenLara-src/src/platform/32x"
SDCART="${SDCART:-PRO}"; XN=""; case "$SDCART" in PRO) ;; X5|X7) XN=$SDCART; SDCART=X;; *) echo "*** SDCART must be PRO, X5 or X7"; exit 1;; esac; unset CART
FOLDER="OpenLara32X_SDFX${XN:+_$XN}"
if [ "$SDCART" = X ]; then OUT="${OUT:-$HERE/sd_out_${XN,,}}/$FOLDER"; SDV=$XN; ROMX="--${XN,,}"; RNAME="OpenLara32X_SDFX_${XN}_${VERSION}"; else OUT="${OUT:-$HERE/sd_out}/$FOLDER"; SDV=1; ROMX=""; RNAME="OpenLara32X_SDFX_${VERSION}"; fi
RBF="${RBF:-$HERE/fpga/doomsfx7/quartus/mega-pro.rbf}"   # (V5: kit 7, DOOM32X_SDFX V20's core)
grep -q "EDSAVE-4" "$ENGINE/main.cpp" || { echo "*** the engine has no EDSAVE patch (run CART=ED EDCD=1 EDCD_SAVE=1 bash build.sh once)"; exit 1; }
if ! grep -q "SD-1" "$ENGINE/main.cpp"; then
  echo "==> applying openlara-sd.patch to OpenLara-src (SD-1; since V13 with AUDIO-1, the sounds that were missing, which the CD build gets too)"
  ( cd "$HERE/OpenLara-src" && patch -p1 < "$HERE/openlara-sd.patch" > /dev/null ) || { echo "*** openlara-sd.patch did not apply"; exit 1; }
fi
cp "$HERE/sd/ol_sd.c" "$HERE/sd/ol_x7.h" "$HERE/sd/ol_scd.s" "$ENGINE/src-md/"; cp "$HERE/sd/sdfx.h" "$ENGINE/sdfx.h"
# (the PRO: the sound core is kit 4 - fpga/doomsfx4, built with Quartus by fpga/doomsfx4/quartus/build_doomsfx.bat, which
#  puts mega-pro.rbf at RBF.  Without it the folder is made all the same: the game then runs with no music)
mkdir -p "$OUT"

echo "==> splash";  T=$(mktemp -d); cp "$HERE/splash.jpg" "$T/";  echo "SDFX $([ "$SDCART" = X ] && echo "$XN ")$VERSION" > "$T/VERSION"   # the build's name on the title
python3 "$HERE/tools/make_ol_splash.py" "$T/splash.jpg" "$ENGINE/data/SPLASH.BIN"; rm -rf "$T"
TRACKBITS=$(python3 -c "
import re,sys
lo=hi=x=0
for l in open(sys.argv[1]):
    m=re.match(r'\s*(\d+)\s+\S',l.split('#')[0])
    if m:
        t=int(m.group(1))
        if t<32: lo|=1<<t
        elif t<64: hi|=1<<(t-32)
        elif t<96: x|=1<<(t-64)
print('-DCD32X_TRACKS_LO=0x%08Xu -DCD32X_TRACKS_HI=0x%08Xu -DCD32X_TRACKS_X=0x%08Xu'%(lo,hi,x))" "$HERE/music_map.txt")
echo "==> engine (SD=$SDV)"
( cd "$ENGINE" && rm -rf build && make -C src-md clean > /dev/null && make CD32X=1 SD=$SDV EDPAGES=0 EXTRA="${EXTRA:-} $TRACKBITS" > "$HERE/sd_build.log" 2>&1 ) \
  || { tail -20 "$HERE/sd_build.log"; echo "*** the engine did not build"; exit 1; }
python3 "$HERE/tools/ol_sd_lint.py" "$ENGINE/src-md/m68k.elf" "$ENGINE/src-md/ol_sd.o" "$ENGINE/OpenLara.elf"
rm -f "$OUT"/OpenLara32X_SDFX_*.32x
python3 "$HERE/tools/ol_sd_rom.py" $ROMX "$ENGINE/OpenLara.32x" "$OUT/$RNAME.32x" "$VERSION"
( cd "$ENGINE" && make -C src-md clean > /dev/null )      # the CD build's 68000 program is another one

echo "==> levels";  T=$(mktemp -d)
N=$(ls "$HERE"/gba/packer/out32x/*.PKD 2>/dev/null | wc -l); [ "$N" -ge 21 ] || { echo "*** only $N levels in gba/packer/out32x (21 expected)"; exit 1; }
cp "$HERE"/gba/packer/out32x/*.PKD "$T/"
python3 "$HERE/tools/ol_sfx_add.py" "$HERE/gba/packer/out32x" "$T"      # AUDIO-1: the hum under water
python3 "$HERE/tools/sfx_bank.py" "$T" "$T" > "$HERE/sfx_bank.log"
for f in "$T"/*.PKD; do
  SZ=$(stat -c %s "$f"); B=$(basename "$f")
  [ "$SZ" -le 2093056 ] || { echo "*** $B is $SZ bytes: over the level slot (it would reach the sound core's window)"; exit 1; }
  cp "$f" "$OUT/$B"
done
SZ=$(stat -c %s "$OUT/LEVEL1.PKD"); [ "$SZ" -le 1572864 ] || { echo "*** LEVEL1.PKD is $SZ bytes - over 1.5 MB, it would reach the level slot"; exit 1; }
echo "    $(ls "$OUT"/*.PKD | wc -l) levels"
# V6: on the PRO the effects play through the sound core's voices - each level's sounds as the core's bank, <LEVEL>.SFX
rm -f "$OUT"/*.SFX
rm -f "$OUT"/*.PCM
if [ "$SDCART" = X ]; then echo "==> effects for the Sega CD's PCM chip"; python3 "$HERE/tools/ol_sfx_scd.py" "$T" "$OUT"; fi
if [ "$SDCART" != X ]; then echo "==> effects for the sound core"; python3 "$HERE/tools/ol_sfx_fx.py" "$T" "$OUT" | tail -${SFXLINES:-30}; fi
echo "==> pictures"; python3 "$HERE/tools/make_ol_pictures.py" "${PS1PICS:-$HERE/pictures}" "$HERE/gba/packer/TR1_PC/DATA" "${UBPICS:-$HERE/pictures}" "$T" > /dev/null; cp "$T"/IMAGE[0-9]*.RAW "$OUT/" 2>/dev/null || true
echo "    $(ls "$OUT"/IMAGE*.RAW 2>/dev/null | wc -l) pictures"
rm -rf "$T"
echo "==> movies";   for f in "$HERE"/fmv/*.ROQ; do [ -f "$f" ] && cp "$f" "$OUT/"; done; echo "    $(ls "$OUT"/*.ROQ 2>/dev/null | wc -l) movies"
if [ "$SDCART" = X ]; then echo "==> music: CD audio (the music disc in the Sega CD: tools/make_music_cd.py)"; else
echo "==> music";    rm -f "$OUT"/MUS[0-9][0-9].BIN; python3 "$HERE/tools/ol_sd_music.py" "$HERE/music_map.txt" "$HERE/soundtrack_wav" "$OUT" | tail -${MUSLINES:-70}
if [ -f "$RBF" ]; then cp "$RBF" "$OUT/mega-pro.rbf"; else echo "==> NO mega-pro.rbf yet ($RBF): build it with Quartus (fpga/doomsfx7/quartus/build_doomsfx.bat) and put it in the folder"; fi; fi
if [ ! -f "$OUT/OPENLARA.SAV" ]; then python3 "$HERE/tools/ol_sd_rom.py" --sav "$OUT/OPENLARA.SAV"; echo "==> OPENLARA.SAV: new, empty"; else echo "==> OPENLARA.SAV: kept"; fi
rm -f "$OUT"/*.cue
# V8: the PRO's card folder in folders by extension (ol_sd.c d_pkd...): PKD, SFX, ROQ, RAW, and MUS for MUSnn.BIN; the
# .32x, mega-pro.rbf and OPENLARA.SAV beside them.  X V2: the X series the same, without SFX and MUS.
if [ "$SDCART" = X ]; then
  for d in PKD PCM ROQ RAW; do rm -rf "$OUT/$d"; mkdir -p "$OUT/$d"; done
  mv "$OUT"/*.PKD "$OUT/PKD/"; mv "$OUT"/*.PCM "$OUT/PCM/"; mv "$OUT"/*.ROQ "$OUT/ROQ/" 2>/dev/null || true; mv "$OUT"/IMAGE*.RAW "$OUT/RAW/" 2>/dev/null || true
else
  for d in LEVELS MOVIES PICS MUSIC levels movies pics mus PKD SFX ROQ RAW MUS; do rm -rf "$OUT/$d"; done; mkdir -p "$OUT/PKD" "$OUT/SFX" "$OUT/ROQ" "$OUT/RAW" "$OUT/MUS"
  mv "$OUT"/*.PKD "$OUT/PKD/"; mv "$OUT"/*.SFX "$OUT/SFX/" 2>/dev/null || true
  mv "$OUT"/*.ROQ "$OUT/ROQ/" 2>/dev/null || true; mv "$OUT"/IMAGE*.RAW "$OUT/RAW/" 2>/dev/null || true
  mv "$OUT"/MUS[0-9][0-9].BIN "$OUT/MUS/" 2>/dev/null || true
  # V9: the same tracks twice more - MUM/ medium (8-bit, 22,050 Hz) and MUL/ low (4-bit, 22,050 Hz); Sound > Music
  # offers the sets on the card (sd/ol_sd.c c_sets).  MUSSETS=0 leaves them out
  rm -rf "$OUT/MUM" "$OUT/MUL"
  if [ "${MUSSETS:-1}" != 0 ]; then
    python3 "$HERE/tools/ol_sd_music.py" "$HERE/music_map.txt" "$HERE/soundtrack_wav" "$OUT/MUM" --22k | tail -1
    python3 "$HERE/tools/ol_sd_music.py" "$HERE/music_map.txt" "$HERE/soundtrack_wav" "$OUT/MUL" --22k --4bit | tail -1
    echo "    the music sets: MUS/ $(du -sm "$OUT/MUS" | cut -f1) MB, MUM/ $(du -sm "$OUT/MUM" | cut -f1) MB, MUL/ $(du -sm "$OUT/MUL" | cut -f1) MB"
  fi
fi
cp "$HERE/sd/CREDITS.TXT" "$OUT/CREDITS.TXT"      # (V9: who made what, for the player)
# the player's readme (the owner, 28 Dec 2026: "copy the readme to the game folder PLAYERS_README.md") with this build's
# name, and sd/sdfolder/'s note in each folder
PR="$HERE/PLAYERS_README.md"; [ "$SDCART" = X ] && PR="$HERE/PLAYERS_README_X.md"
[ -f "$PR" ] && sed -e "s/@VERSION@/$VERSION/" -e "s/@ROM@/$RNAME.32x/g" -e "s/@CART@/$XN/g" "$PR" > "$OUT/PLAYERS_README.md"
for d in PKD PCM SFX ROQ RAW MUS MUM MUL; do [ -d "$OUT/$d" ] && sed "1s/OpenLara32X_SDFX/$FOLDER/" "$HERE/sd/sdfolder/$d/README.TXT" > "$OUT/$d/README.TXT"; done
if [ "$SDCART" = X ]; then python3 - "$OUT/ROQ/README.TXT" <<'PY'
import sys,re                                     # (the X series passes over a missing movie with no yellow screen)
p=sys.argv[1]; t=open(p,newline='').read(); open(p,'w',newline='').write(re.sub(r'skipped \(the screen is\s+yellow for a second; no flash for CORE\)','skipped',t))
PY
fi
echo "==> done: $OUT  ($(du -sh "$OUT" | cut -f1)).  Copy the folder to the SD card's root, start $RNAME.32x"
