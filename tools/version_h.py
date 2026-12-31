"""Write build/version.h, the version that Windows shows in the properties of cs_hook.dll.

  python tools/version_h.py [version]     default: the VERSION variable, then git describe

Only a release has numbers (1.2.3 becomes 1.2.3.0), any other build is 0.0.0.0 with its name as the text.
"""
import re, sys
from texts import root, version_name

version = re.sub(r"[^\w.: +-]", "_", version_name(sys.argv[1] if len(sys.argv) > 1 else None), flags=re.ASCII)
numbers = re.match(r"(\d{1,4})\.(\d{1,4})\.(\d{1,4})(?![\d.])", version)
out = root / "build" / "version.h"
out.parent.mkdir(exist_ok=True)
out.write_text(f"#define VERSION_NUMBERS {','.join(numbers.groups()) if numbers else '0,0,0'},0\n"
               f'#define VERSION_TEXT "{version}"\n', "ascii")
print(f"build/version.h: {version}")
