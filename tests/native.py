"""Exercise glibc/klib and AM-native with an isolated x86-64 disk."""
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

os.environ.update(SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy", mainargs="/bin/file-test")


def run(*args, cwd=None, timeout=120, env=None):
    r = subprocess.run(args, cwd=cwd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                       stdin=subprocess.DEVNULL, text=True, timeout=timeout, env=env)
    if r.returncode:
        raise RuntimeError(f"{args} rc={r.returncode}:\n{r.stdout[-1500:]}")
    return r.stdout


with tempfile.TemporaryDirectory(dir=".local-toolchain") as tmp:
    tmp = Path(tmp).resolve()
    run("make", "-s", "-C", "am-kernels/tests/klib-tests", "-j4", "ARCH=native", "image")
    print("glibc:", run("am-kernels/tests/klib-tests/build/klib-tests-native.elf").strip())
    # Link the exact same tests against our implementation on x86-64.
    run("gcc", "-O2", "-Wall", "-Werror", "-Wno-main", "-fno-builtin",
        "-D__ISA_NATIVE__", "-D__NATIVE_USE_KLIB__", '-DARCH_H="arch/native.h"',
        "-Iabstract-machine/am/include", "-Iabstract-machine/klib/include",
        "am-kernels/tests/klib-tests/main.c", "abstract-machine/klib/src/string.c",
        "abstract-machine/klib/src/stdio.c", "tests/native-trm.c", "-o", tmp/"klib")
    print("local:", run(tmp/"klib").strip())
    run("make", "-s", "-C", "navy-apps/tests/pal-io", "ISA=native", "app", "env")
    pal = run("navy-apps/tests/pal-io/build/pal-io-native", env={
        **os.environ, "LD_PRELOAD": str(Path("navy-apps/libs/libos/build/native.so").resolve())})
    assert "PAL MKF -> sprite -> RLE -> palette PASS" in pal
    print(pal.strip())
    run("make", "-s", "-C", "navy-apps/tests/file-test", "-j6", "ISA=am_native", "VME=1", "app")
    dst = tmp/"nanos-lite"
    shutil.copytree("nanos-lite", dst, ignore=shutil.ignore_patterns("build", "files.h"))
    (dst/"build").mkdir()
    elf = Path("navy-apps/tests/file-test/build/file-test-am_native").read_bytes()
    nums = Path("navy-apps/fsimg/share/files/num").read_bytes()
    (dst/"src/files.h").write_text(f'{{"/bin/file-test",{len(elf)},0}},\n'
                                  f'{{"/share/files/num",{len(nums)},{len(elf)}}},\n')
    disk = dst/"build/ramdisk.img"
    disk.write_bytes(elf+nums+bytes(-(len(elf)+len(nums)) % 512))
    os.environ["diskimg"] = str(disk)
    run("make", "-s", "-j6", "ARCH=native", "DISK=1", "image", cwd=dst)
    result = run("build/nanos-lite-native.elf", cwd=dst, timeout=10)
    print(result[-700:])
    assert "PASS!!!" in result
