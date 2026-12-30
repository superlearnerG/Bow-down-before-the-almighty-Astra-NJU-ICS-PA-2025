"""Build the image and C index together; aliases share bytes on disk."""
from pathlib import Path
import json
import os
import shutil
import sys

base = Path("fsimg")
Path("build").mkdir(exist_ok=True)
files = sorted(Path(d, name) for d, _, names in os.walk(base, followlinks=True)
               for name in names if not name.startswith("."))
locations = {}
with open("build/ramdisk.img.tmp", "wb") as data, open("build/ramdisk.h.tmp", "w") as index:
    for path in files:
        name = "/" + str(path.relative_to(base))
        if not path.is_file():
            raise ValueError(path)
        target = path.resolve()
        if not target.is_relative_to(Path.cwd().parent):
            raise ValueError(f"resource outside project: {path}")
        size = path.stat().st_size
        if target not in locations:
            locations[target] = data.tell()
            with path.open("rb") as f:
                if sys.argv[1] == "riscv32" and name.startswith(("/bin/", "/usr/bin/")):
                    ident = f.read(20)
                    if ident[:5] != b"\x7fELF\x01" or ident[18:20] != b"\xf3\x00":
                        raise ValueError(f"not RV32 ELF: {path}")
                    f.seek(0)
                shutil.copyfileobj(f, data)
        print(f"{{{json.dumps(name, ensure_ascii=False)}, {size}, {locations[target]}}},", file=index)
    data.write(bytes(-data.tell() % 512))
    print(f"ramdisk: {len(files)} files, {data.tell()} bytes")
for ext in ("img", "h"):
    os.replace(f"build/ramdisk.{ext}.tmp", f"build/ramdisk.{ext}")
