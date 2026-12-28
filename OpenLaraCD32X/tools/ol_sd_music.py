#!/usr/bin/env python3
"""ol_sd_music.py <music_map.txt> <soundtrack_wav folder> <out folder>

OpenLara32X_SDFX: the game's music for the SD card - game track N (music_map.txt) as MUSNN.BIN, the format of the
Mega EverDrive PRO sound core's music voice (fpga/doomsfx kit 6, V4: streamed): 'MU', flags (bit 0 stereo, bit 1
44,100 Hz), the count of frames, then IMA ADPCM, a byte a frame - the left sample's nibble high, the right one's low.
The file keeps the source's rate: a 44,100 Hz track every sample (nothing filtered away), a 22,050 Hz one as it is.
The whole track (a stream has no size limit).  A mono source gives a mono file (two samples a byte).  The tracks are the owner's: the files go
to the SD card, never into a repository."""
import os, struct, subprocess, sys, tempfile, wave
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))

def main():
    mapfile, src, out = sys.argv[1:4]
    os.makedirs(out, exist_ok=True)
    enc = os.path.join(tempfile.gettempdir(), 'ol_ima_enc')
    subprocess.check_call(['cc', '-O2', '-o', enc, os.path.join(HERE, 'ol_ima_enc.c')])
    files = sorted(f for f in os.listdir(src) if f.lower().endswith('.wav'))
    n = np.arange(-47, 48)
    made = 0
    for line in open(mapfile):
        p = line.split('#')[0].split(None, 1)
        if len(p) != 2 or not p[0].isdigit():
            continue
        t, start = int(p[0]), p[1].strip()
        hits = [f for f in files if f.startswith(start)]
        if len(hits) != 1:
            sys.exit('*** track %d: "%s" matches %d files in %s' % (t, start, len(hits), src))
        w = wave.open(os.path.join(src, hits[0]), 'rb')
        ch, rate, width = w.getnchannels(), w.getframerate(), w.getsampwidth()
        if width != 2:
            sys.exit('*** %s: not 16-bit' % hits[0])
        x = np.frombuffer(w.readframes(w.getnframes()), '<i2').astype(np.float64).reshape(-1, ch)
        w.close()
        sides = [x[:, 0], x[:, 1]] if ch >= 2 else [x[:, 0]]
        if len(sides) == 2 and np.array_equal(sides[0], sides[1]):
            sides = sides[:1]                       # the same on both sides: a mono file
        if rate not in (44100, 22050):
            sys.exit('*** %s: %d Hz (44,100 or 22,050 wanted)' % (hits[0], rate))
        nibs, cut = [], ''
        per = 1 if len(sides) == 2 else 2           # frames a byte
        if HALF and rate == 44100:                  # V9, --22k: a 95-tap windowed-sinc low-pass at 10 kHz, every other sample
            h = np.sinc(2 * 10000 / 44100 * n) * np.hamming(95)
            h /= h.sum()
            sides = [np.convolve(y, h, mode='same')[::2] for y in sides]
            rate = 22050
        for y in sides:
            y = np.clip(np.round(y), -32768, 32767).astype('<i2')
            frames = len(y)
            if not FOUR:                            # kit 7: 8 bits a sample (fpga/doomsfx7/model/doomsfx.h)
                nibs.append(np.frombuffer(subprocess.run([enc, '8'], input=y.tobytes(), stdout=subprocess.PIPE, check=True).stdout, np.uint8)[:frames])
                continue
            b = np.frombuffer(subprocess.run([enc], input=y.tobytes(), stdout=subprocess.PIPE, check=True).stdout, np.uint8)
            nibs.append(np.stack([b >> 4, b & 15], axis=1).reshape(-1)[:frames])
        if not FOUR:                                # left, right, left ... (a mono file: its bytes), to a whole word
            body = (np.stack(nibs, axis=1).reshape(-1) if len(sides) == 2 else nibs[0]).astype(np.uint8).tobytes()
            body += bytes(len(body) & 1)
        elif len(sides) == 2:
            body = ((nibs[0] << 4) | nibs[1]).astype(np.uint8).tobytes()
        else:
            m = np.concatenate([nibs[0], np.zeros(len(nibs[0]) & 1, np.uint8)])
            body = ((m[0::2] << 4) | m[1::2]).astype(np.uint8).tobytes()
        data = struct.pack('>HHI', 0x4D55, (1 if len(sides) == 2 else 0) | (2 if rate == 44100 else 0) | (0 if FOUR else 4), frames) + body
        data += bytes(-len(data) % 4096)
        open(os.path.join(out, 'MUS%02d.BIN' % t), 'wb').write(data)
        made += 1
        print('    MUS%02d.BIN  %6.1f s  %7d bytes  %s  %d Hz%s' % (t, frames / rate, len(data), 'stereo' if len(sides) == 2 else 'mono', rate, ', 4-bit' if FOUR else ', 8-bit'))
    print('    %d tracks' % made)

FOUR = '--4bit' in sys.argv            # V4's files (IMA, 4 bits a sample: kit 6)
HALF = '--22k' in sys.argv             # V9: 44,100 Hz tracks at 22,050 Hz (the medium and low sets: MUM/, MUL/)
sys.argv = [a for a in sys.argv if a not in ('--4bit', '--22k')]
main()
