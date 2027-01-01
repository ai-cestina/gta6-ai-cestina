"""Build build/cs_ui.bin from the texts folder.

  python tools/build_bin.py [version]     default: the VERSION variable, then git describe

The file is two LAR1 blocks: all texts by hash, then the double texts by key (see
texts.py). Header field 0Ch holds the offset of the second block.

Field 0Ch of the second block holds the offset of the change flags at the end of the file, or 0:
one bit per entry, those of the first block first, lowest bit first. 1 = the text is new or
different since the last release (git tag). Without such a tag there are no flags.
"""
import os, re, struct, sys
from texts import files, files_of, key, last_release, parse, rel, root, version_name


def unesc(s):
    return re.sub(r"\\([ntr\\])", lambda m: {"n": "\n", "t": "\t", "r": "\r", "\\": "\\"}[m[1]], s)


def lar(entries):
    table, blob = bytearray(), bytearray()
    for h, text in sorted(entries.items()):
        b = text.encode()
        table += struct.pack("<III", h, len(blob), len(b))
        blob += b + b"\0"
    return bytearray(b"LAR1" + struct.pack("<III", 1, len(entries), 0) + table + blob)


def collect(named, strict=True):
    """(name, content) of files -> texts by hash, double texts by key, number of double texts."""
    texts, more, count = {}, {}, 0

    def add(where, k, text):
        if strict and k in where:
            sys.exit(f"{k:08X} is there twice")
        where[k] = text

    for name, content in named:
        rows, bad = parse(name, content)
        if strict and bad:
            sys.exit(f"{name} line {bad[0][0]} is damaged, run tools/check_texts.py")
        for _, ident, text in rows:
            h, _, k = ident.partition(" ")
            if k in ("", "default"):
                add(texts, int(h, 16), unesc(text))
            else:
                add(more, int(k, 16), unesc(text))
                count += 1
                # Marker: lets the hook log a double hash whose text did not match.
                more[key(int(h, 16), "\x01")] = h
    return texts, more, count


def flags(blocks, old):
    """One bit per entry in the order of the file, and the number of changed ones."""
    bits = [now[k] != before.get(k) for now, before in zip(blocks, old) for k in sorted(now)]
    out = bytearray((len(bits) + 7) // 8)
    for i, bit in enumerate(bits):
        out[i // 8] |= bit << i % 8
    return out, sum(bits)


def main():
    version = version_name(sys.argv[1] if len(sys.argv) > 1 else None)
    texts, more, count = collect((rel(p), p.read_bytes()) for p in files())
    release = last_release(version)
    if release:
        old = collect(files_of(release), strict=False)[:2]
    version_key = key(0, "\x02")
    if version_key in more:
        sys.exit(f"{version_key:08X} is there twice")
    more[version_key] = version
    data = lar(texts)
    data += b"\0" * (-len(data) % 16)
    struct.pack_into("<I", data, 12, len(data))
    out = root / "build" / "cs_ui.bin"
    out.parent.mkdir(exist_ok=True)
    tmp = out.with_suffix(".tmp")
    second, changed = lar(more), "no change flags, there is no earlier release tag"
    if release:
        old[1][version_key] = version
        tail, n = flags((texts, more), old)
        struct.pack_into("<I", second, 12, len(data) + len(second))
        second += tail
        changed = f"{n} changed since {release}"
    tmp.write_bytes(data + second)
    os.replace(tmp, out)
    print(f"build/cs_ui.bin: {len(texts)} texts, {count} double texts, version {version}, {changed}")


main()
