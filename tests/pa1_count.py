"""Rebuild a PA1-only functional slice without using a history or the live build."""
from pathlib import Path
import os
import shutil
import subprocess
import tempfile
import zipfile


def cut(s, first, after):
    begin = s.index(first)
    return s[:begin] + s[s.index(after, begin):]


def replace(path, before, after):
    s = path.read_text()
    assert before in s
    path.write_text(s.replace(before, after))


def count(root):
    files = [p for p in root.rglob("*") if p.suffix in (".c", ".h")]
    lines = [line for p in files for line in p.read_bytes().splitlines()]
    print(len(files), "files", len(lines), "lines", sum(bool(line.strip()) for line in lines), "nonblank")
    return len(lines)


with tempfile.TemporaryDirectory(dir=".local-toolchain") as tmp:
    with zipfile.ZipFile(".local-toolchain/nemu-ics2024.zip") as z:
        z.extractall(tmp)
    root = next(Path(tmp).resolve().iterdir())
    original = count(root)
    # Keep the original interpreter and device model. Only import the
    # expression, register, monitor and watchpoint logic used at PA1.
    for name in ("src/monitor/sdb/expr.c", "src/monitor/sdb/sdb.h", "src/monitor/sdb/sdb.c",
                 "src/monitor/sdb/watchpoint.c", "src/isa/riscv32/reg.c", "tools/gen-expr/gen-expr.c"):
        shutil.copyfile(Path("nemu")/name, root/name)
    sdb = root/"src/monitor/sdb/sdb.c"
    s = cut(sdb.read_text(), "static int cmd_attach", "static int cmd_help(char *args);")
    s = cut(s, "#ifdef CONFIG_HAS_KEYBOARD", "static struct {")
    s = cut(s, '  { "ring"', "};")
    sdb.write_text(s.replace("#include <cpu/difftest.h>\n", ""))
    reg = root/"src/isa/riscv32/reg.c"
    s = cut(reg.read_text(), '  printf("mepc ', "}\n")
    reg.write_text(cut(s, "#define CSR(field)", "  if (strcmp(s, \"pc\")"))
    replace(root/"src/monitor/monitor.c",
            '  Log("Exercise: Please remove me in the source code and compile NEMU again.");\n  assert(0);\n', "")
    replace(root/"src/cpu/cpu-exec.c", "#include <locale.h>",
            '#include <locale.h>\n#include "../monitor/sdb/sdb.h"')
    replace(root/"src/cpu/cpu-exec.c", "  IFDEF(CONFIG_DIFFTEST, difftest_step(_this->pc, dnpc));",
            "  IFDEF(CONFIG_DIFFTEST, difftest_step(_this->pc, dnpc));\n"
            "  if (nemu_state.state == NEMU_RUNNING) check_watchpoints();")
    replace(root/"include/memory/vaddr.h", "#define PAGE_SHIFT",
            "bool vaddr_peek(vaddr_t, word_t *);\n#define PAGE_SHIFT")
    with (root/"src/memory/vaddr.c").open("a") as f:
        f.write("\nbool vaddr_peek(vaddr_t a, word_t *out) {\n"
                "  if (!in_pmem(a) || a > PMEM_RIGHT - 3) return false;\n"
                "  *out = vaddr_read(a, 4);\n  return true;\n}\n")
    print("net addition", count(root)-original)
    (root/"configs/pa1_defconfig").write_text("# CONFIG_TRACE is not set\n# CONFIG_DEVICE is not set\n")
    with (root/"Kconfig").open("a") as f:
        f.write("\nconfig WATCHPOINT\n  bool\n  default y\n")
    # Avoid automatic tracking rules in the original Makefile.
    shutil.copyfile("nemu/scripts/native.mk", root/"scripts/native.mk")
    for command in (["make", "-s", "pa1_defconfig"], ["make", "-s", "-j6"],
                    ["build/riscv32-nemu-interpreter"]):
        proc = subprocess.run(command, cwd=root, env={**os.environ, "NEMU_HOME":str(root)},
                              input="w $pc\nsi\nd 0\np 3*4\nc\nq\n", text=True, capture_output=True, timeout=60)
        if proc.returncode:
            raise RuntimeError(proc.stderr[-1200:])
    assert all(mark in proc.stdout for mark in ("Watchpoint 0 triggered", "0x0000000c", "HIT GOOD TRAP"))
    print("PA1-only functional slice: watchpoint + expression + built-in image PASS")
