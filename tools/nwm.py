"""Keep host X86-64 executables out of the RV32 filesystem image."""
from pathlib import Path
import os
import subprocess as sp
import sys

src = Path("navy-apps").resolve()
root = src/"build/nwm-root"
bins = root/"fsimg/bin"
bins.mkdir(parents=True, exist_ok=True)
for name in ("libs", "fsimg/share"):
    link = root/name
    if not link.is_symlink():
        link.symlink_to(os.path.relpath(src/name, link.parent))
for name in ("nwm", "nterm", "nslider", "nplayer", "pal", "onscripter"):
    app = src/"apps"/name
    sp.run(["make", "-s", "-j4", "-C", app, "ISA=native", "app"], check=True)
    link = bins/name
    if not link.is_symlink():
        link.symlink_to(os.path.relpath(app/f"build/{name}-native", bins))
sp.run(["make", "-s", "-j4", "-C", src/"libs/libam", "ISA=native", "archive"], check=True)
for name, app in (("typing-game", src.parent/"am-kernels/kernels/typing-game"),
                  ("fceux", src.parent/"fceux-am")):
    sp.run(["make", "-s", "-j4", "-C", app, "ISA=native", "app"], check=True,
           env={**os.environ, "LIBS":"libam", "AM_HOME":str(src)})
    link = bins/name
    if not link.is_symlink():
        link.symlink_to(os.path.relpath(app/f"build/{name}-native", bins))
sp.run(["make", "-s", "-C", src/"libs/libos", "ISA=native"], check=True)
env = {**os.environ, "NAVY_HOME": str(root), "LD_PRELOAD": str(root/"libs/libos/build/native.so")}
if "--test" in sys.argv:
    env.update(SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy")
    # Run only a fixed number of compositing frames during CI.
    env["NWM_TEST_FRAMES"] = "5"
os.execve(bins/"nwm", ["nwm"], env)
