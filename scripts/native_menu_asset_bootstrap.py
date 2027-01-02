"""Prepare only the three pinned PAL RU menu visual packs from an owner's ISO.

No network, downloaded material, generated guest code, firmware, or game
execution. Decode the original 28E4C0/28E528/28DE60 archive container as bounded
host byte transfer; the native renderer still owns texture/geometry work.
Output is always under this checkout's ignored work/native-menu-assets/.
"""
import argparse
from contextlib import contextmanager
from dataclasses import dataclass
import hashlib
import os
from pathlib import Path
import stat
import struct
import sys

from intake import ROOT
from local_fingerprints import expected

ISO_SIZE = 4443832320
ELF_OFFSET = 287 * 2048
ELF_SIZE = 4873284
ROOT_BASE = 1174858 * 2048
ROOT_SIZE = 0x4800
ROOT_ROWS = 1125
ROOT_SHA256 = "9178448491ee8ce6bb7bff4b300324c0ce7b83bb80d50e4dc526d8b6e7899c2c"
ROOT_FNV = 0x588C77485C1154D8
CHUNK_MAX = 0x40000
MAX_STORED = 8 * 1024 * 1024
MAX_DECODED = 16 * 1024 * 1024
MAX_CACHE_BYTES = 32 * 1024 * 1024
MAX_CHUNK_STORED = CHUNK_MAX * 2


@dataclass(frozen=True)
class ArchiveSpec:
    relative: int
    stored: int
    decoded: int
    rows: int
    indexed: int
    sha256: str


# Same three visual menu archive identities as native_menu_assets.h. No other
# root selection is exposed: this is not a general ISO extraction utility.
SPECS = {
    1075: ArchiveSpec(931211264, 2688642, 6119904, 140, 135,
                      "63f7c95b942af70f39850f6860be3b7b005f50a0b711ee55a3dfe675c34212b7"),
    1024: ArchiveSpec(920238080, 4874055, 6877408, 234, 209,
                      "26fee4f8677323626653f1e3240ebfd995238d5511b02ff18d7845f5c5a17e00"),
    1000: ArchiveSpec(913156096, 6581662, 12744384, 690, 357,
                      "d5ea08530cb311d8fec8929c88b83f2470ea6f2b2fd5d54bfb31b9426b337bbb"),
}


def require(condition, message):
    if not condition:
        raise ValueError(message)


def fnv(data):
    h = 14695981039346656037
    for b in data:
        h = ((h ^ b) * 1099511628211) & 0xFFFFFFFFFFFFFFFF
    return h


def digest(data):
    return hashlib.sha256(data).hexdigest()


def is_sha(value):
    return isinstance(value, str) and len(value) == 64 and all(c in "0123456789abcdef" for c in value)


def read_extent(stream, offset, size, total):
    require(0 <= offset <= total and 0 <= size <= MAX_DECODED and size <= total - offset,
            "bounded input extent refused")
    stream.seek(offset)
    data = stream.read(size)
    require(len(data) == size, f"short input read at {offset:#x}")
    return data


def lz_decode(data, expected_size):
    """Bounded logical output of fn28DE60; no original eight-byte overcopy."""
    require(0 < len(data) <= MAX_CHUNK_STORED and 0 < expected_size <= CHUNK_MAX,
            "compressed chunk extent refused")
    ip = 0
    out = bytearray()
    n = len(data)

    def byte():
        nonlocal ip
        require(ip < n, "truncated compressed token")
        value = data[ip]
        ip += 1
        return value

    def literal(length):
        nonlocal ip
        require(length > 0 and length <= n - ip, "truncated literal")
        require(length <= expected_size - len(out), "literal output overflow")
        out.extend(data[ip:ip + length])
        ip += length

    def match(distance, length):
        require(0 < distance <= len(out), "invalid backreference")
        require(0 < length <= expected_size - len(out), "match output overflow")
        start = len(out) - distance
        if length <= distance:
            out.extend(out[start:start + length])
        else:
            pattern = out[start:]
            whole, rest = divmod(length, distance)
            out.extend(pattern * whole + pattern[:rest])

    def extension(base):
        value = base
        while True:
            b = byte()
            if b:
                require(value + b <= expected_size, "extended token overflow")
                return value + b
            value += 255
            require(value <= expected_size, "extended token overflow")

    # 28DE68..28DF10 optional initial literals; next token must be >=16.
    if data[0] >= 18:
        literal(byte() - 17)
        require(ip < n and data[ip] >= 16, "invalid first post-literal token")
    while True:
        token = byte()
        if token < 16:
            if token == 0:
                token = extension(15)
            literal(token + 3)
            token = byte()
            if token < 16:
                # 28DFF0..28E040 first-literal-run special distant match.
                match(0x801 + (token >> 2) + (byte() << 2), 3)
                trailing = data[ip - 2] & 3
                if trailing == 0:
                    continue
                literal(trailing)
                token = byte()
        # 28E0C0..28E334 match family. Match-next chains trailing literals.
        while True:
            if token >= 64:
                distance = 1 + ((token >> 2) & 7) + (byte() << 3)
                length = (token >> 5) + 1
            elif token >= 32:
                length = token & 31
                if length == 0:
                    length = extension(31)
                lo, hi = byte(), byte()
                distance = 1 + (lo >> 2) + (hi << 6)
                length += 2
            elif token >= 16:
                high = (token & 8) << 11
                length = token & 7
                if length == 0:
                    length = extension(7)
                lo, hi = byte(), byte()
                off = high + (lo >> 2) + (hi << 6)
                if off == 0:
                    require(length == 1 and ip == n, "invalid LZ end marker or trailing input")
                    require(len(out) == expected_size, "decoded chunk length mismatch")
                    return bytes(out)
                distance = 0x4000 + off
                length += 2
            else:
                distance = 1 + (token >> 2) + (byte() << 2)
                length = 2
            match(distance, length)
            trailing = data[ip - 2] & 3
            if trailing == 0:
                break
            literal(trailing)
            token = byte()


def decode_archive(data, stored, decoded):
    require(32 <= stored <= MAX_STORED and 0 < decoded <= MAX_DECODED and len(data) == stored,
            "archive stored/decoded extent mismatch")
    magic, check, decoded_size, stored_size, codec, chunk_max, count, tail = struct.unpack_from("<8I", data)
    require((magic, check, codec, tail) == (0x61335600, 0, 0x2B307A6C, 0), "archive magic/codec/header mismatch")
    require(decoded_size == decoded and stored_size == stored, "archive header sizes mismatch")
    require(chunk_max == CHUNK_MAX and count == (decoded + CHUNK_MAX - 1) // CHUNK_MAX,
            "unexpected block count/extent")
    p = 32
    out = bytearray()
    for i in range(count):
        require(p + 12 <= stored, "truncated chunk header")
        tag, zsize, rawsize = struct.unpack_from("<4sII", data, p)
        p += 12
        require(tag == (b"lz0l" if i == count - 1 else b"lz0c"), "chunk continuation mismatch")
        require(rawsize == min(CHUNK_MAX, decoded - len(out)) and 0 < zsize <= min(stored - p, MAX_CHUNK_STORED),
                "unexpected chunk size")
        try:
            out.extend(lz_decode(data[p:p + zsize], rawsize))
        except ValueError as exc:
            raise ValueError(f"chunk {i} at {p:#x}: {exc}") from exc
        p += zsize
    require(p == stored and len(out) == decoded, "archive chunk totals mismatch")
    return bytes(out)


def validate_pack(data, spec):
    # SHA is the revision proof; structural checks reject even a malformed test
    # pack whose test digest is deliberately set to its own bytes. Native code
    # additionally checks exact indexed texture metadata/content identities.
    require(0x80 <= len(data) == spec.decoded <= MAX_DECODED and digest(data) == spec.sha256,
            "decoded FPK size or SHA-256 mismatch")
    magic, _, rows, stride, table = struct.unpack_from("<5I", data)
    base = struct.unpack_from("<I", data, 0x28)[0]
    require(magic == 0x006B7066 and stride == 16 and rows == spec.rows and 0 < rows <= 4096 and
            0x80 <= table <= base <= len(data) and rows * 16 <= base - table,
            "decoded FPK table mismatch")
    ranges = []
    indexed = 0
    for i in range(rows):
        tag, relative, size, kind = struct.unpack_from("<4I", data, table + i * 16)
        require(relative <= len(data) - base and size <= len(data) - base - relative, "decoded FPK row bounds")
        if size:
            start = base + relative
            ranges.append((start, start + size, kind, tag))
            if kind == 0x007A696D:
                require(tag == 0, "decoded indexed FPK row tag")
                indexed += 1
    require(indexed == spec.indexed, "decoded indexed FPK row count mismatch")
    ranges.sort()
    for a, b in zip(ranges, ranges[1:]):
        require(b[0] >= a[1] or a == b, "decoded FPK rows overlap")


def is_reparse(info):
    return stat.S_ISLNK(info.st_mode) or bool(getattr(info, "st_file_attributes", 0) & getattr(stat, "FILE_ATTRIBUTE_REPARSE_POINT", 0x400))


def identity(info):
    return info.st_dev, info.st_ino


def snapshot(info):
    return (*identity(info), info.st_size, info.st_mtime_ns, info.st_nlink)


def real_directory(path, *, create=False):
    try:
        info = path.lstat()
    except FileNotFoundError:
        require(create, f"required local directory missing: {path.name}")
        path.mkdir(mode=0o700, exist_ok=False)
        info = path.lstat()
    require(stat.S_ISDIR(info.st_mode) and not is_reparse(info) and path.resolve(strict=True) == path.absolute(),
            f"unsafe local directory: {path.name}")
    return path


@contextmanager
def open_regular(path, size, *, cache=False):
    before = path.lstat()
    require(stat.S_ISREG(before.st_mode) and not is_reparse(before) and before.st_size == size and
            (not cache or before.st_nlink == 1), f"unsafe or wrong-sized local file: {path.name}")
    flags = os.O_RDONLY | getattr(os, "O_BINARY", 0) | getattr(os, "O_NOFOLLOW", 0)
    with os.fdopen(os.open(path, flags), "rb") as stream:
        require(snapshot(os.fstat(stream.fileno())) == snapshot(before), "input changed before open")
        yield stream
        after = path.lstat()
        require(not is_reparse(after) and snapshot(after) == snapshot(before) == snapshot(os.fstat(stream.fileno())),
                "input changed while reading")


def hash_stream(stream, size):
    h = hashlib.sha256()
    stream.seek(0)
    remaining = size
    while remaining:
        chunk = stream.read(min(remaining, 1024 * 1024))
        require(bool(chunk), "short input while hashing")
        remaining -= len(chunk)
        h.update(chunk)
    require(not stream.read(1), "input exceeds verified length")
    return h.hexdigest()


def authenticate_disc(stream, iso_sha, elf_sha):
    require(is_sha(iso_sha) and is_sha(elf_sha) and hash_stream(stream, ISO_SIZE) == iso_sha,
            "wrong completed ISO SHA-256 for PAL profile")
    require(digest(read_extent(stream, ELF_OFFSET, ELF_SIZE, ISO_SIZE)) == elf_sha,
            "ISO boot ELF extent does not match verified profile")
    header = read_extent(stream, ROOT_BASE, ROOT_SIZE, ISO_SIZE)
    require(digest(header) == ROOT_SHA256 and fnv(header) == ROOT_FNV and
            struct.unpack_from("<I", header)[0] == 0x006B7066 and
            struct.unpack_from("<I", header, 8)[0] == ROOT_ROWS, "IMAGE.BIN root revision mismatch")
    require(0x80 + ROOT_ROWS * 16 <= ROOT_SIZE and sum(s.decoded for s in SPECS.values()) <= MAX_CACHE_BYTES,
            "pinned menu root/cache bounds invalid")
    for root, spec in SPECS.items():
        require(0 <= root < ROOT_ROWS and 32 <= spec.stored <= MAX_STORED and 0 < spec.decoded <= MAX_DECODED and
                is_sha(spec.sha256), "pinned visual archive extent invalid")
        offset = ROOT_BASE + ROOT_SIZE + spec.relative
        require(spec.relative >= 0 and offset <= ISO_SIZE and spec.stored <= ISO_SIZE - offset and
                struct.unpack_from("<4I", header, 0x80 + root * 16) ==
                (0, spec.relative, spec.stored, spec.decoded), f"root {root} row mismatch")


def decode_root(stream, spec):
    packed = read_extent(stream, ROOT_BASE + ROOT_SIZE + spec.relative, spec.stored, ISO_SIZE)
    data = decode_archive(packed, spec.stored, spec.decoded)
    validate_pack(data, spec)
    return data


def cache_inventory(cache):
    wanted = {f"root{root}.fpk" for root in SPECS}
    found = set()
    for entry in cache.iterdir():
        require(entry.name in wanted and entry.name not in found, "unexpected file in local visual cache")
        found.add(entry.name)
    return found


def read_cache(path, spec):
    with open_regular(path, spec.decoded, cache=True) as stream:
        data = read_extent(stream, 0, spec.decoded, spec.decoded)
        validate_pack(data, spec)
    return data


def install_cache(path, spec, data):
    """Same-directory exclusive temporary + no-clobber atomic hard link."""
    validate_pack(data, spec)
    real_directory(path.parent)
    temp = path.with_suffix(".fpk.part")
    own = None
    try:
        with temp.open("xb") as stream:
            own = identity(os.fstat(stream.fileno()))
            stream.write(data)
            stream.flush()
            os.fsync(stream.fileno())
        read_cache(temp, spec)
        real_directory(path.parent)
        info = temp.lstat()
        require(not is_reparse(info) and stat.S_ISREG(info.st_mode) and identity(info) == own and
                info.st_nlink == 1 and info.st_size == spec.decoded, "temporary cache ownership changed before install")
        # Unlike rename on POSIX, link cannot replace an existing destination.
        if os.link in os.supports_follow_symlinks:
            os.link(temp, path, follow_symlinks=False)
        else:
            os.link(temp, path)  # Windows: verified regular non-reparse source
        installed = path.lstat()
        require(not is_reparse(installed) and identity(installed) == own and installed.st_nlink == 2,
                "installed cache file identity changed")
    finally:
        if own is not None:
            real_directory(temp.parent)
            info = temp.lstat()
            require(not is_reparse(info) and stat.S_ISREG(info.st_mode) and identity(info) == own,
                    "temporary cache ownership changed")
            temp.unlink()
    read_cache(path, spec)


def prepare_local_menu_assets(project_root, disc, elf):
    """Return exact validated visual pack paths; never writes outside work/."""
    project = Path(project_root).resolve(strict=True)
    work = real_directory(project / "work")
    local = real_directory(work / "local_input")
    elf = Path(elf).absolute()
    require(elf == local / "boot.elf", "menu asset bootstrap requires the local verified boot.elf")
    iso_sha, elf_sha = expected("iso"), expected("elf")
    require(is_sha(iso_sha) and is_sha(elf_sha), "invalid PAL fingerprint pins")
    with open_regular(elf, ELF_SIZE) as stream:
        require(hash_stream(stream, ELF_SIZE) == elf_sha, "wrong local boot ELF SHA-256")
    disc = Path(disc).resolve(strict=True)
    require(disc.suffix.lower() == ".iso", "menu asset bootstrap requires an explicit ISO")
    decoded = {}
    with open_regular(disc, ISO_SIZE) as stream:
        authenticate_disc(stream, iso_sha, elf_sha)
        cache = real_directory(real_directory(work / "native-menu-assets", create=True) / iso_sha, create=True)
        found = cache_inventory(cache)
        paths = {root: cache / f"root{root}.fpk" for root in SPECS}
        for root, spec in SPECS.items():
            path = paths[root]
            if path.name in found:
                read_cache(path, spec)
            else:
                decoded[root] = decode_root(stream, spec)
    # The source descriptor has been checked unchanged before any installation.
    # Only complete validated archives are installed, never overwritten.
    for root, data in decoded.items():
        install_cache(paths[root], SPECS[root], data)
    real_directory(cache)
    require(cache_inventory(cache) == {p.name for p in paths.values()}, "incomplete local visual cache")
    for root, spec in SPECS.items():
        read_cache(paths[root], spec)
    return paths


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--input-complete", action="store_true")
    parser.add_argument("--disc", type=Path, required=True)
    args = parser.parse_args(argv)
    if not args.input_complete:
        parser.error("--input-complete is required before accessing the local ISO")
    try:
        paths = prepare_local_menu_assets(ROOT, args.disc, ROOT / "work/local_input/boot.elf")
        print("Prepared authenticated local visual roots:", ", ".join(str(root) for root in paths))
        return 0
    except (OSError, ValueError, struct.error) as error:
        print(f"Local menu bootstrap refused: {error}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main())
