#!/usr/bin/env python3
"""ol_sfx_fx.py <folder with <LEVEL>.SND> <folder with the card's <LEVEL>.PKD>

OpenLara32X_SDFX V6: each level's sound effects as a bank for the Mega EverDrive PRO's sound core (fpga/doomsfx), written
beside the level as <LEVEL>.SFX.  The game copies it to the cart's second memory chip when the level comes and plays the
effects through the core's 6 voices (sfx.inc fxStart) in place of the 32X PWM mixer.

The bank (fpga/doomsfx/model/doomsfx.h): 16-bit words, big-endian - 'SB', the count n; n entries of the sound's first
word (32 bits, from the bank's start) and its length in samples (32 bits); then the samples, signed 16-bit mono.
Sound i is the level's sample i, as in the .SND and in the level file's PWM bank.

The samples are the game's own: 8-bit, 22,050 Hz (a few 11,025 Hz, doubled here).  A voice's place is 16.16, so a
sound holds 65,535 samples at most: a sound of more than 2.9 s is stored at 11,025 Hz, one of more than 5.8 s at
8,000 Hz.  Which, is decided by the sound's length in the level file's PWM bank (its bytes x 1000 // its rate, in ms),
because that is what the game can read: sfx.inc does the same sum and plays the sound at the matching pitch.
No level file, or one without a PWM bank: no .SFX (the PWM mixer plays that level).

AUDIO-1: a looping sound (mode 2 in the level's sound infos: waterfalls, lava, sand, the flood, the hum under water).  The
core's voices cannot loop, so its record is the sound over and over, 65,535 samples of it, with the first and the last
5,512 samples faded (equal power); sfx.inc fxLoop starts the record again that much before it ends."""
import io, os, struct, sys, wave
import numpy as np

OFS_COUNT, OFS_DATA, OFS_OFFSETS = 30, 164, 168


def read_snd(path):
    d = open(path, 'rb').read()
    if d[:4] != b'TSND':
        sys.exit('*** %s: not a TSND file' % path)
    n, ni = struct.unpack_from('<II', d, 4)
    p = 12 + 512 + ni * 8
    out = []
    for _ in range(n):
        ln, = struct.unpack_from('<I', d, p); p += 4
        out.append(d[p:p + ln]); p += ln
    return out


def loops(path):
    d = open(path, 'rb').read()
    n, ni = struct.unpack_from('<II', d, 4)
    used = set(m for m in struct.unpack_from('<256h', d, 12) if m >= 0)
    out = set()
    for i in used:
        s, vol, chance, flags = struct.unpack_from('<4H', d, 12 + 512 + 8 * i)
        if flags & 3 == 2:
            out.add(s)
    return out


FADE = 5512


def looped(y):
    z = np.resize(y, 65535).astype(np.float64)
    w = np.sin((np.arange(FADE) + 0.5) / FADE * np.pi / 2)
    z[:FADE] *= w
    z[-FADE:] *= w[::-1]
    return np.round(z).astype('>i2')


def decode(wavbytes):
    try:
        w = wave.open(io.BytesIO(wavbytes), 'rb')
    except Exception:
        return None, 0
    ch, width, rate = w.getnchannels(), w.getsampwidth(), w.getframerate()
    raw = w.readframes(w.getnframes())
    if width == 1:
        a = (np.frombuffer(raw, np.uint8).astype(np.float64) - 128) * 256
    elif width == 2:
        a = np.frombuffer(raw, '<i2').astype(np.float64)
    else:
        return None, rate
    if ch == 2:
        a = a[:len(a) // 2 * 2].reshape(-1, 2).mean(axis=1)
    return a, rate


def to_rate(a, src, dst):
    """src -> dst Hz: down through a windowed-sinc low-pass at 0.45 of the new rate, then by its place; up by its place"""
    if src == dst or not len(a):
        return a
    if dst < src:
        n = np.arange(-63, 64)
        h = np.sinc(2 * 0.45 * dst / src * n) * np.hamming(127)
        a = np.convolve(a, h / h.sum(), mode='same')
    m = max(1, int(round(len(a) * dst / src)))
    return np.interp(np.arange(m) * (src / dst), np.arange(len(a)), a)


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    snd_dir, out = sys.argv[1:]
    made = 0
    for name in sorted(os.listdir(out)):
        if not name.upper().endswith('.PKD'):
            continue
        snd = os.path.join(snd_dir, name[:-4] + '.SND')
        if not os.path.isfile(snd):
            print('    %-13s no .SND' % name)
            continue
        d = open(os.path.join(out, name), 'rb').read()
        count, = struct.unpack_from('>H', d, OFS_COUNT)
        base, table = struct.unpack_from('>II', d, OFS_DATA)
        if base + 8 > len(d) or d[base:base + 4] != b'SFXB':
            print('    %-13s no PWM bank in the level file - no .SFX' % name)
            continue
        prate, pcount = struct.unpack_from('>HH', d, base + 4)
        samples = read_snd(snd); lp = loops(snd)
        if len(samples) != count or pcount != count:
            sys.exit('*** %s: %d samples in the .SND, %d in the level, %d in its bank' % (name, len(samples), count, pcount))
        if count > 128:
            print('    %-13s %d sounds: more than the core can name (128) - no .SFX' % (name, count))
            continue
        ents, body, by = [], [], {22050: 0, 11025: 0, 8000: 0}
        pos = 2 + 4 * count                                  # the first sample's word
        for i in range(count):
            ofs, = struct.unpack_from('>i', d, table + 4 * i)
            a, src = decode(samples[i])
            if ofs < 0 or a is None or not len(a):
                ents.append((0, 0))
                continue
            plen, = struct.unpack_from('>I', d, base + ofs)
            ms = plen * 1000 // prate                        # (sfx.inc fxStart: the same sum)
            rate = 22050 if ms <= 2900 else 11025 if ms <= 5800 else 8000
            y = np.clip(np.round(to_rate(a, src, rate)), -32768, 32767).astype('>i2')
            if i in lp:
                y = looped(y)
            if len(y) > 65535:
                sys.exit('*** %s sound %d: %d samples at %d Hz' % (name, i, len(y), rate))
            by[rate] += 1
            ents.append((pos, len(y)))
            body.append(y.tobytes())
            pos += len(y)
        bank = struct.pack('>HH', 0x5342, count) + b''.join(struct.pack('>II', s, n) for s, n in ents) + b''.join(body)
        if len(bank) > 0x600000:
            sys.exit('*** %s: the bank is %d bytes (6 MB at most)' % (name, len(bank)))
        open(os.path.join(out, name[:-4] + '.SFX'), 'wb').write(bank)
        made += 1
        print('    %-13s %3d sounds (%d at 22,050 Hz, %d at 11,025, %d at 8,000; the PWM bank: %d Hz)  %.2f MB'
              % (name[:-4] + '.SFX', count, by[22050], by[11025], by[8000], prate, len(bank) / 1048576) + ('  %d looping' % len(lp) if lp else ''))
    print('    %d banks' % made)


if __name__ == "__main__":
    main()
