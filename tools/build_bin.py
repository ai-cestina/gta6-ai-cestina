"""Build build/cs_ui.bin from the texts folder.

  python tools/build_bin.py [version]     default: the VERSION variable, then git describe

The file is two LAR1 blocks: all texts by hash, then the double texts by key (see
texts.py). Header field 0Ch holds the offset of the second block.
"""
import os, re, struct, subprocess, sys
from texts import files, key, parse, rel, root


def unesc(s):
    return re.sub(r"\\([ntr\\])", lambda m: {"n": "\n", "t": "\t", "r": "\r", "\\": "\\"}[m[1]], s)


def lar(entries):
    table, blob = bytearray(), bytearray()
    for h, text in sorted(entries.items()):
        b = text.encode()
        table += struct.pack("<III", h, len(blob), len(b))
        blob += b + b"\0"
    return bytearray(b"LAR1" + struct.pack("<III", 1, len(entries), 0) + table + blob)


def main():
    version = sys.argv[1] if len(sys.argv) > 1 else os.environ.get("VERSION")
    if not version:
        r = subprocess.run(["git", "describe", "--tags", "--always", "--dirty"], cwd=root, capture_output=True, text=True)
        version = r.stdout.strip() or "dev"
    version = re.sub(r"^v(?=\d)", "", version)
    texts, more, count = {}, {}, 0

    def add(where, k, text):
        if k in where:
            sys.exit(f"{k:08X} is there twice")
        where[k] = text

    for path in files():
        rows, bad = parse(rel(path), path.read_bytes())
        if bad:
            sys.exit(f"{rel(path)} line {bad[0][0]} is damaged, run tools/check_texts.py")
        for _, ident, text in rows:
            h, _, k = ident.partition(" ")
            if k in ("", "default"):
                add(texts, int(h, 16), unesc(text))
            else:
                add(more, int(k, 16), unesc(text))
                count += 1
                # Marker: lets the hook log a double hash whose text did not match.
                more[key(int(h, 16), "\x01")] = h
    add(more, key(0, "\x02"), version)
    data = lar(texts)
    data += b"\0" * (-len(data) % 16)
    struct.pack_into("<I", data, 12, len(data))
    out = root / "build" / "cs_ui.bin"
    out.parent.mkdir(exist_ok=True)
    tmp = out.with_suffix(".tmp")
    tmp.write_bytes(data + lar(more))
    os.replace(tmp, out)
    print(f"build/cs_ui.bin: {len(texts)} texts, {count} double texts, version {version}")


main()
