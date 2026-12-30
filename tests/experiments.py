"""PA0/PA2/PA4 experiments. Use private headers, never edit the live build."""
from pathlib import Path
import re
import shlex
import shutil
import subprocess as sp
import tempfile


def run(*args, cwd=None, expected=0):
    result = sp.run(args, cwd=cwd, text=True, stdout=sp.PIPE, stderr=sp.STDOUT, timeout=60)
    if (result.returncode == 0) != (expected == 0):
        raise RuntimeError(f"{args}: {result.stdout[-1600:]}")
    return result.stdout


print(run("make", "-C", "tests/pa0", "-B"))
print(run("tests/pa0/hello"))
gdb = ["gdb", "-nx", "-batch", "-iex", "set auto-load off", "-iex", "set debuginfod enabled off",
       "-ex", "set disable-randomization off", "-ex", "break main", "-ex", "run",
       "-ex", "next", "-ex", "continue"]
print(run(*gdb, "tests/pa0/hello"))
p = "tests/pa0/readonly"
print(run("objdump", "-d", "--disassemble=main", p))
print(run("readelf", "-lW", p))
fault = run(*gdb, "-ex", "p/x p", "-ex", "x/i $pc", "-ex", "p $_siginfo.si_code",
            "-ex", "info proc mappings", p)
print("\n".join(line for line in fault.splitlines() if "0x" not in line or
                "readonly" in line or line.startswith(("=>", "$"))))
assert "SIGSEGV" in fault

commands = [shlex.split(s) for s in run("make", "-C", "nemu", "-nB", "app").splitlines()
            if s.startswith("gcc ") and " -c " in s and s.endswith(".c")]
assert commands
print("translation units:", len(commands))
with tempfile.TemporaryDirectory(dir=".local-toolchain") as tmp:
    work = Path(tmp).resolve()
    inc = work / "include"
    shutil.copytree("nemu/include", inc)
    def compile_all(fail=False):
        objects = []
        for i, command in enumerate(commands):
            obj = str(work / f"{i}.o")
            cmd = command[:command.index("-c")] + ["-c", command[-1], "-o", obj]
            cmd = [s.replace(str(Path("nemu/include").resolve()), str(inc)) for s in cmd]
            message = run(*cmd, cwd="nemu", expected=int(fail))
            if fail:
                assert "redefinition" in message
                print(message[:550])
                return
            objects.append(obj)
        exe = work/"nemu"
        run("g++", *objects, "-lreadline", "-ldl", "-lSDL2", "-o", exe)
        names = run("nm", "-a", exe)
        print("dummy count:", len(re.findall(r" [bBdD] dummy(?:\.\d+)?$", names, re.M)))
        for cmd, obj in zip(commands, objects):
            if " dummy" not in run("nm", obj):
                print("no dummy:", cmd[-1])

    for name in ("common.h", "debug.h"):
        print("Add tentative definition:", name)
        with (inc/name).open("a") as f:
            f.write("\nvolatile static int dummy;\n")
        compile_all()
    for name in ("common.h", "debug.h"):
        path = inc / name
        path.write_text(path.read_text().replace("static int dummy;", "static int dummy = 0;"))
    compile_all(True)
    shutil.copy("nemu/include/common.h", inc)
    shutil.copy("nemu/include/debug.h", inc)
    # Reproduce both header users in isolation, including a real external call.
    for unit in ("a", "b"):
        (work/f"{unit}.c").write_text('#include <cpu/ifetch.h>\n'
            f'unsigned {unit}(vaddr_t *p) {{return inst_fetch(p,4);}}\n')
    (work/"main.c").write_text('unsigned vaddr_ifetch(unsigned p,int n){return p;}\nint main(void){return 0;}\n')
    original = Path("nemu/include/cpu/ifetch.h").read_text()
    for modifier in ("static inline", "inline", "static", ""):
        (inc/"cpu/ifetch.h").write_text(original.replace("static inline", modifier))
        for opt in ("-O0", "-O2"):
            fail = not modifier or (modifier == "inline" and opt == "-O0")
            result = run("gcc", "-std=gnu11", opt, "-Iinclude", "a.c", "b.c", "main.c",
                         cwd=work, expected=int(fail))
            print(modifier or "(none)", opt, result.splitlines()[0:2] or "linked")
