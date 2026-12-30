"""Rebuild the private Noble toolchain from the project cache or apt indexes."""
import hashlib
from pathlib import Path
import subprocess
import urllib.request

root = Path(__file__).resolve().parents[1] / ".local-toolchain"
cache = root / "debs"
cache.mkdir(parents=True, exist_ok=True)
packages = Path(__file__).with_name("packages.txt").read_text().split() + """
    bison flex libfl-dev libfl2 m4 libreadline-dev libreadline8t64 libncurses-dev
    libncurses6 libtinfo6 libsdl2-dev libsdl2-2.0-0 device-tree-compiler libfdt1
    gdb libbabeltrace1 libdebuginfod1t64 libipt2 libsource-highlight4t64
    libboost-regex1.83.0 libdw1t64 libelf1t64 scons cc65
""".split()
missing = [p for p in packages if not list(cache.glob(f"{p}_*.deb"))]
if missing:
    subprocess.run(["apt-get", "download", *missing], cwd=cache, check=True)
for name in packages:
    deb, = cache.glob(f"{name}_*.deb")
    subprocess.run(["dpkg-deb", "-x", deb, root/"root"], check=True)
tc = root / "root/usr"

def link(path, dest):
    if path.is_symlink():
        path.unlink()
    if not path.exists():
        path.symlink_to(dest)

for name, dest in (("cc", "gcc"), ("c++", "g++"), ("python", "/usr/bin/python3")):
    link(tc/"bin"/name, dest)
inc = root/"host-include"
inc.mkdir(exist_ok=True)
for name in "SDL2 readline ncurses.h curses.h ncursesw unctrl.h ncurses_dll.h term.h x86_64-linux-gnu".split():
    link(inc/name, "../root/usr/include/"+name)
link(tc/"include/SDL2/_real_SDL_config.h", "../x86_64-linux-gnu/SDL2/_real_SDL_config.h")
# AM is freestanding and never links glibc. Supply only the missing ABI
# stub header locally; Navy uses its own Newlib.
stub = tc/"riscv64-linux-gnu/include/gnu/stubs-ilp32.h"
if not stub.exists():
    stub.write_text("/* RV32 freestanding targets only. */\n")

# The source-count tests compare against a fixed upstream revision. Neither
# the downloaded ZIP nor the compiler installation belongs in the Git tree.
baseline = root/"nemu-ics2024.zip"
revision = "8e7a0fecc95b5b5d2c1f6be0ec1b703da93356c0"
if not baseline.exists():
    url = f"https://codeload.github.com/NJU-ProjectN/nemu/zip/{revision}"
    with urllib.request.urlopen(url, timeout=60) as response:
        data = response.read()
    if hashlib.sha256(data).hexdigest() != "425ffe5f087abd2ba429896e027b53ff53be0651c366f07927eba12511b72c3e":
        raise ValueError("Unexpected NEMU reference archive; check the upstream revision")
    baseline.write_bytes(data)
print(f"Prepared {len(packages)} packages under {tc}")
