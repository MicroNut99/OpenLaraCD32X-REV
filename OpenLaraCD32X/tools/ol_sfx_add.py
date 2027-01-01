#!/usr/bin/env python3
"""ol_sfx_add.py <folder with <LEVEL>.SND and UNDERWATER.WAV> <folder with the copies of the <LEVEL>.PKD>

AUDIO-1: puts the hum under water (TR1's sound 60) back into the levels.  The packer leaves it out (TR1_PC.h cutData()),
so neither the .PKD nor the .SND has it.  For each level that had it in the original, this writes into the second folder
    <LEVEL>.SND  with the sample as the last one, and
    <LEVEL>.PKD  whose sound map names it: a new list of sound infos at the file's end, one longer, the old list's place
                 in the file unused.
Run it before sfx_bank.py and ol_sfx_fx.py, and give those the second folder for both.  The info is TR1's, volume 32767,
but with mode 2 (loop): the original starts it again each time it ends, as long as the camera is under water.
AUDIO-2 (the owner, 31 Dec 2026: "Sounds the original PC game never plays, < add all the audio"): the sounds the PC game has and
never plays, or plays nowhere near where they belong, as animation commands (EDITS; a frame is the model's own number):
    - the death cries of Larson, Pierre and Natla (158-160), the bear's feet (12)
    - doors and trapdoors that move without a sound (64, 83, 161, 162), push blocks (63), Qualopec's rolling blocks (63)
    - deaths whose cry sits on the animation's first frame, which a death never plays: the puma, the skater, the crocodile
Which doors, blocks and deaths are silent in the PC game, and most of the frames: TRX's own fixes for the same (LostArtefacts/TRX,
its `*_sfx` injections); the samples are all the game's.  ADD: samples a level lacks, from another level of the same game.
It empties what stays unused (DROP): the enemies' lines, which are music tracks 51-56, and two trigger effects' sounds in the two
Unfinished Business levels that have no such trigger.
UNDERWATER.WAV is the original's sample, from any .PHD but LEVEL1's (out of your own game: --wav <file.PHD> <out.wav>)."""
import os, struct, sys

ID = 60
NOT_IN = ('LEVEL1', 'TITLE', 'CUT1', 'CUT2', 'CUT3', 'CUT4')        # the original levels without it
DROP = {'*': (199, 200, 201, 202, 203, 204), 'CAT': (117, 118), 'EGYPT': (117, 118)}
INFO = (32767, 0, 0x0006)                                           # volume, chance, flags: one sample, mode 2
OFS_COUNT, OFS_MAP, OFS_INFOS = 30, 156, 160                        # out_32X.h Header
OFS_MODELS_N, OFS_ANIMS, OFS_CMDS, OFS_NODES, OFS_MODELS = 8, 60, 72, 76, 84
DOOR = {1: [(2, 64)], 3: [(64, 64)]}
TRAP = {1: [(2, 162)], 3: [(59, 161)]}
BEAR = {2: [(8, 12), (14, 12)], 6: [(146, 12), (168, 12)], 17: [(490, 12), (507, 12)]}
# level: {model: {animation: [(frame, sound), ...]}}; frame < 0: the command at that frame, one frame later
EDITS = {
    'LEVEL1':   {8: BEAR},
    'LEVEL2':   {8: BEAR, 59: {1: [(2, 162)], 2: [(63, 162)]}},
    'LEVEL3B':  {57: {3: [(64, 83)]}, 58: {3: [(64, 83)]}, 59: {3: [(64, 83)]},
                 52: {2: [(3, 63), (18, 63)], 3: [(35, 63), (50, 63)]}},
    'LEVEL7B':  {28: {12: [(211, 159)]}},
    'LEVEL8C':  {59: DOOR, 27: {15: [(282, 158)]}},
    'LEVEL10A': {66: TRAP, 30: {13: [(-306, 134)]}, 49: {2: [(307, 63)]}, 50: {2: [(307, 63)]}, 51: {2: [(307, 63)]}},
    'LEVEL10B': {61: DOOR, 65: TRAP, 66: TRAP},
    'LEVEL10C': {65: TRAP, 33: {13: [(287, 160)]}},
    'END':      {61: DOOR},
}
for l in ('LEVEL8A', 'LEVEL8B', 'EGYPT', 'CAT'):
    EDITS.setdefault(l, {})[14] = {5: [(-102, 88)]}
for l in ('LEVEL4', 'LEVEL5', 'LEVEL6', 'LEVEL7A', 'LEVEL7B', 'LEVEL8A', 'LEVEL8B', 'EGYPT', 'CAT'):
    EDITS.setdefault(l, {})[11] = {4: [(-90, 102)]}
TRAPS = (('LEVEL2', 161), ('LEVEL2', 162))
ADD = {'LEVEL10A': TRAPS, 'LEVEL10B': TRAPS, 'LEVEL10C': TRAPS,
       'LEVEL1': (('TITLE', 205),)}                                 # the title runs on LEVEL1's file here: Lara's line for the sound options


def sample_of(snd, sid):
    n, ni = struct.unpack_from('<II', snd, 4)
    m, = struct.unpack_from('<h', snd, 12 + 2 * sid)
    s, vol, chance, flags = struct.unpack_from('<4H', snd, 524 + 8 * m)
    q = 524 + 8 * ni
    for _ in range(s):
        q += 4 + struct.unpack_from('<I', snd, q)[0]
    ln, = struct.unpack_from('<I', snd, q)
    return (vol, chance, flags & ~0x3C | 4), snd[q + 4:q + 4 + ln]


def anim_edits(d, lev):
    """the animation commands, copied to the file's end with the new ones behind them (the old place in the file unused)"""
    ed = EDITS.get(lev)
    if not ed:
        return 0
    an, cm, nd, md = (struct.unpack_from('>I', d, o)[0] for o in (OFS_ANIMS, OFS_CMDS, OFS_NODES, OFS_MODELS))
    nm, = struct.unpack_from('>H', d, OFS_MODELS_N)
    first = {d[md + 8 * i]: struct.unpack_from('>H', d, md + 8 * i + 6)[0] for i in range(nm)}
    cmds = list(struct.unpack_from('>%dh' % ((nd - cm) // 2), d, cm))
    size = {1: 3, 2: 2, 5: 2, 6: 2}
    done = 0
    for model, anims in ed.items():
        if model not in first:
            sys.exit('*** %s has no model %d' % (lev, model))
        for a, new in anims.items():
            p = an + 32 * (first[model] + a)
            f0, f1 = struct.unpack_from('>2H', d, p + 16)
            cn, co = struct.unpack_from('>2H', d, p + 28)
            q, old = co, []
            for _ in range(cn):
                k = 1 + size.get(cmds[q], 0)
                old.append(cmds[q:q + k]); q += k
            for fr, snd in new:
                if fr < 0:
                    if [5, -fr, snd] not in old:
                        sys.exit('*** %s model %d animation %d: no sound %d at frame %d' % (lev, model, a, snd, -fr))
                    old[old.index([5, -fr, snd])] = [5, 1 - fr, snd]
                else:
                    old.append([5, fr, snd])
                if not f0 <= abs(fr) <= f1:
                    sys.exit('*** %s model %d animation %d: frame %d is not in %d-%d' % (lev, model, a, fr, f0, f1))
                done += 1
            struct.pack_into('>2H', d, p + 28, len(old), len(cmds))
            for c in old:
                cmds += c
    if len(cmds) > 65535:
        sys.exit('*** %s: too many animation commands' % lev)
    d += b'\0' * (-len(d) & 3)
    struct.pack_into('>I', d, OFS_CMDS, len(d))
    d += struct.pack('>%dh' % len(cmds), *cmds)
    return done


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
    done = moves = 0
    for name in sorted(os.listdir(dst)):
        lev = name[:-4].upper()
        if not name.upper().endswith('.PKD'):
            continue
        s = bytearray(open(os.path.join(src, lev + '.SND'), 'rb').read())
        out = os.path.join(dst, lev + '.SND')
        n, ni = struct.unpack_from('<II', s, 4)
        d = bytearray(open(os.path.join(dst, name), 'rb').read())
        moves += anim_edits(d, lev)
        if lev in NOT_IN and lev not in ADD:
            open(out, 'wb').write(s); open(os.path.join(dst, name), 'wb').write(d); continue
        count, = struct.unpack_from('>H', d, OFS_COUNT)
        mp, ip = struct.unpack_from('>II', d, OFS_MAP)
        if s[:4] != b'TSND' or count != n or struct.unpack_from('>h', d, mp + 2 * ID)[0] != -1 or struct.unpack_from('<h', s, 12 + 2 * ID)[0] != -1:
            sys.exit('*** %s: not as the packer wrote it' % name)
        if n >= 128:
            sys.exit('*** %s: %d sounds already' % (name, n))
        news = [] if lev in NOT_IN else [(ID, INFO, wav)]
        for donor, sid in ADD.get(lev, ()):
            news.append((sid, *sample_of(open(os.path.join(src, donor + '.SND'), 'rb').read(), sid)))
        # the .SND (little-endian): the map, the infos more, the samples at the end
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
        infos = bytes(d[ip:ip + 8 * ni])                        # the .PKD's (big-endian)
        le = bytes(s[524:p])
        for k, (sid, info, w) in enumerate(news):
            if struct.unpack_from('>h', d, mp + 2 * sid)[0] != -1:
                sys.exit('*** %s has sound %d already' % (lev, sid))
            struct.pack_into('<h', s, 12 + 2 * sid, ni + k)
            struct.pack_into('>h', d, mp + 2 * sid, ni + k)
            le += struct.pack('<4H', n + k, *info)
            infos += struct.pack('>4H', n + k, *info)
            body += struct.pack('<I', len(w)) + w
        s = s[:524] + le + body
        struct.pack_into('<II', s, 4, n + len(news), ni + len(news))
        open(out, 'wb').write(s)
        d += b'\0' * (-len(d) & 3)
        struct.pack_into('>I', d, OFS_INFOS, len(d))
        struct.pack_into('>H', d, OFS_COUNT, n + len(news))
        d += infos
        open(os.path.join(dst, name), 'wb').write(d)
        done += lev not in NOT_IN
    print('    the hum under water: in %d levels; %d animation sounds the PC game does not have' % (done, moves))


main()
