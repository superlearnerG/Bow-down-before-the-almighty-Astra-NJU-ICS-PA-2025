"""Count hand-maintained NEMU C/headers without following links or builds."""
from pathlib import Path
import difflib
import zipfile


def valid(path):
    return path.suffix in (".c", ".h") and not set(path.parts) & {
        "build", "repo", "generated", "config"
    }


def count(label, files):
    print(f"{label}: {len(files)} files, {sum(map(len, files.values()))} lines, "
          f"{sum(bool(l.strip()) for lines in files.values() for l in lines)} nonblank")


root = Path("nemu")
now = {p.relative_to(root): p.read_bytes().splitlines() for p in root.rglob("*")
       if p.is_file() and valid(p)}
count("NEMU (current)", now)
with zipfile.ZipFile(".local-toolchain/nemu-ics2024.zip") as z:
    print("NJU-ProjectN/nemu ics2024", z.comment.decode())
    base = {Path(*Path(p).parts[1:]): z.read(p).splitlines() for p in z.namelist() if valid(Path(p))}
count("NEMU (upstream)", base)
plus = minus = 0
for p in sorted(set(now) | set(base)):
    diff = difflib.SequenceMatcher(None, base.get(p, []), now.get(p, []), autojunk=False)
    added = removed = 0
    for tag, a, b, c, d in diff.get_opcodes():
        if tag != "equal":
            added += d-c
            removed += b-a
    if added or removed:
        print(f"+{added:4} -{removed:4} {p}")
        plus += added
        minus += removed
print(f"all phases +{plus} -{minus}")
