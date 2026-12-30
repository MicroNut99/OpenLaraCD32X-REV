#!/usr/bin/env python3
"""ol_sd_rom.py [--x5 | --x7] <OpenLara.32x (make CD32X=1 SD=1)> <out .32x> <version text>
       ol_sd_rom.py --sav <OPENLARA.SAV>      an empty save file (192 KB, its mark at 0xF000)

OpenLara32X_SDFX: the engine as a cartridge for the Mega EverDrive PRO, started from its menu - no Sega CD, no boot
stack.  4 MB, the cart laid out as on the RAM cart: the game at 0 (under 384 KB), Caves' place at 0x080000, the level
slot at 0x200000.  Both are empty here: the cart's MCU fills them from the SD card while the game runs.

The header: "SEGA SSF" (the EverDrive's SSF mapper: its MCU and bank registers), the I/O field and no save RAM entry
as the SD probes that ran on the console (SDCard-DeepStorage, medpro/), and the ROM's end set to the game's own end,
so the 32X's boot ROM never reads into the sound core's window at 0x3FFC00 (a read there is a command).
--x5, --x7: the Mega EverDrive X series (SD=X5, SD=X7) - the header of the X7 probe that ran on the console: "J6CM" and the 32 KB
save RAM entry (the game does not use that RAM: its saves are OPENLARA.SAV)."""
import struct, sys

def main():
    if sys.argv[1] == '--sav':
        d = bytearray(0x30000)
        d[0xF000:0xF00E] = b'OLSV SAVE FILE'
        open(sys.argv[2], 'wb').write(d)
        return
    x = {'--x5': '_X5', '--x7': '_X7'}.get(sys.argv[1], '')
    src, dst, ver = sys.argv[2:5] if x else sys.argv[1:4]
    rom = bytearray(open(src, 'rb').read())
    end = len(rom.rstrip(b'\0'))
    if rom[0x100:0x104] != b'SEGA' or rom[0x3C0:0x3C8] != b'OpenLara':
        sys.exit('*** %s is not the OpenLara engine' % src)
    if end > 0x060000:
        sys.exit('*** the game is %d bytes: over 384 KB' % end)
    end = (end + 0xFFFF) & ~0xFFFF
    rom = rom[:end] + bytes(0x400000 - end)
    rom[0x100:0x110] = b'SEGA SSF        '
    name = ('OpenLara32X_SDFX' + x + ' ' + ver).encode()[:48].ljust(48)
    rom[0x120:0x150] = name
    rom[0x150:0x180] = name
    rom[0x190:0x1A0] = b'J6CM            ' if x else b'J6              '
    rom[0x1A0:0x1A8] = struct.pack('>2I', 0, end - 1)
    rom[0x1B0:0x1BC] = (b'RA\xF8\x20' + struct.pack('>2I', 0x200001, 0x207FFF)) if x else b' ' * 12
    s = 0
    for i in range(0x200, end, 2):
        s += rom[i] << 8 | rom[i + 1]
    rom[0x18E:0x190] = struct.pack('>H', s & 0xFFFF)
    open(dst, 'wb').write(rom)
    print('    %s: 4 MB, the game %d KB, "%s"' % (dst, end >> 10, name.decode().strip()))

main()
