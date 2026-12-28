"""Load the DLL next to the bin, without the game, and check its log.

  python tools/smoke_test.py build/cs_hook.dll build/cs_ui.bin [--game-data]

--game-data: fail if the DLL was built without the real game_sites.h.
"""
import ctypes, os, pathlib, shutil, sys, tempfile, time

folder = pathlib.Path(tempfile.mkdtemp())
dll = shutil.copy(sys.argv[1], folder / "cs_hook.dll")
shutil.copy(sys.argv[2], folder / "cs_ui.bin")
(folder / "cs_log.txt").touch()  # turns the log on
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
