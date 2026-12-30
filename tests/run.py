"""Run from ./pa test[-full]. All interactive workloads have bounded execution."""
import hashlib
import os
from pathlib import Path
import re
import shutil
import subprocess as sp
import sys
import tempfile
from PIL import Image, ImageChops

if not __debug__:
    sys.exit("Do not use python -O: verification requires assertions")
full = sys.argv[1:] == ["test-full"]
game_only = sys.argv[1:] == ["test-game"]
os.environ.update(SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy", LC_ALL="C")
os.environ.pop("diskimg", None)
os.environ.pop("NEMU_NO_IRQ", None)
os.environ.pop("NEMU_RTC_IPUS", None)
out = Path("results")
out.mkdir(exist_ok=True)
summary = out/("game-summary.txt" if game_only else "summary.txt")
summary.write_text("")
nemu = "nemu/build/riscv32-nemu-interpreter"
ref = "nemu/tools/spike-diff/build/riscv32-spike-so"
arch = "riscv32-nemu"
kernel = Path(f"nanos-lite/build/nanos-lite-{arch}.bin")
ansi = re.compile(r"\x1b\[[0-9;]*m")


def passed(message):
    with summary.open("a") as f:
        print("PASS", message, file=f)
    print("PASS", message, flush=True)


def run(name, *args, stdin="", timeout=45, env=None, status=0):
    result = sp.run(args, input=stdin, capture_output=True, text=True, errors="replace",
                    timeout=timeout, env={**os.environ, **(env or {})})
    text = ansi.sub("", result.stdout + "\n--- stderr / guest serial ---\n" + result.stderr)
    (out/f"{name}.log").write_text(text)
    if result.returncode != status:
        raise RuntimeError(f"{name}: exit {result.returncode}, see results/{name}.log\n{text[-1100:]}")
    return text


def guest(name, img=None, commands="", diff=False, options=(), **kwargs):
    args = [nemu, *options]
    if diff:
        args.extend(["--diff", ref])
    if not commands:
        args.append("-b")
    if img:
        args.append(img)
    text = run(name, *args, stdin=commands, **kwargs)
    assert not any(s in text for s in ("HIT BAD TRAP", "ABORT", "system panic", "Assertion fail")), name
    if not commands:
        assert "HIT GOOD TRAP" in text, name
    if diff:
        assert "Differential testing: ON" in text, name
    return text


def make(name, path, *args, timeout=120):
    return run(name, "make", "-s", "-C", path, "ARCH="+arch, *args, timeout=timeout)


def am(path, app, arg=""):
    make("build-"+app, path, "insert-arg", "mainargs="+arg)
    return Path(path)/"build"/f"{app}-{arch}.bin"


def debugger():
    guest("builtin")
    cmd = ("p 08 + 2 * 3\np --1\np 0 && (1/0)\np 0 && *0\np *( $pc + 16 )\n"
           "p (1==1) && ($0!=$pc)\np 1/0\np 4+\np *0\np $bogus\np (1+2\n"
           "x 2 $pc\nx 1 0\ninfo r\nw $t0\nw $pc\nc\ninfo w\nd 0\nd 1\n"
           "w *0x80000010\nc\nd 1\ninfo w\nring\nc\nq\n")
    log = guest("monitor", commands=cmd)
    assert re.findall(r"^0x(\w+)$", log, re.M) == [f"{n:08x}" for n in (14,1,0,0,0xdeadbeef,1)]
    assert log.count("Invalid expression") == 5 and "0x80000004: 0x00028823" in log
    assert log.count("triggered") == 3 and "new value = 0xdeadbe00" in log
    assert "No watchpoints." in log and "HIT GOOD TRAP" in log
    log = guest("wp-pool", commands="w $pc\n"*33+"d 12\nw $pc\nsi\nq\n")
    assert log.count("triggered") == 32 and "No free watchpoint" in log
    with tempfile.TemporaryDirectory(dir=out) as work:
        snapshot = Path(work)/"state"
        cmd = (f"detach\nsi\nsave {snapshot}\nsi\np *0x80000010\nload {snapshot}\n"
               "p *0x80000010\np $pc\nattach\nc\nq\n")
        log = guest("snapshot", commands=cmd, diff=True)
        assert "DiffTest attached" in log and "HIT GOOD TRAP" in log
        assert re.findall(r"^0x(\w+)$", log, re.M) == ["deadbe00", "deadbeef", "80000004"]
        bad = Path(work)/"bad.bin"
        bad.write_bytes(bytes(8))
        log = run("invalid", nemu, "-b", bad, status=1)
        assert "ABORT" in log and "--> 0x80000000:" in log
    passed("SDB, invalid input, 32 watchpoints, ring, snapshot, Spike detach/attach")
    make("build-generator", "nemu/tools/gen-expr")
    n = 10000 if full else 500
    cases = run("oracle", "nemu/tools/gen-expr/build/gen-expr", str(n), "2025").split("---")[0].strip()
    items = [l.split(" ", 1) for l in cases.splitlines()]
    log = guest("expressions", commands="".join(f"p {x}\n" for _, x in items)+"q\n", timeout=120)
    values = [int(x, 16) for x in re.findall(r"^0x(\w+)$", log, re.M)]
    assert len(items) == n and values == [int(v) for v, _ in items]
    passed(f"{n}/{n} unsigned expressions vs GCC (seed 2025)")


def cpu():
    for name, path, count in [("cpu", "am-kernels/tests/cpu-tests", 35),
                               ("isa", "riscv-tests-am", 46)]:
        result = make(name, path, "run", timeout=240)
        cases = re.findall(r"^\[\s*([-\w]+)\] PASS$", result, re.M)
        assert "FAIL" not in result and len(set(cases)) == count, (name, cases)
        assert result.count("HIT GOOD TRAP") == count
        passed(f"{path}: {count}/{count} GOOD TRAP")
        if full:
            for case in cases:
                image = Path(path)/"build"/f"{case}-{arch}.bin"
                guest(f"spike-{name}-{case}", image, diff=True)
            passed(f"Spike differential: {count}/{count} {name}")
    image = Path(f"am-kernels/tests/cpu-tests/build/recursion-{arch}.bin")
    trace = out/"recursion.trace"
    guest("ftrace", image, options=["-e", image.with_suffix(".elf"), "-l", trace])
    log = trace.read_text()
    assert "mtrace R4" in log and "call [main]" in log and "ret [" in log and "auipc" in log
    passed("Capstone itrace + mtrace + ELF ftrace")


def screen(name, min_colors=2):
    ppm = out/f"{name}.ppm"
    im = Image.open(ppm).convert("RGB")
    ppm.unlink()
    assert im.size == (400, 300) and len(im.getcolors(120000)) >= min_colors, name
    im.save(out/f"{name}.png")
    return im


def bare_metal():
    image = am("am-kernels/kernels/hello", "hello", "hello-2025")
    log = guest("hello", image, options=["-l", out/"hello.trace"])
    assert "mainargs = 'hello-2025'" in log and "dtrace serial" in (out/"hello.trace").read_text()
    assert "klib PASS" in guest("klib", am("am-kernels/tests/klib-tests", "klib-tests"))
    guest("alu", am("am-kernels/tests/alu-tests", "alutest"))
    assert "MicroBench PASS" in guest("microbench", am("am-kernels/benchmarks/microbench","microbench","test"))
    passed("AM hello, dtrace, klib, alu-tests, MicroBench test")
    log = guest("yield-os", am("am-kernels/kernels/yield-os", "yield-os"),
                "si 10000000\nq\n", env={"NEMU_NO_IRQ":"1"}, options=["-l",out/"yield.trace"])
    assert "ABABAB" in log and "etrace" in (out/"yield.trace").read_text()
    def amtest(arg):
        return am("am-kernels/tests/am-tests", "amtest", arg)
    assert guest("am-hello", amtest("h")).count("Hello, AM World") == 10
    log = guest("am-devices", amtest("d"), "si 140000000\nq\n",
                env={"diskimg":str(Path("navy-apps/build/ramdisk.img").resolve())})
    assert "Test End!" in log and "Screen size: 400 x 300" in log
    log = guest("am-keys", amtest("k"), "key A\nsi 1500000\nq\n")
    assert re.search(r"A \(\d+\) DOWN", log) and re.search(r"A \(\d+\) UP", log)
    guest("am-video", amtest("v"), "si 30000000\nscreen results/display.ppm\nq\n")
    screen("display", 100)
    log = guest("am-irq", amtest("i"), "si 115000000\nq\n")
    assert re.search("t{2,}yt+",log)
    passed("AM keyboard down/up, VGA, yield-os, IRQ and etrace")
    if full:
        log = guest("am-rtc", amtest("t"), "si 300000000\nq\n", timeout=30)
        assert "(1 second)" in log and "(2 seconds)" in log
        image = am("am-kernels/kernels/typing-game", "typing-game")
        log = guest("typing", image, "si 14000000\nkey A B C D E F G H I J K L M N O P Q R S T U V W X Y Z\n"
                    "si 10000000\nscreen results/typing.ppm\nkey ESCAPE\nc\nq\n")
        assert "HIT GOOD TRAP" in log and re.search(r"Hit: [1-9]", log)
        screen("typing")
        passed("AM clock and typing-game keyboard hit/ESC")


def kernel_image(arg):
    # objcopy reconstructs the unpatched image from ELF. Never rewrite the
    # normal boot image just to run an individual test.
    dst = out/"guest.bin"
    run("objcopy", "riscv64-linux-gnu-objcopy", "-S", "--set-section-flags", ".bss=alloc,contents",
        "-O", "binary", kernel.with_suffix(".elf"), dst)
    run("insert", "python3", "abstract-machine/tools/insert-arg.py", dst, "64",
        "the_insert-arg_rule_in_Makefile_will_insert_mainargs_here", arg)
    return dst


def system():
    log = guest("dummy", kernel_image("trace:/bin/dummy"))
    assert "strace 1 yield" in log and "strace 1 exit" in log
    assert "PASS!!!" in guest("file-test", kernel_image("/bin/file-test"))
    log = guest("cpp-test", kernel_image("/bin/cpp-test"))
    assert log.index("Hello, Project-N!") < log.index("Hello world!") < log.index("Goodbye, Project-N!")
    log = guest("exec-test", kernel_image("/bin/exec-test"), "si 48000000\nq\n")
    nums = [int(i) for i in re.findall(r"argv\[1\] = (\d+)\n", log)]
    assert len(nums) >= 20 and nums == list(range(1, len(nums)+1))
    passed(f"Navy dummy, strace, file-test, C++ lifecycle, {len(nums)} consecutive execs")
    log = guest("system-test", kernel_image("/bin/system-test"), "c\nscreen results/palette.ppm\nq\n", diff=True)
    assert log.count(" PASS") == 2 and "HIT GOOD TRAP" in log and "timer 1 pid=1" in log
    im = screen("palette", 3)
    assert im.getpixel((160,120)) == (255,0,0) and im.getpixel((167,120)) == (1,2,3)
    passed("Spike + Sv32 + IRQ + argv/env + heap + fd + 8-bit palette + SDL audio")
    assert "mixer PASS" in guest("mixer", kernel_image("/bin/mixer-test"))
    log = guest("pal-io", kernel_image("/bin/pal-io"), "c\nscreen results/pal-io.ppm\nq\n")
    assert "PAL MKF -> sprite -> RLE -> palette PASS" in log and "HIT GOOD TRAP" in log
    im = screen("pal-io", 4)
    assert [im.getpixel((x,56)) for x in range(44,48)] == [
        (0,0,0),(255,0,0),(0,255,0),(0,0,255)]
    assert im.getpixel((45,57)) == (0,0,255)
    passed("PAL engine MKF read, sprite lookup, RLE, palette to framebuffer (synthetic fixture)")
    log = guest("bird-io", kernel_image("/bin/bird-io"), "c\nscreen results/bird-io.ppm\nq\n")
    assert "framebuffer and WAV PASS" in log and "HIT GOOD TRAP" in log
    im = screen("bird-io")
    assert im.getbbox() == (162,121,165,123) and im.getpixel((162,121)) == (1,2,3)
    passed("Bird sprite/atlas and sound adapters (synthetic fixture)")
    log = guest("timer", kernel_image("/bin/timer-test"))
    times = [int(t) for t in re.findall(r"timer \d: (\d+) ms", log)]
    assert len(times) == 4 and all(0 <= t-500*i < 100 for i,t in enumerate(times,1))
    passed(f"WAV, PNG, two OGG channels + looping; NDL times {times} ms")
    log = guest("event", kernel_image("/bin/event-test"), "key A\nsi 8500000\nq\n")
    assert "receive event: kd A" in log and "receive event: ku A" in log
    guest("bmp", kernel_image("/bin/bmp-test"), "si 35000000\nscreen results/logo.ppm\nq\n")
    logo = Image.open("navy-apps/fsimg/share/pictures/projectn.bmp").convert("RGB")
    im = screen("logo", 100)
    x, y = (400-logo.width)//2, (300-logo.height)//2
    assert not ImageChops.difference(logo, im.crop((x,y,x+logo.width,y+logo.height))).getbbox()
    passed("Navy keyboard + pixel-exact centered BMP")
    log = guest("threads", kernel_image("threads"), "si 3200000\nq\n")
    assert "arg '0x1'" in log and "arg '0x2'" in log
    log = guest("cooperative", kernel_image("coop"), "si 35000000\nq\n")
    assert "arg '0x1'" in log and "exec /bin/nterm" in log
    passed("Nanos-lite kernel threads + cooperative device yield")
    if full:
        log = guest("batch", kernel_image("batch"), "si 32000000\nkey 3\nsi 78000000\nq\n")
        assert log.count("exec /bin/menu") == 2 and "exec /bin/system-test" in log
        passed("batch: MENU -> system-test -> MENU")
    log = guest("foreground", kernel_image(""),
                "si 43000000\nscreen results/terminal.ppm\nkey F2\nsi 50000000\nscreen results/menu.ppm\n"
                "key F3\nsi 55000000\nscreen results/slides.ppm\nkey J\nsi 55000000\nscreen results/next.ppm\n"
                "key F1\nsi 14000000\nkey W C SPACE SLASH S H A R E SLASH F I L E S SLASH N U M RETURN\n"
                "si 165000000\nq\n", timeout=60)
    assert len(set(re.findall(r"root=(0x\w+)", log)[:4])) == 4
    assert re.findall(r"foreground F(\d)", log) == ["2","3","1"]
    assert "Hello World from Navy-apps" in log and "exec /usr/bin/wc" in log
    assert re.search(r"1000\s+1000\s+5000 /share/files/num",log) and log.count("exec /bin/nterm") == 2
    screen("terminal"); screen("menu", 100)
    for i,name in enumerate(("slides","next")):
        ref_image = Image.open(f"navy-apps/fsimg/share/slides/slides-{i}.bmp")
        assert not ImageChops.difference(screen(name, 100), ref_image).getbbox()
    passed("4 user spaces; preemptive hello; F2/F3/J/F1; NTerm -> /usr/bin/wc -> NTerm")


def extended():
    log = run("nwm", "./pa", "nwm", "--test", timeout=180)
    assert "compositor PASS" in log
    passed("Navy native NWM: five compositor frames")
    log = guest("ppu", kernel_image("batch"), "si 45000000\nkey 2\nsi 190000000\nscreen results/ppu.ppm\nq\n")
    assert "Mapper name: NROM" in log
    frame = screen("ppu")
    assert frame.getpixel((200,150))[0] > 150
    assert frame.getpixel((0,0)) != frame.getpixel((200,150))
    log = guest("ons", kernel_image("batch"), "si 45000000\nkey RIGHT\nsi 35000000\nkey 0\nsi 170000000\nq\n")
    assert "ONScripter-Jh version" in log and "exit=0" in log
    log = guest("ons-run", kernel_image("batch"), "si 45000000\nkey RIGHT\nsi 45000000\nkey 4\nsi 360000000\nq\n")
    assert "Display: 400 x 300" in log and "44100 Hz 16 bit stereo" in log and "exit=0" in log
    assert "loading cursor1.bmp" in log and log.count("exec /bin/menu") == 2
    passed("ONScripter script, font, cursor images, timer and return to menu")
    log = guest("player", kernel_image("batch"), "si 45000000\nkey RIGHT\nsi 35000000\nkey 3\nsi 155000000\nq\n")
    assert "Playing /share/test/silent.ogg" in log and "exit=0" in log
    log = guest("oslab", kernel_image("/bin/161220016"), "si 70000000\nq\n")
    assert "score = 0" in log
    log = guest("navy-microbench", kernel_image("/bin/microbench"))
    assert "MicroBench PASS" in log
    passed("FCEUX NROM, ONScripter --version, silent NPlayer, OSLab0, Navy MicroBench")
    run("native", "python3", "tests/native.py", timeout=180)
    passed("native glibc vs klib and AM-native disk file-test")
    log = run("experiments", "python3", "tests/experiments.py", timeout=120)
    assert "SIGSEGV" in log and "redefinition" in log
    run("count", "python3", "tests/count.py")
    passed("GDB read-only mapping, inline linkage, dummy, source counts")
    bsp = "rt-thread-am/bsp/abstract-machine"
    make("rt-init", bsp, "init")
    log = guest("rtthread", am(bsp, "rtthread"), "si 25000000\nq\n")
    assert "msh />" in log and "utest_list" in log
    passed("RT-Thread startup and shell")
    inner = am("am-kernels/kernels/hello", "hello", "inner")
    log = make("nested", "am-kernels/kernels/nemu", "ARGS=-b", "mainargs="+str(inner.resolve()))
    assert log.count("HIT GOOD TRAP") == 2 and "mainargs = 'inner'" in log
    passed("NEMU on NEMU: nested hello")
    disk = out/"test.img"
    shutil.copyfile("navy-apps/build/ramdisk.img", disk)
    try:
        make("disk-build", "nanos-lite", "DISK=1", "insert-arg", "mainargs=/bin/file-test")
        log = guest("disk", kernel, env={"diskimg":str(disk.resolve())})
        assert "Disk:" in log and "PASS!!!" in log
        passed("512-byte disk backend file-test")
    finally:
        disk.unlink(missing_ok=True)
        make("restore-ramdisk", "nanos-lite", "insert-arg", "DISK=0", "mainargs=")


try:
    if not game_only:
        debugger()
        cpu()
        bare_metal()
        system()
    if game_only or full:
        from relay import test_relay
        game_results = []

        def game_passed(message):
            game_results.append("PASS " + message)
            passed(message)

        test_relay(guest, kernel_image, screen, game_passed)
    if full:
        extended()
    files = [Path(nemu), kernel, Path("navy-apps/build/ramdisk.img")]
    if game_only or full:
        files.extend([Path("fceux-am/nes/rom/relay.nes"), Path("fceux-am/nes/relay/build/relay.mkf")])
    hashes = [f"{hashlib.sha256(p.read_bytes()).hexdigest()}  {p}" for p in files]
    with summary.open("a") as f:
        print(*hashes, sep="\n", file=f)
    if full:
        # Keep the smaller evidence index in sync with the final boot image.
        (out/"game-summary.txt").write_text("\n".join(
            game_results + hashes + ["PASS test-game completed within test-full", ""]))
    passed(sys.argv[1] + " completed")
finally:
    (out/"guest.bin").unlink(missing_ok=True)
