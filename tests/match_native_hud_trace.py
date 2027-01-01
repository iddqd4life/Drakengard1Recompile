"""Match private numeric native-hud-trace identities to known local PAL RU HUD FPK entries.
Does not export, decode or reproduce texture bytes. Only emits archive indices/size.
"""
import argparse
import re
import struct
from pathlib import Path


def word(data, i):
    return struct.unpack_from('<I', data, i)[0]


def fingerprint(data, entry, size):
    zim = memoryview(data)[entry:entry + size]
    if len(zim) < 0x160 or zim[:4] != b'wZIM':
        return None
    width, height = struct.unpack_from('<HH', zim, 0x2c)
    pixel_bytes = word(zim, 0x34)
    pal, pal_bytes = struct.unpack_from('<II', zim, 0x48)
    tex0 = struct.unpack_from('<Q', zim, 0x38)[0]
    psm = (tex0 >> 20) & 63
    bits = {19: 8, 20: 4}.get(psm)
    if not bits or not width or not height or pixel_bytes > 1024 * 1024:
        return None
    if tex0 >> 51 & 15 or tex0 >> 55 & 1 or tex0 >> 56 & 31:
        return None
    if pixel_bytes != (((width * height * bits + 7) // 8 + 15) & ~15):
        return None
    if pal_bytes != (64 if bits == 4 else 1024) or pal < 0x160 + pixel_bytes or pal + 0xa0 + pal_bytes > len(zim):
        return None
    h = 14695981039346656037
    for payload in (struct.pack('<HHB', width, height, bits), zim[0x160:0x160 + pixel_bytes], zim[pal+0xa0:pal+0xa0+pal_bytes]):
        for b in payload:
            h = ((h ^ b) * 1099511628211) & ((1 << 64) - 1)
    return h, width, height, bits


def inventory(iso):
    base = 1174858 * 2048
    with iso.open('rb') as f:
        f.seek(base)
        root = f.read(0x4800)
        if root[:4] != b'fpk\0' or word(root, 8) != 1125:
            raise ValueError('Unexpected PAL RU IMAGE.BIN revision')
        for archive in (1028, 1029, 1035, 1036, 1037, 1039, 1040):
            _, offset, size, _ = struct.unpack_from('<4I', root, 0x80 + archive * 16)
            if size > 16 * 1024 * 1024:
                raise ValueError('Unexpected HUD FPK size')
            f.seek(base + 0x4800 + offset)
            pack = f.read(size)
            if pack[:4] != b'fpk\0' or len(pack) != size or word(pack, 0xc) != 16:
                raise ValueError('Unexpected nested HUD FPK')
            count, table, data = word(pack, 8), word(pack, 0x10), word(pack, 0x28)
            if not (0 < count <= 4096 and 0x80 <= table <= data <= len(pack) and table + count * 16 <= data):
                raise ValueError('Invalid HUD FPK bounds')
            for i in range(count):
                _, rel, length, kind = struct.unpack_from('<4I', pack, table + i * 16)
                if kind != 0x007a696d or data + rel + length > len(pack):
                    raise ValueError('Invalid HUD sprite bounds')
                match = fingerprint(pack, data + rel, length)
                if match is None:
                    raise ValueError('Unexpected HUD sprite format')
                yield archive, i, *match


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--iso', type=Path, required=True)
    p.add_argument('--trace', type=Path)
    args = p.parse_args()
    ids = None
    if args.trace:
        ids = set()
        for line in args.trace.open(encoding='utf-8', errors='replace'):
            if '[native-hud-trace]' in line:
                match = re.search(r'\bid=([0-9a-f]{16})\b', line)
                if match:
                    ids.add(int(match.group(1), 16))
    matches = set()
    count = 0
    for archive, index, digest, width, height, bits in inventory(args.iso):
        count += 1
        if ids is not None and digest in ids:
            matches.add(digest)
            print(f'id={digest:016x} IMAGE.BIN[{archive}] entry={index} {width}x{height}/{bits}')
    print(f'Validated local asset identities: {count}')
    if ids is not None:
        print(f'Matched live IDs: {len(matches)}/{len(ids)}')
        for digest in sorted(ids - matches):
            print(f'Unmatched live id={digest:016x}')


if __name__ == '__main__':
    main()
