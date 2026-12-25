#!/usr/bin/env python3
"""ol_sd_lint.py <src-md/m68k.elf> <src-md/ol_sd.o> - OpenLara32X_SDFX: no code of ol_sd.c may read the cart
(0x880000-0x9FFFFF as the 68000 sees it): it runs with RV = 1, where such a read never ends on the console
(SDCard-DeepStorage).  Looks in the LINKED program at every function of ol_sd.o: it must be in work RAM, and hold no
cart address - a string or table gcc put in .rodata, a library call.  Any one stops the build."""
import re, subprocess, sys
P = '/opt/toolchains/sega/m68k-elf/bin/m68k-elf-'
elf, obj = sys.argv[1:3]
out = lambda *a: subprocess.run([P + a[0], *a[1:]], capture_output=True, text=True, check=True).stdout
funcs = {l.split()[-1] for l in out('objdump', '-t', obj).splitlines() if re.search(r'\sF\s', l)}
bad, seen, cur = [], 0, None
for l in out('nm', elf).splitlines():
    f = l.split()
    if len(f) == 3 and f[2] in funcs and not 0xFF0000 <= int(f[0], 16) & 0xFFFFFF:
        bad.append('%s is not in work RAM (%s)' % (f[2], f[0]))
for l in out('objdump', '-D', '-j', '.data', elf).splitlines():
    m = re.match(r'^[0-9a-f]+ <(.+)>:', l)
    if m:
        cur = m.group(1) if m.group(1) in funcs else None
        seen += cur is not None
    elif cur and l.count('\t') >= 2:
        for a in re.findall(r'\b(?:0x)?((?:00)?(?:8[89]|9[0-9a-f])[0-9a-f]{4})\b', l.split('\t', 2)[2]):
            bad.append('%s: %s' % (cur, l.strip()))
if seen < 15 or seen != len(funcs):
    sys.exit('*** ol_sd_lint: %d of ol_sd.o\'s %d functions found in %s' % (seen, len(funcs), elf))
if bad:
    sys.exit('*** ol_sd_lint: code that runs with RV = 1 reads the cart:\n    ' + '\n    '.join(bad))
print('    ol_sd_lint: %d functions of ol_sd.c, all in work RAM, none reads the cart' % seen)

# the 32X side (a third argument: OpenLara.elf): sdParkSlave, where the slave waits with RV = 1 - in SDRAM, no call out
# of it, no cart address among its constants
if len(sys.argv) > 3:
    S = '/opt/toolchains/sega/sh-elf/bin/sh-elf-'
    so = lambda *a: subprocess.run([S + a[0], *a[1:]], capture_output=True, text=True, check=True).stdout
    addr = [int(l.split()[0], 16) for l in so('nm', sys.argv[3]).splitlines() if l.split()[-1] == '_sdParkSlave']
    if len(addr) != 1 or addr[0] >> 24 != 0x06:
        sys.exit('*** ol_sd_lint: sdParkSlave is not in SDRAM (%s)' % addr)
    bad = []
    for l in so('objdump', '-d', '--disassemble=_sdParkSlave', sys.argv[3]).splitlines():
        f = l.split('\t')
        if len(f) < 3:
            continue
        op = f[2].split()[0] if f[2].split() else ''
        if op in ('jsr', 'bsr', 'bsrf', 'jmp', 'braf', 'trapa'):
            bad.append(l.strip())
        m = re.search(r'!\s*([0-9a-f]+)', l)
        if m and (int(m.group(1), 16) & 0xDFFFFFFF) >> 24 in (0x02, 0x03):
            bad.append(l.strip())
    if bad:
        sys.exit('*** ol_sd_lint: sdParkSlave leaves SDRAM or names the cart:\n    ' + '\n    '.join(bad))
    print('    ol_sd_lint: sdParkSlave is in SDRAM (0x%08X), calls nothing, names no cart address' % addr[0])
