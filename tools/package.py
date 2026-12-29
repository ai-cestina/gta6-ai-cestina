"""Make dist/: the ZIP and the installer for players, the separate files, cs_ui.version and the checksums.

  python tools/package.py v1.0.0 [--texts-only]

--texts-only: leave out the DLL and the installer, for builds without the game data.
cs_ui.version tells installed modules which texts are published (see "Aktualizace" in README.md).
"""
import hashlib, pathlib, shutil, struct, sys, zipfile
from texts import key


def pack_version(data):
    """The version text inside cs_ui.bin; the module compares it with cs_ui.version."""
    start = struct.unpack_from("<I", data, 12)[0]
    count = struct.unpack_from("<I", data, start + 8)[0]
    blob = start + 16 + count * 12
    for h, offset, length in struct.iter_unpack("<III", data[start + 16:blob]):
        if h == key(0, "\x02"):
            return data[blob + offset:blob + offset + length].decode()
    sys.exit("cs_ui.bin has no version")


root = pathlib.Path(__file__).resolve().parent.parent
dist = root / "dist"
dist.mkdir(exist_ok=True)
if any(dist.iterdir()):
    sys.exit("dist is not empty")
files = [root / "build/cs_hook.dll"] if "--texts-only" not in sys.argv else []
setup = root / "build/setup.exe"
files += [root / "build/cs_ui.bin", root / "README.md"]
with zipfile.ZipFile(dist / f"gta6-ai-cestina-{sys.argv[1]}.zip", "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
    for f in files:
        z.write(f, f.name)
for f in files[:-1]:
    shutil.copy(f, dist)
if "--texts-only" not in sys.argv:
    # Not in a ZIP and never "installer" in the name: launchers choose their file by the extension and the name.
    shutil.copy(setup, dist / f"gta6-ai-cestina-setup-{sys.argv[1]}.exe")
data = (dist / "cs_ui.bin").read_bytes()
(dist / "cs_ui.version").write_text(
    f"version={pack_version(data)}\nsize={len(data)}\nsha256={hashlib.sha256(data).hexdigest()}\n", "utf-8", newline="\n")
sums = [f"{hashlib.sha256(f.read_bytes()).hexdigest()}  {f.name}\n" for f in sorted(dist.iterdir())]
(dist / "SHA256SUMS.txt").write_text("".join(sums), "utf-8", newline="\n")
print("".join(sums), end="")
