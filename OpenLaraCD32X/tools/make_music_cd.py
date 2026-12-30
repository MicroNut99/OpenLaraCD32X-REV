#!/usr/bin/env python3
"""make_music_cd.py - OpenLara32X_SDFX for the X series (X5, X7): the music disc for the Sega CD, a plain audio CD.

    python3 make_music_cd.py <music_map.txt> <soundtrack_wav> <out name without extension>
    python3 make_music_cd.py --check <cue> [<the CD32X game's cue>]

Writes <out>.bin + <out>.cue: 59 audio tracks (Red Book: 44,100 Hz, 16 bits, stereo), disc track N = game track N.  Track 1
is 4 s of silence, so that the numbers fit; a number that is not in the map is 4 s of silence too (the standard's shortest
track).  2 s of pause before each track, as on the OpenLara CD32X disc that runs on the console.  There is no data track:
the game is on the EverDrive's sdcard, and the disc plays in any CD player.
--check reads a disc back; with the game's cue it compares every audio track, sample for sample, with the game disc's."""
import os, re, sys, wave

SEC = 2352
PAUSE = 150                      # sectors (2 s)
SHORTEST = 300                   # sectors (4 s)
FIRST, LAST = 2, 59


def msf(n):
    return "%02d:%02d:%02d" % (n // 4500, n // 75 % 60, n % 75)


def read_map(path):
    t = {}
    for l in open(path, encoding="utf-8", errors="replace"):
        p = l.split("#")[0].split(None, 1)
        if len(p) == 2 and p[0].isdigit():
            t[int(p[0])] = p[1].strip()
    return t


def pcm(path):
    w = wave.open(path)
    if (w.getframerate(), w.getnchannels(), w.getsampwidth()) != (44100, 2, 2):
        sys.exit("*** %s: %d Hz, %d channels, %d bits - a CD needs 44,100 Hz, stereo, 16 bits" % (path, w.getframerate(), w.getnchannels(), 8 * w.getsampwidth()))
    return w.readframes(w.getnframes())


def make(mapfile, src, out):
    table = read_map(mapfile)
    files = sorted(f for f in os.listdir(src) if f.lower().endswith(".wav"))
    name = os.path.basename(out) + ".bin"
    cue = ['FILE "%s" BINARY' % name, "  TRACK 01 AUDIO", "    INDEX 01 00:00:00"]
    at = SHORTEST
    music = 0
    with open(out + ".bin", "wb") as f:
        f.write(bytes(SHORTEST * SEC))
        for t in range(FIRST, LAST + 1):
            d = b""
            if t in table:
                hits = [x for x in files if x.startswith(table[t])]
                if len(hits) != 1:
                    sys.exit("*** track %d: '%s' is %d files in %s" % (t, table[t], len(hits), src))
                d = pcm(os.path.join(src, hits[0]))
                music += 1
            n = max(SHORTEST, (len(d) + SEC - 1) // SEC)
            f.write(bytes(PAUSE * SEC))
            f.write(d)
            f.write(bytes(n * SEC - len(d)))
            cue += ["  TRACK %02d AUDIO" % t, "    INDEX 00 " + msf(at), "    INDEX 01 " + msf(at + PAUSE)]
            at += PAUSE + n
    with open(out + ".cue", "w", newline="\r\n") as f:
        f.write("\n".join(cue) + "\n")
    print("%s.bin: %d tracks, %d with music, %s of 80 minutes, %d MB" % (out, LAST, music, msf(at), at * SEC // 1000000))
    if at > 80 * 4500:
        sys.exit("*** longer than an 80 minute disc")


def tracks(cue):
    d = os.path.dirname(os.path.abspath(cue))
    t, cur, binf = {}, None, None
    for l in open(cue, encoding="utf-8", errors="replace"):
        m = re.match(r'\s*FILE\s+"([^"]+)"', l)
        if m:
            binf = os.path.join(d, m.group(1))
        m = re.match(r"\s*TRACK\s+(\d+)\s+(\S+)", l)
        if m:
            cur = int(m.group(1)); t[cur] = [m.group(2), None, None]
        m = re.match(r"\s*INDEX\s+(\d+)\s+(\d+):(\d+):(\d+)", l)
        if m:
            a, b, c, e = map(int, m.groups())
            t[cur][1 if a == 0 else 2] = (b * 60 + c) * 75 + e
    end = os.path.getsize(binf) // SEC
    r = {}
    for k in sorted(t):
        nxt = t.get(k + 1)
        r[k] = (t[k][0], t[k][2], (nxt[1] if nxt and nxt[1] is not None else nxt[2]) if nxt else end)
    return binf, r


def check(cue, game=None):
    b1, t1 = tracks(cue)
    f1 = open(b1, "rb")
    last = 0
    for k, (kind, a, e) in t1.items():
        if kind != "AUDIO" or e - a < SHORTEST or a < last:
            sys.exit("*** track %d: %s, %d sectors at %d" % (k, kind, e - a, a))
        last = e
    print("%s: %d audio tracks, in order, none under 4 s, %d sectors in the file" % (cue, len(t1), os.path.getsize(b1) // SEC))
    if not game:
        return
    b2, t2 = tracks(game)
    f2 = open(b2, "rb")
    same = 0
    for k in range(FIRST, LAST + 1):
        f1.seek(t1[k][1] * SEC); f2.seek(t2[k][1] * SEC)
        x = f1.read((t1[k][2] - t1[k][1]) * SEC).rstrip(b"\0"); y = f2.read((t2[k][2] - t2[k][1]) * SEC).rstrip(b"\0")
        if x == y:
            same += 1
        else:
            print("    track %d differs: %d and %d bytes of sound" % (k, len(x), len(y)))
    print("    %d of %d tracks the same, sample for sample, as %s" % (same, LAST - FIRST + 1, os.path.basename(game)))


if __name__ == "__main__":
    if len(sys.argv) >= 3 and sys.argv[1] == "--check":
        check(*sys.argv[2:4])
    elif len(sys.argv) == 4:
        make(*sys.argv[1:])
    else:
        sys.exit(__doc__)
