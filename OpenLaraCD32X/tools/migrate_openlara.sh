#!/bin/bash
# =============================================================================================
# migrate_openlara.sh - ONE-TIME set-up of the OpenLara CD32X project in its own folder
# (same pattern as migrate_kobo.sh).
#
#   sega/OpenLara/
#     build.sh     one command: engine -> ROM prep -> SH2 loader -> Sub-CPU -> disc image
#     sh2/         the SH2 LOADER (cdloader_sh2.c in OpenLara mode + its own start-up files)
#     subcpu/      main.c, hw_md.s, files.s + Chilly's framework, ROMS/
#     tools/       sega/tools + prep_openlara_cd.py
#     engine/      OpenLara's CD32X main.cpp + Makefile (build.sh installs them into OpenLara-src)
#   (DATA/, gba/ and the packer stay where they are)
#
# SAFE: Demo/ and d32xr-master/ are only COPIED FROM - nothing there is changed or moved.
# Needs OpenLara_CD32X_OL1b.zip in sega/OpenLara (for engine/ and tools/prep_openlara_cd.py).
# Run it from anywhere:   bash migrate_openlara.sh
# =============================================================================================
set -e
SEGA="${SEGA:-/mnt/s/KoboPort/sega-toolchain-12.1/sega}"
OLD_SUB="$SEGA/Demo"
OLD_SH2="$SEGA/d32xr-master"
NEW="$SEGA/OpenLara"
ZIP="$NEW/OpenLara_CD32X_OL1b.zip"
SHGCC="${SHGCC:-/opt/toolchains/sega/sh-elf/bin/sh-elf-gcc}"

say() { echo "==> $*"; }
die() { echo "*** $*"; exit 1; }

[ -d "$OLD_SUB" ] || die "$OLD_SUB not found"
[ -d "$OLD_SH2" ] || die "$OLD_SH2 not found"
[ -f "$OLD_SH2/cdloader_sh2.c" ] || die "$OLD_SH2/cdloader_sh2.c not found"
[ -f "$OLD_SH2/Makefile.cdloader" ] || die "$OLD_SH2/Makefile.cdloader not found"
[ -d "$NEW" ] || die "$NEW not found"
[ -f "$ZIP" ] || die "$ZIP not found - put OpenLara_CD32X_OL1b.zip in $NEW first"
[ -e "$NEW/sh2" ] && die "$NEW/sh2 already exists - rename or delete it first (nothing was changed)"
[ -e "$NEW/subcpu" ] && die "$NEW/subcpu already exists - rename or delete it first (nothing was changed)"

mkdir -p "$NEW/sh2" "$NEW/subcpu" "$NEW/tools"

# ---- 1. SH2: the loader + the files it really uses ------------------------------------------
say "SH2 loader: copying cdloader_sh2.c, Makefile.cdloader and what they use"
cd "$OLD_SH2"
DEPS=$("$SHGCC" -MM cdloader_sh2.c 2>/dev/null | sed 's/\\$//' | tr ' ' '\n' | grep -v ':$' | grep -v '^$' | grep -v '^/') \
    || die "could not list the dependencies ($SHGCC -MM failed)"
# every local file Makefile.cdloader names (cdl_crt0.s, cdloader.ld, ...)
MKFILES=$(grep -o '[A-Za-z0-9_./-]*\.\(s\|S\|c\|ld\|h\)\b' Makefile.cdloader | grep -v '^/' | sort -u)
for f in $DEPS $MKFILES Makefile.cdloader; do
    [ -f "$f" ] || { echo "    (not a file here, skipped: $f)"; continue; }
    mkdir -p "$NEW/sh2/$(dirname "$f")"
    cp -v "$f" "$NEW/sh2/$f"
done
for f in $(grep -ih '^\s*\.include' cdl_crt0.s 2>/dev/null | sed 's/.*"\(.*\)".*/\1/'); do
    [ -f "$f" ] && { mkdir -p "$NEW/sh2/$(dirname "$f")"; cp -v "$f" "$NEW/sh2/$f"; }
done

# ---- 2. the loader copy -> OpenLara mode (the clean original is not touched) ------------------
say "SH2 loader: switching the COPY to OpenLara mode"
python3 - "$NEW/sh2/cdloader_sh2.c" <<'PY'
import sys
p = sys.argv[1]
s = open(p).read()
if 'CDL_TARGET_OPENLARA' in s:                       # already the OpenLara version: just switch it on
    s = s.replace('#define CDL_TARGET_OPENLARA 0', '#define CDL_TARGET_OPENLARA 1')
else:
    def rep(old, new):
        global s
        if s.count(old) != 1:
            sys.exit("*** cdloader_sh2.c: expected text not found once: " + old[:50])
        s = s.replace(old, new)
    rep('#define MARS_SYS_INTMSK  (*(volatile uint16_t *)0x20004000)',
        '/* OpenLara CD32X OL-1: 1 = the 68000 stays in the listener (no CMD 60) and the SH2s are\n'
        '   released with COMM0 = COMM4 = 0 instead of M_OK/S_OK.  0 = original D32XR behaviour. */\n'
        '#ifndef CDL_TARGET_OPENLARA\n#define CDL_TARGET_OPENLARA 1\n#endif\n\n'
        '#define MARS_SYS_INTMSK  (*(volatile uint16_t *)0x20004000)')
    rep('__attribute__((used)) const char sh2_build_marker[] = "SH2-D32XR-CD-M1-LOADER";',
        '#if CDL_TARGET_OPENLARA\n'
        '__attribute__((used)) const char sh2_build_marker[] = "SH2-OPENLARA-CD-OL1-LOADER";\n'
        '#else\n'
        '__attribute__((used)) const char sh2_build_marker[] = "SH2-D32XR-CD-M1-LOADER";\n'
        '#endif')
    rep('extern char tramp_start[], tramp_master[], tramp_slave[], tramp_end[];',
        'extern char tramp_start[], tramp_master[], tramp_slave[], tramp_end[];\n'
        'extern char tramp_mok[], tramp_sok[];')
    rep('"        .global _tramp_start, _tramp_master, _tramp_slave, _tramp_end\\n"',
        '"        .global _tramp_start, _tramp_master, _tramp_slave, _tramp_end\\n"\n'
        '"        .global _tramp_mok, _tramp_sok\\n"')
    rep('"tr_mok:   .ascii  \\"M_OK\\"\\n"\n"tr_sok:   .ascii  \\"S_OK\\"\\n"',
        '"tr_mok:\\n"\n"_tramp_mok: .ascii  \\"M_OK\\"\\n"\n"tr_sok:\\n"\n"_tramp_sok: .ascii  \\"S_OK\\"\\n"')
    rep('            while (p < tramp_end) *t++ = (uint8_t)*p++;\n        }',
        '            while (p < tramp_end) *t++ = (uint8_t)*p++;\n        }\n'
        '#if CDL_TARGET_OPENLARA\n'
        '        *(volatile uint32_t *)(TRAMP_ADDR + (uint32_t)(tramp_mok - tramp_start)) = 0;\n'
        '        *(volatile uint32_t *)(TRAMP_ADDR + (uint32_t)(tramp_sok - tramp_start)) = 0;\n'
        '#endif')
    rep('        wait_cmd(CMD_START_D32XR);',
        '#if !CDL_TARGET_OPENLARA\n        wait_cmd(CMD_START_D32XR);\n#endif')
open(p, 'w').write(s)
PY
grep -q '^#define CDL_TARGET_OPENLARA 1' "$NEW/sh2/cdloader_sh2.c" || die "loader copy is not in OpenLara mode"
grep -q 'SH2-OPENLARA-CD-OL1-LOADER' "$NEW/sh2/cdloader_sh2.c" || die "loader copy has no OpenLara marker"

# ---- 3. Sub-CPU / 68K side: the whole Demo folder, minus build outputs -----------------------
say "Sub-CPU: copying Demo/ - build outputs are skipped"
cd "$OLD_SUB"
tar -chf - \
    --exclude='./cd' --exclude='*.o' --exclude='*.o80' --exclude='*.elf' --exclude='*.map' \
    --exclude='*.log' --exclude='*.iso' --exclude='./temp.bin' --exclude='./CDROMPlayer.bin' \
    --exclude='./CDROMPlayer_mixed.*' --exclude='./D32XR.32x' --exclude='*.cue' \
    --exclude='*.wav' \
    . | (cd "$NEW/subcpu" && tar -xvf -)

# ---- 4. fix the relative paths (same rules as migrate_kobo.sh) --------------------------------
say "fixing paths in subcpu/Makefile and subcpu/files.s"
for f in "$NEW/subcpu/Makefile" "$NEW/subcpu/files.s"; do
    [ -f "$f" ] || continue
    sed -i 's#\.\./d32xr-master/#../sh2/#g; s#-I\.\./include#-I../../include#g' "$f"
done

# ---- 5. tools + engine files from the zip ------------------------------------------------------
[ -d "$SEGA/tools" ] && cp -an "$SEGA/tools/." "$NEW/tools/" && say "sega/tools copied (existing files kept)"
cd "$NEW" && unzip -oq "$ZIP" 'engine/*' 'tools/*'
say "engine/ and tools/prep_openlara_cd.py unpacked from the zip"

# ---- 6. build.sh --------------------------------------------------------------------------------
cat > "$NEW/build.sh" <<'EOF'
#!/bin/bash
# OpenLara CD32X - full HARDWARE build (milestone OL-1):
#   engine (OpenLara-src, CD32X=1) -> ROM prep -> SH2 loader -> Sub-CPU/68K -> disc image
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
ENGINE="$HERE/../OpenLara-src/src/platform/32x"
MARKER="SH2-OPENLARA-CD-OL1-LOADER"

grep -q '^#define CDL_TARGET_OPENLARA 1' "$HERE/sh2/cdloader_sh2.c" \
  || { echo "*** sh2/cdloader_sh2.c is not in OpenLara mode - stopping"; exit 1; }
[ -f "$ENGINE/main.cpp" ] || { echo "*** engine not found at $ENGINE - stopping"; exit 1; }
if ! grep -q 'CD32X' "$ENGINE/main.cpp"; then
  echo "==> installing engine/main.cpp + Makefile into OpenLara-src (git keeps the old ones)"
  cp "$HERE/engine/main.cpp" "$HERE/engine/Makefile" "$ENGINE/"
fi

echo "==> engine";      cd "$ENGINE" && rm -rf build && make CD32X=1
echo "==> ROM prep";    python3 "$HERE/tools/prep_openlara_cd.py" "$ENGINE/OpenLara.32x" "$HERE/subcpu/ROMS/D32XR.32X"
echo "==> SH2 loader";  cd "$HERE/sh2"    && make -f Makefile.cdloader clean && make -f Makefile.cdloader
echo "==> Sub-CPU";     cd "$HERE/subcpu" && make clean && make cd

ISO="$HERE/subcpu/CDROMPlayer.iso"
[ -f "$ISO" ] || { echo "*** $ISO was not made - stopping"; exit 1; }
grep -a -q "$MARKER" "$ISO" || { echo "*** the disc does NOT contain the OpenLara loader - stopping"; exit 1; }
if [ -f "$HERE/subcpu/cd/D32XR.32X" ]; then
  NAME="$(dd if="$HERE/subcpu/cd/D32XR.32X" bs=1 skip=$((0x3C0)) count=8 2>/dev/null)"
  [ "$NAME" = "OpenLara" ] || { echo "*** subcpu/cd/D32XR.32X is not OpenLara ($NAME) - stopping"; exit 1; }
fi
echo "==> disc checked: OpenLara loader + OpenLara ROM"
echo "==> done: $ISO - burn it and boot WITH the RAM cart"
EOF
chmod +x "$NEW/build.sh"

# ---- 7. report how the two halves are wired (and anything leaving the folder) ------------------
say "wiring check - what subcpu takes from sh2, and what sh2 builds:"
grep -n 'sh2/\|SH2_BUILD\|CDLOADER' "$NEW/subcpu/Makefile" "$NEW/subcpu/files.s" 2>/dev/null || echo "    (no sh2 reference found in subcpu)"
grep -n '^[A-Za-z_]* *[:+]\?= \|-o ' "$NEW/sh2/Makefile.cdloader" | head -15
say "relative paths that still leave the project folder:"
grep -n '\.\./' "$NEW/sh2/Makefile.cdloader" "$NEW/subcpu/Makefile" "$NEW/subcpu/files.s" 2>/dev/null \
    | grep -v '\.\./sh2/' | grep -v '\.\./\.\./include' || echo "    none"
[ -e "$NEW/cd32x" ] || [ -e "$NEW/build_cd.sh" ] && \
    say "old cd32x/ and build_cd.sh from the first zip are no longer used - you can delete them"

say "DONE.  Project: $NEW"
say "Build it with:   bash $NEW/build.sh"
say "Demo/ and d32xr-master/ were not changed."
