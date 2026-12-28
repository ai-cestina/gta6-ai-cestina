"""Check the texts folder, and list what changed since another commit.

  python tools/check_texts.py [base commit]

With a base commit, no line may appear or disappear and the ~tags~ must stay the same.
On GitHub the problems show up right at the changed lines.
"""
import os, subprocess, sys
from texts import DOUBLE, TAGS, files, parse, rel, root

ON_GITHUB = os.environ.get("GITHUB_ACTIONS") == "true"
errors = 0


def esc(s):
    return s.replace("%", "%25").replace("\r", "%0D").replace("\n", "%0A")


def error(name, line, text):
    global errors
    errors += 1
    if errors <= 200:
        print(f"::error file=texts/{name},line={line}::{esc(text)}" if ON_GITHUB else f"texts/{name}:{line}: {text}")


def git(*args):
    return subprocess.run(["git", *args], cwd=root, capture_output=True, check=True).stdout


def main():
    sys.stdout.reconfigure(encoding="utf-8")
    now, seen = {}, {}
    for path in files():
        name = rel(path)
        if path.suffix != ".tsv":
            error(name, 1, "do složky texts patří jen soubory .tsv")
            continue
        rows, bad = parse(name, path.read_bytes())
        for n, text in bad:
            error(name, n, text)
        now[name] = {ident: (n, text) for n, ident, text in rows}
        for n, ident, _ in rows:
            if ident.removesuffix(" default") in seen:
                error(name, n, f"{ident} už je v souboru {seen[ident.removesuffix(' default')]}")
            seen[ident.removesuffix(" default")] = name
    print(f"{len(now)} files, {len(seen)} texts")
    changes = []
    if len(sys.argv) > 1:
        base = sys.argv[1]
        if not git("ls-tree", base, "texts"):
            print("the base commit has no texts, nothing to compare")
        else:
            names = git("diff", "--name-only", "--no-renames", "-z", base, "--", "texts").decode().split("\0")
            for name in (n.removeprefix("texts/") for n in names if n.endswith(".tsv")):
                r = subprocess.run(["git", "show", f"{base}:texts/{name}"], cwd=root, capture_output=True)
                old = {i: t for _, i, t in parse(name, r.stdout)[0]} if r.returncode == 0 else {}
                new = now.get(name, {})
                for ident in old.keys() - new.keys():
                    error(name, 1, f"chybí řádek {ident}: {old[ident][:80]}")
                for ident, (n, text) in new.items():
                    if ident not in old:
                        error(name, n, f"nový řádek {ident}, přidávat řádky nejde")
                    elif old[ident] != text:
                        changes.append((name, n, old[ident], text))
                        if name == DOUBLE and not text.strip():
                            error(name, n, "chybí text")
                        if TAGS.findall(old[ident]) != TAGS.findall(text) or old[ident].count("~") != text.count("~"):
                            error(name, n, "značky mezi vlnovkami (~...~) musí zůstat stejné a ve stejném pořadí: "
                                  + " ".join(TAGS.findall(old[ident])))
            print(f"{len(changes)} changed texts")
            summary = os.environ.get("GITHUB_STEP_SUMMARY")
            if summary and changes:
                cell = lambda s: s.replace("&", "&amp;").replace("<", "&lt;").replace("|", "&#124;").replace("`", "&#96;").replace("~", "&#126;").replace("*", "&#42;").replace("[", "&#91;").replace("@", "&#64;")
                with open(summary, "a", encoding="utf-8") as f:
                    f.write(f"### Změněné texty: {len(changes)}\n\n| Soubor | Před | Po |\n|---|---|---|\n")
                    f.writelines(f"| {name}:{n} | {cell(a)} | {cell(b)} |\n" for name, n, a, b in changes[:500])
            for name, n, a, b in changes[:0 if ON_GITHUB else 50]:
                print(f"{name}:{n}\n  - {a}\n  + {b}")
    if errors:
        sys.exit(f"{errors} problems")
    print("OK")


main()
