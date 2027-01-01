#!/usr/bin/env python3
"""ol_sfx_scd.py <folder with <LEVEL>.SND> <out folder>

OpenLara32X_SDFX_X5 / _X7 (the owner, 31 Dec 2026: "use the SegaCD for sound effect and cdda"): each level's sound effects as
<LEVEL>.PCM, for the Sega CD's PCM chip.  The game sends the file to the Sega CD when the level comes: 704 KB at most, in the
Sub-CPU's memory from 0x10000 to 0xBFFFF - 448 KB of its program memory, then the 256 KB Word RAM (sd/ol_scd.s).

The file, big-endian: 'SCDB', the count n (16 bits), the chip's step at the sound's own pitch (16 bits: rate x 2048 / 32552);
n entries of the sound's place in the file (32 bits) and its length in bytes (32 bits), both multiples of 4; the samples, 8 bits,
sign and size as the chip wants them (bit 7 set: positive; never FF, the chip's loop mark).
One rate for the level: the highest that fits, 22,050 Hz at most (the samples' own)."""
import os, struct, sys
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import importlib.util

ROOM = 22 * 32768
TOP = 22050
LOUD = 1.35         # the chip at its loudest is still quieter than the 32X's mixer was beside the disc's music (ares): the peaks are cut


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    # the reader and the resampler of ol_sfx_fx.py (its main() runs only as a program)
    sp = importlib.util.spec_from_file_location('fx', os.path.join(os.path.dirname(os.path.abspath(__file__)), 'ol_sfx_fx.py'))
    fx = importlib.util.module_from_spec(sp); sp.loader.exec_module(fx)
    src, out = sys.argv[1:]
    for name in sorted(os.listdir(src)):
        if not name.upper().endswith('.SND'):
            continue
        dec = [fx.decode(s) for s in fx.read_snd(os.path.join(src, name))]
        n = len(dec)
        if n > 128:
            sys.exit('*** %s: %d sounds (128 at most)' % (name, n))
        secs = sum(len(a) / r for a, r in dec if a is not None and len(a))
        rate = min(TOP, int((ROOM - 8 - 8 * n - 8 * n) / secs))
        step = rate * 2048 // 32552
        rate = step * 32552 / 2048                          # the chip's own rate for that step
        ents, body, pos = [], [], 8 + 8 * n
        for a, r in dec:
            if a is None or not len(a):
                ents.append((0, 0)); continue
            y = np.clip(np.round(fx.to_rate(a, r, rate) / 256 * LOUD), -126, 126).astype(np.int16)
            b = np.where(y < 0, -y, y | 128).astype(np.uint8).tobytes()
            b += b'\x80' * (-len(b) & 3)
            ents.append((pos, len(b))); body.append(b); pos += len(b)
        f = struct.pack('>4sHH', b'SCDB', n, step) + b''.join(struct.pack('>II', *e) for e in ents) + b''.join(body)
        if len(f) > ROOM:
            sys.exit('*** %s: %d bytes (%d at most)' % (name, len(f), ROOM))
        open(os.path.join(out, name[:-4] + '.PCM'), 'wb').write(f)
        print('    %-13s %3d sounds at %5d Hz  %3d KB' % (name[:-4] + '.PCM', n, rate, len(f) // 1024))


main()
