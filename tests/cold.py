"""Fresh-directory build, reusing only the private compiler installation."""
from pathlib import Path
import os
import shutil
import subprocess
import tempfile

here = Path.cwd()
sources = ("Makefile", "pa", "nemu", "abstract-machine", "am-kernels",
           "navy-apps", "nanos-lite", "fceux-am", "tests")


def ignore(parent, names):
    skip = set(shutil.ignore_patterns("*.o", "*.d", "*.a", "*.so", "*.so.*",
                                      "__pycache__", "build", ".result")(parent, names))
    rel = Path(parent).relative_to(here)
    if rel == Path("nemu"):
        skip.update([".config", ".config.old"])
    if rel == Path("nemu/include"):
        skip.update(["config", "generated"])
    if rel == Path("navy-apps/fsimg"):
        skip.update(["bin", "usr"])
    if rel == Path("fceux-am/nes"):
        skip.add("gen")
    if rel == Path("fceux-am/nes/rom"):
        skip.add("relay.nes")
    if rel == Path("navy-apps/fsimg/share"):
        skip.update(["slides", "test", "games"])
    if rel == Path("nanos-lite/src"):
        skip.update(["files.h", "syscall.h"])
    if rel == Path("navy-apps/libs/libam/include"):
        skip.update(["am-origin.h", "amdev.h", "klib.h", "klib-macros.h"])
    return skip


with tempfile.TemporaryDirectory(dir=here/".local-toolchain") as tmp:
    root = Path(tmp)
    for src in sources:
        path = here/src
        if path.is_file():
            shutil.copy2(path, root/src)
        else:
            shutil.copytree(path, root/src, ignore=ignore, symlinks=True)
    (root/".local-toolchain").symlink_to(here/".local-toolchain")
    env = dict(PATH="/usr/bin:/bin", HOME=str(root), SDL_VIDEODRIVER="dummy",
               SDL_AUDIODRIVER="dummy", LC_ALL="C")
    with (here/"results/cold.log").open("w") as output:
        for cmd in (["./pa", "build", "mainargs=/bin/system-test"],
                    ["./pa", "nemu/build/riscv32-nemu-interpreter", "-b",
                     "nanos-lite/build/nanos-lite-riscv32-nemu.bin"]):
            subprocess.run(cmd, cwd=root, env=env, stdout=output, stderr=subprocess.STDOUT,
                           check=True, timeout=360)
    log = (here/"results/cold.log").read_text()
    assert "HIT GOOD TRAP" in log and "audio PASS" in log
    for name, resource in (("fceux-am/nes/rom/relay.nes", "nes/relay.nes"),
                           ("fceux-am/nes/relay/build/relay.mkf", "relay.mkf")):
        generated = (root/name).read_bytes()
        assert generated and (root/"navy-apps/fsimg/share/games"/resource).read_bytes() == generated
        if (here/name).exists():
            assert (here/name).read_bytes() == generated, name
    print("Fresh build + system-test + Neon Relay ROM and MKF PASS")
