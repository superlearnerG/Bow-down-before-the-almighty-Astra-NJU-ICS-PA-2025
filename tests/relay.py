"""Play both builds through the NEMU keyboard. No game state is injected."""
import re
from PIL import Image, ImageChops

CANVAS = (72, 30, 328, 270)


def position(frame, nes=False):
    # The player's blue is unique in room 1. The first column of the
    # standing pose is transparent. Use the actual bounding box of the ink.
    blue = (60, 188, 252) if nes else (65, 141, 237)
    pixels = [i for i, rgb in enumerate(frame.getdata()) if rgb == blue]
    assert 70 < len(pixels) < 100, len(pixels)
    return min(i % 256 for i in pixels), min(i // 256 for i in pixels)


def replay(guest, kernel_image, screen, passed, nes):
    prefix = "relay-nes" if nes else "relay"
    commands, captures = [], []

    def play(keys, ticks, millions, shot=None):
        # The direct port uses a 25 ms tick. The NES has a second CPU,
        # a PPU and frameskip: allow a different instruction budget there.
        if keys:
            commands.append("key " + keys)
        commands.append(f"si {millions * 1000000 if nes else ticks * 400000}")
        if shot:
            captures.append(shot)
            commands.append(f"screen results/{prefix}-{shot}.ppm")

    if nes:
        commands.append("si 45000000")
        play("8", 0, 165, "start")
    else:
        play("", 88, 0, "start")
    play("+D J", 16, 28, "jump")
    play("-D", 22, 40, "land")
    play("P", 4, 15, "pause")
    if not nes:
        play("+D", 10, 0, "paused-move")
    play("RETURN" if nes else "-D RETURN", 3, 15, "resume")
    play("+D J", 36, 62, "middle")
    play("J", 36, 63)
    play("-D", 10, 15, "linked")
    play("RETURN", 42, 35, "second")
    if not nes:
        play("+A", 45, 0)  # walk straight into the spikes
        play("-A K", 40, 0, "retry")
    play("+A SPACE", 12, 21)
    play("-A", 24, 38, "left")
    play("+A J", 40, 69)
    play("J", 40, 70)
    play("-A", 8, 15, "linked2")
    play("RETURN", 42, 35, "third")
    play("+RIGHT J", 34, 60)
    play("-RIGHT", 6, 10)
    play("+D", 5, 9)
    play("J", 37, 64)
    play("-D", 10, 20, "turn")
    play("+A", 5, 9)
    play("J", 35, 62)
    play("-A", 10, 20, "clear")
    play("RETURN", 40, 35, "replay")
    commands.extend(["key ESCAPE", "si 45000000" if nes else "c", "q"])
    log = guest(prefix, kernel_image("batch" if nes else "/bin/relay"),
                "\n".join(commands) + "\n", timeout=120,
                env={"NEMU_NO_IRQ": "1", "NEMU_RTC_IPUS": "16"})
    assert "Invalid key" not in log and "pid=1 exit=0" in log
    frames = {name: screen(f"{prefix}-{name}", 10).crop(CANVAS) for name in captures}
    if nes:
        assert "ROM is /share/games/nes/relay.nes" in log and "Mapper name: NROM" in log
        assert log.count("exec /bin/menu") == 2
    else:
        assert "HIT GOOD TRAP" in log and "spikes, respawn" in log
        assert "19 sound effects queued" in log
        assert re.findall(r"stage (\d) gem (\d) \(mask=(\d)\)", log) == [
            (str(level), str(gem), str((1 << gem)-1))
            for level in (1, 2, 3) for gem in (1, 2, 3)]
        assert log.count("LINKED!") == 2 and log.count("ALL CLEAR!") == 1
        assert frames["second"] == frames["retry"]
        assert frames["pause"] == frames["paused-move"]
    start, jump, land, middle = [position(frames[n], nes) for n in ("start", "jump", "land", "middle")]
    assert start == (17, 176) and start[0] < jump[0] and jump[1] < 144
    assert land[1] == 144 and middle[1] == 112 and land[0] < middle[0]
    assert frames["land"] == frames["resume"] and frames["start"] == frames["replay"]
    # Check socket contents independently of serial output. Each gem has
    # 21 orange pixels. The four 5x7 messages have distinct ink counts.
    orange = (252, 152, 56) if nes else (237, 142, 34)
    for name, count in {"start": 0, "land": 1, "middle": 2, "linked": 3,
                        "second": 0, "left": 1, "linked2": 3,
                        "third": 0, "turn": 2, "clear": 3}.items():
        sockets = frames[name].crop((204, 14, 240, 22))
        assert sum(rgb == orange for rgb in sockets.getdata()) == 21*count, name
    for name, ink in {"start": 245, "pause": 290, "linked": 294, "linked2": 294, "clear": 298}.items():
        msg = frames[name].crop((0, 216, 256, 224))
        assert sum(rgb != msg.getpixel((0, 0)) for rgb in msg.getdata()) == ink, name
    passed(f"{prefix}: {start} -> jump {jump} -> land {land} -> {middle}; "
           "pause, 9 gems, 3 stages, ALL CLEAR, replay, exit" +
           (" to MENU" if nes else ", spike respawn, retry, 19 PCM writes"))
    return frames


def test_relay(guest, kernel_image, screen, passed):
    direct = replay(guest, kernel_image, screen, passed, False)
    nes = replay(guest, kernel_image, screen, passed, True)
    for name in ("start", "second", "third"):
        # Same geometry and sprites, distinct RGB palettes. Require an exact
        # one-to-one mapping of the colors across all 61,440 pixel pairs.
        a, b = direct[name], nes[name]
        assert len(set(zip(a.getdata(), b.getdata()))) == len(a.getcolors()) == len(b.getcolors()), name
    passed("Neon Relay: all three starting frames match pixel-for-pixel after palette mapping")

    # Real timer IRQs are essential here. Release D while F3 owns the keyboard.
    log = guest("relay-focus", kernel_image(""),
                "si 45000000\nkey F2\nsi 60000000\nkey 7\nsi 60000000\n"
                "screen results/relay-focus.ppm\nkey +D\nsi 9500000\n"
                "key F3\nsi 55000000\nkey -D\nsi 1800000\nscreen results/relay-slides.ppm\n"
                "key F2\nsi 22000000\nscreen results/relay-back.ppm\n"
                "si 35000000\nscreen results/relay-idle.ppm\n"
                "key ESCAPE\nsi 43000000\nkey F1\nsi 12000000\nq\n", timeout=65)
    assert re.findall(r"foreground F(\d)", log) == ["2", "3", "2", "1"]
    assert "pid=2 exec /bin/relay" in log and "pid=2 exit=0" in log and "pid=2 exec /bin/nterm" in log
    assert "Hello World from Navy-apps" in log
    assert screen("relay-focus", 10).crop(CANVAS) == direct["start"]
    slide = Image.open("navy-apps/fsimg/share/slides/slides-0.bmp").convert("RGB")
    assert not ImageChops.difference(screen("relay-slides", 100), slide).getbbox()
    back = screen("relay-back", 10)
    assert back == screen("relay-idle", 10)
    x, y = position(back.crop(CANVAS))
    assert 17 < x < 233 and y == 176, (x, y)
    passed("Neon Relay: preemptive F2 game -> F3 release D -> F2 stable frame -> NTerm -> F1")
