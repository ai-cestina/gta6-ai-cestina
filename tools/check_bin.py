"""Check a cs_ui.bin the way the hook does, plus UTF-8 and the version.

  python tools/check_bin.py build/cs_ui.bin [expected version]
"""
import struct, sys


def key(h, text):  # FNV-1a over hash + text, as in the hook
    k = 0x811C9DC5
    for b in h.to_bytes(4, "little") + text.encode():
        k = ((k ^ b) * 0x01000193) & 0xFFFFFFFF
    return k


def block(data, name):
    if len(data) < 16 or data[:4] != b"LAR1":
        sys.exit(f"{name}: not a LAR1 block")
    version, count = struct.unpack_from("<II", data, 4)
    if version != 1 or 16 + count * 12 > len(data):
        sys.exit(f"{name}: bad version or truncated index")
    blob, out, last = 16 + count * 12, {}, -1
    for h, offset, length in struct.iter_unpack("<III", data[16:blob]):
        end = blob + offset + length
        if h <= last or end >= len(data) or data[end] != 0:
            sys.exit(f"{name}: bad entry {h:08X}")
        last = h
        out[h] = data[blob + offset:end].decode("utf-8")  # raises on broken text
    return out


def main():
    if len(sys.argv) not in (2, 3):
        sys.exit(__doc__)
    data = open(sys.argv[1], "rb").read()
    extra = struct.unpack_from("<I", data, 12)[0]
    if not 16 <= extra < len(data):
        sys.exit("no collision block")
    texts, more = block(data[:extra], "texts"), block(data[extra:], "collisions")
    version = more.get(key(0, "\x02"))
    if len(texts) < 500000:
        sys.exit(f"only {len(texts)} texts, expected at least 500000")
    if len(sys.argv) == 3 and version != sys.argv[2]:
        sys.exit(f"the bin has version {version}, expected {sys.argv[2]}")
    at, size = struct.unpack_from("<I", data, extra + 12)[0], (len(texts) + len(more) + 7) // 8
    if at and len(data) - at != size:
        sys.exit("the change flags have a wrong size")
    changed = f"{sum(b.bit_count() for b in data[at:])} changed" if at else "no change flags"
    print(f"OK: {len(texts)} texts, {len(more)} collision entries, version {version}, {changed}")


main()
