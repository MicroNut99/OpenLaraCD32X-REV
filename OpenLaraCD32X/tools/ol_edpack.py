#!/usr/bin/env python3
"""EDPAGES-1 (v1.8): the packed EverDrive launcher for OpenLara CD32X.

  python3 tools/ol_edpack.py <EDCD launcher .32X> <folder with the disc's .PKD files> <out .32X> <4|14>

The EverDrive menu loads the whole file into its memory; the engine (built with EDPAGES=1) then uses
what is packed instead of loading it from the disc:
  file 0x000000  the launcher
       0x080000  Caves (LEVEL1.PKD, also the title menu) - where the game keeps it
       0x1FE000  the directory (below)
  page p (file p x 2 MB, p = 1-6): one level each, in play order:
       4 MB : page 1 LEVEL3A (Lost Valley - the v1.7 4 MB pack's layout, kept)
       14 MB: pages 1-6 LEVEL2, LEVEL3A, LEVEL3B, CUT1, LEVEL4, LEVEL5
Directory, 32-bit big-endian words: 'OLPG', 1, count, 0, then per entry level id, page (0 = Caves),
length, checksum (the engine's cavesSum / slotSum), then ~(rotate-add of all the words before).
The .PKD files must be the ones on the disc it runs with: the engine checks each length against the
disc's file and each checksum against the memory, and loads from the disc when anything differs.
"""
import struct, sys, os

LEVEL_IDS = {"LEVEL1": 2, "LEVEL2": 3, "LEVEL3A": 4, "LEVEL3B": 5, "CUT1": 6, "LEVEL4": 7, "LEVEL5": 8}
CAVES_MARK, SLOT_MARK, DIR_MARK = 0x4F4C4356, 0x4F4C4C56, 0x4F4C5047
PAGE, CAVES_AT, DIR_AT = 0x200000, 0x080000, 0x1FE000
ORDER = ["LEVEL2", "LEVEL3A", "LEVEL3B", "CUT1", "LEVEL4", "LEVEL5"]   # 14 MB: play order after Caves
ORDER4 = ["LEVEL3A"]                                                  # 4 MB: Lost Valley, as in v1.7

def rot_sum(seed, data):
    s = seed
    n = len(data) >> 2
    for (w,) in struct.iter_unpack(">I", data[:n * 4]):
        s = (((s << 1) | (s >> 31)) + w) & 0xFFFFFFFF
    for b in data[n * 4:]:
        s = (((s << 1) | (s >> 31)) + b) & 0xFFFFFFFF
    return s

def main():
    if len(sys.argv) != 5 or sys.argv[4] not in ("4", "14"):
        sys.exit(__doc__)
    launcher, pkd, out, mb = sys.argv[1], sys.argv[2], sys.argv[3], int(sys.argv[4])
    if os.path.exists(out):
        sys.exit("*** %s exists - not overwritten" % out)
    l = open(launcher, "rb").read()
    if len(l) > CAVES_AT:
        sys.exit("*** the launcher is %d bytes - over 512 KB" % len(l))
    img = bytearray(mb << 20)
    img[:len(l)] = l
    def rd(name):
        return open(os.path.join(pkd, name + ".PKD"), "rb").read()
    entries = []
    caves = rd("LEVEL1")
    if CAVES_AT + len(caves) > DIR_AT:
        sys.exit("*** LEVEL1.PKD (%d bytes) would reach the directory" % len(caves))
    img[CAVES_AT:CAVES_AT + len(caves)] = caves
    entries.append((LEVEL_IDS["LEVEL1"], 0, len(caves), rot_sum(CAVES_MARK, caves), "LEVEL1"))
    pages = 1 if mb == 4 else 6
    for p in range(1, pages + 1):
        name = (ORDER4 if mb == 4 else ORDER)[p - 1]
        d = rd(name)
        if len(d) > 0x1F0000:
            sys.exit("*** %s.PKD is %d bytes - over the slot" % (name, len(d)))
        img[p * PAGE:p * PAGE + len(d)] = d
        entries.append((LEVEL_IDS[name], p, len(d), rot_sum(SLOT_MARK, d), name))
    words = [DIR_MARK, 1, len(entries), 0]
    for e in entries:
        words += list(e[:4])
    s = 0
    for w in words:
        s = (((s << 1) | (s >> 31)) + w) & 0xFFFFFFFF
    words.append(~s & 0xFFFFFFFF)
    dirb = struct.pack(">%dI" % len(words), *words)
    img[DIR_AT:DIR_AT + len(dirb)] = dirb
    open(out, "wb").write(img)
    print("wrote %s (%d MB)" % (out, mb))
    for e in entries:
        where = "cart 0x%06X" % CAVES_AT if e[1] == 0 else "page %d (file 0x%06X)" % (e[1], e[1] * PAGE)
        print("  %-8s level %2d  %8d bytes  sum %08X  %s" % (e[4], e[0], e[2], e[3], where))

if __name__ == "__main__":
    main()
