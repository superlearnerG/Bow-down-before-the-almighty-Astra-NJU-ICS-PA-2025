"""Self-contained input for NSlider; leave existing user slides alone."""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

out = Path("fsimg/share/slides")
out.mkdir(exist_ok=True, parents=True)
topics = [
    ("Project N", "A computer in software", "RV32IM  /  AM  /  Nanos-lite  /  Navy"),
    ("01  State", "Fetch, decode and execute", "PC  +  registers  +  memory"),
    ("02  Debug", "Observe a transition", "w $pc == 0x8000000c"),
    ("03  Devices", "Map registers into memory", "RTC  /  keyboard  /  framebuffer"),
    ("04  Traps", "Save a context", "ecall  >  mtvec  >  handler  >  mret"),
    ("05  Loading", "Read an ELF program", "PT_LOAD  /  p_filesz  /  p_memsz"),
    ("06  Files", "One interface, many devices", "/dev/fb  /dev/events  /proc/dispinfo"),
    ("07  Paging", "Translate an address", "VPN[1]  /  VPN[0]  /  offset"),
    ("08  Time", "Schedule on timer interrupts", "MIE  >  MPIE  >  MIE"),
    ("09  Try it", "Switch foreground tasks", "F1 Terminal    F2 Menu    F3 Slides"),
]
for i, (heading, title, note) in enumerate(topics):
    path = out / f"slides-{i}.bmp"
    if path.exists():
        continue
    im = Image.new("RGB", (400, 300), "#122536")
    draw = ImageDraw.Draw(im)
    for y, text, size, color in [(28, heading, 17, "#59dac7"), (102, title, 24, "white"),
                                 (150, note, 14, "#b5c8db"), (255, "J / K   next / back", 13, "#b5c8db")]:
        font = ImageFont.truetype("DejaVuSans.ttf", size)
        draw.text((20, y), text, font=font, fill=color)
    draw.rectangle((20, 228, 20+36*(i+1), 231), fill="#59dac7")
    im.save(path)
