#!/usr/bin/env python3
"""ol_sfx_add.py <folder with <LEVEL>.SND and UNDERWATER.WAV> <folder with the copies of the <LEVEL>.PKD>

AUDIO-1: puts the hum under water (TR1's sound 60) back into the levels.  The packer leaves it out (TR1_PC.h cutData()),
so neither the .PKD nor the .SND has it.  For each level that had it in the original, this writes into the second folder
    <LEVEL>.SND  with the sample as the last one, and
    <LEVEL>.PKD  whose sound map names it: a new list of sound infos at the file's end, one longer, the old list's place
                 in the file unused.
Run it before sfx_bank.py and ol_sfx_fx.py, and give those the second folder for both.  The info is TR1's, volume 32767,
but with mode 2 (loop): the original starts it again each time it ends, as long as the camera is under water.
To make room it empties the samples that nothing plays, in the original or here (the list is DROP): the enemies' lines,
which are music tracks 51-56, three death cries the original has and never calls, and two trigger effects' sounds in the
two Unfinished Business levels that have no such trigger.
UNDERWATER.WAV is the original's sample, from any .PHD but LEVEL1's (out of your own game: --wav <file.PHD> <out.wav>)."""
import os, struct, sys

ID = 60
NOT_IN = ('LEVEL1', 'TITLE', 'CUT1', 'CUT2', 'CUT3', 'CUT4')        # the original levels without it
DROP = {'*': (199, 200, 201, 202, 203, 204, 158, 159, 160), 'CAT': (117, 118), 'EGYPT': (117, 118)}
INFO = (32767, 0, 0x0006)                                           # volume, chance, flags: one sample, mode 2
OFS_COUNT, OFS_MAP, OFS_INFOS = 30, 156, 160                        # out_32X.h Header


def from_phd(phd):
    d = open(phd, 'rb').read(); L = len(d)
    n = next(k for k in range(1, 400) if struct.unpack_from('<I', d, L - 4 - 4 * k)[0] == k and struct.unpack_from('<I', d, L - 4 * k)[0] == 0)
    idx = struct.unpack_from('<%dI' % n, d, L - 4 * n); end = L - 4 - 4 * n
    b = d.find(b'RIFF')
    while struct.unpack_from('<I', d, b - 4)[0] != end - b:
        b = d.index(b'RIFF', b + 1)
    q = b - 4
    ni = next(i for i in range(1, 257) if struct.unpack_from('<I', d, q - 8 * i - 4)[0] == i)
    m = struct.unpack_from('<256h', d, q - 8 * ni - 4 - 512)
    if m[ID] < 0:
        sys.exit('*** %s has no sound %d' % (phd, ID))
    s, = struct.unpack_from('<H', d, q - 8 * ni + 8 * m[ID])
    o = b + idx[s]
    return d[o:o + 8 + struct.unpack_from('<I', d, o + 4)[0]]


def main():
    if len(sys.argv) == 4 and sys.argv[1] == '--wav':
        open(sys.argv[3], 'wb').write(from_phd(sys.argv[2])); return
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    src, dst = sys.argv[1:]
    wav = open(os.path.join(src, 'UNDERWATER.WAV'), 'rb').read()
    done = 0
    for name in sorted(os.listdir(dst)):
        lev = name[:-4].upper()
        if not name.upper().endswith('.PKD'):
            continue
        s = bytearray(open(os.path.join(src, lev + '.SND'), 'rb').read())
        out = os.path.join(dst, lev + '.SND')
        n, ni = struct.unpack_from('<II', s, 4)
        if lev in NOT_IN:
            open(out, 'wb').write(s); continue
        d = bytearray(open(os.path.join(dst, name), 'rb').read())
        count, = struct.unpack_from('>H', d, OFS_COUNT)
        mp, ip = struct.unpack_from('>II', d, OFS_MAP)
        if s[:4] != b'TSND' or count != n or struct.unpack_from('>h', d, mp + 2 * ID)[0] != -1 or struct.unpack_from('<h', s, 12 + 2 * ID)[0] != -1:
            sys.exit('*** %s: not as the packer wrote it' % name)
        if n >= 128:
            sys.exit('*** %s: %d sounds already' % (name, n))
        # the .SND (little-endian): the map, one info more, the sample at the end
        struct.pack_into('<h', s, 12 + 2 * ID, ni)
        p = 12 + 512 + 8 * ni
        drop = set()
        for i in DROP['*'] + DROP.get(lev, ()):
            m, = struct.unpack_from('<h', s, 12 + 2 * i)
            if m >= 0:
                drop.add(struct.unpack_from('<H', s, 12 + 512 + 8 * m)[0])
        body, q = b'', p
        for k in range(n):
            ln, = struct.unpack_from('<I', s, q)
            body += struct.pack('<I', 0) if k in drop else s[q:q + 4 + ln]
            q += 4 + ln
        s = s[:p] + struct.pack('<4H', n, *INFO) + body + struct.pack('<I', len(wav)) + wav
        struct.pack_into('<II', s, 4, n + 1, ni + 1)
        open(out, 'wb').write(s)
        # the .PKD (big-endian)
        infos = bytes(d[ip:ip + 8 * ni]) + struct.pack('>4H', n, *INFO)
        d += b'\0' * (-len(d) & 3)
        struct.pack_into('>I', d, OFS_INFOS, len(d))
        struct.pack_into('>h', d, mp + 2 * ID, ni)
        struct.pack_into('>H', d, OFS_COUNT, n + 1)
        d += infos
        open(os.path.join(dst, name), 'wb').write(d)
        done += 1
    print('    the hum under water: in %d levels' % done)


main()
