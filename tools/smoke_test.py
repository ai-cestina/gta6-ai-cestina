"""Let the installer put the DLL and the bin into a new folder, load the DLL there without the game, check its log.

  python tools/smoke_test.py build/cs_hook.dll build/cs_ui.bin build/setup.exe [--game-data]

--game-data: fail if the DLL was built without the real game_sites.h.
"""
import ctypes, os, pathlib, subprocess, sys, tempfile, time

folder = pathlib.Path(tempfile.mkdtemp()) / "mods"
subprocess.run([pathlib.Path(sys.argv[3]).resolve(), "/install", folder], check=True, timeout=60)
for built in sys.argv[1:3]:
    if pathlib.Path(built).read_bytes() != (folder / pathlib.Path(built).name).read_bytes():
        sys.exit("the installer holds a different " + built)
dll = folder / "cs_hook.dll"
(folder / "cs_hook.ini").write_text("[debug]\nlog=1\n")  # turns the log on
ctypes.WinDLL(str(dll))
log = folder / "cs_hook.log"
text = ""
for _ in range(60):
    text = log.read_text("utf-8", "replace") if log.exists() else ""
    if "loaded " in text or "rejected " in text or "no usable" in text:
        break
    time.sleep(0.5)
print("\n".join(line.split(" from ")[0] for line in text.splitlines()), flush=True)
ok = "cs_hook started" in text and "loaded " in text and "rejected " not in text
if "--game-data" in sys.argv:
    ok = ok and "without game data" not in text
print("OK" if ok else "FAILED", flush=True)
os._exit(0 if ok else 1)  # the DLL keeps a thread running
