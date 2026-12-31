"""Read the texts folder. Used by build_bin.py and check_texts.py.

texts/<group>-<category>/<first two digits>/<table>.tsv   hash <TAB> text
texts/double-texts.tsv                                    hash <TAB> key <TAB> text

Dialogue lines whose order is known go first, as they are spoken in the game; the rest is
sorted by hash. The order does not matter for the build.

double-texts.tsv holds the hashes the game uses for two different texts. key is
FNV-1a(hash + English text); "default" is used when no key matches.
"""
import os, pathlib, re, subprocess

root = pathlib.Path(__file__).resolve().parent.parent
folder = root / "texts"
DOUBLE = "double-texts.tsv"
TAGS = re.compile(r"~[^~\s]*~")
HASH = re.compile(r"[0-9A-F]{8}")


def key(h, text):
    k = 0x811C9DC5
    for b in h.to_bytes(4, "little") + text.encode():
        k = ((k ^ b) * 0x01000193) & 0xFFFFFFFF
    return k


def parse(name, data):
    """Return ([(line number, id, text)], [(line number, problem)]). id is the hash, or "hash key"."""
    rows, bad = [], []
    try:
        lines = data.decode("utf-8").split("\n")
    except UnicodeDecodeError:
        return rows, [(1, "soubor není v UTF-8")]
    double = name == DOUBLE
    header = "hash\tkey\ttext" if double else "hash\ttext"
    if lines[0].lstrip("\ufeff").rstrip("\r") != header:
        bad.append((1, "chybí první řádek s názvy sloupců"))
    seen = set()
    for n, line in enumerate(lines[1:], 2):
        line = line.rstrip("\r")
        if not line:
            if n != len(lines):
                bad.append((n, "prázdný řádek"))
            continue
        cells = line.split("\t")
        if len(cells) != (3 if double else 2):
            bad.append((n, "mezi kódem a textem musí být právě jeden tabulátor"))
            continue
        if not HASH.fullmatch(cells[0]) or double and cells[1] != "default" and not HASH.fullmatch(cells[1]):
            bad.append((n, "poškozený kód na začátku řádku"))
            continue
        ident, text = " ".join(cells[:-1]), cells[-1]
        if ident in seen:
            bad.append((n, "řádek je v souboru dvakrát"))
        seen.add(ident)
        if not text.strip() and not double:  # one double text is empty in the game
            bad.append((n, "chybí text"))
        if re.search(r"[\x00-\x1f\x7f\ufffd]", text):
            bad.append((n, "neviditelný nebo poškozený znak"))
        rows.append((n, ident, text))
    return rows, bad


def files():
    return sorted(p for p in folder.rglob("*") if p.is_file())


def rel(path):
    return path.relative_to(folder).as_posix()


def version_name(given=None):
    """The version given, else the VERSION variable, else git describe. Without the v of a tag."""
    version = given or os.environ.get("VERSION")
    if not version:
        r = subprocess.run(["git", "describe", "--tags", "--always", "--dirty"], cwd=root, capture_output=True, text=True)
        version = r.stdout.strip() or "dev"
    return re.sub(r"^v(?=\d)", "", version)
