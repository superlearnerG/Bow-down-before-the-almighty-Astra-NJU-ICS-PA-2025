"""Small, non-musical test inputs for the hardware and libraries."""
import ctypes as C
from pathlib import Path
import struct
import shutil
import wave
from PIL import Image

folder = Path("navy-apps/fsimg/share/test")
folder.mkdir(exist_ok=True, parents=True)
Image.new("RGB", (7, 5), (1, 2, 3)).save(folder/"tiny.png")
(folder/"tile.txt").write_text("probe 3 2 1 1\n")
# One uncompressed test chunk. A single 4x2 sprite, with a transparent
# skip and three literal color indices in each row (no game assets).
frame = struct.pack("<HH", 4, 2) + bytes([0x81, 3, 1, 2, 3, 0x81, 3, 3, 2, 1])
sprite = struct.pack("<HH", 2, 2+len(frame)//2) + frame
(folder/"colors.mkf").write_bytes(struct.pack("<II", 8, 8+len(sprite)) + sprite)
ons = folder/"ons"
ons.mkdir(exist_ok=True)
(ons/"0.txt").write_text(";mode400\n*define\ngame\n*start\nbg #123456,1\nwait 200\nend\n")
for name in ("uoncur", "uoffcur", "doncur", "doffcur", "cursor0", "cursor1"):
    Image.new("RGB", (4, 4), (220, 240, 255)).save(ons/f"{name}.bmp")
shutil.copyfile("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", ons/"default.ttf")
shutil.copyfile("/usr/share/doc/fonts-dejavu-core/copyright", ons/"FONT-LICENSE")
with wave.open(str(folder/"test.wav"), "wb") as wav:
    wav.setparams((1, 2, 8000, 0, "NONE", ""))
    wav.writeframes(struct.pack("<hhh", 0, -1234, 4321))

# Own 6502 smoke program, NROM-128. Wait for vblank then write only the
# background color, leaving both rendering layers and the sound unit off.
prg = bytearray(16384)
code = bytes.fromhex("78 d8 2c 02 20 10 fb a9 3f 8d 06 20 a9 00 8d 06 20 "
                     "a9 16 8d 07 20 a9 00 8d 06 20 8d 06 20 4c 1e c0")
prg[:len(code)] = code
prg[-6:] = struct.pack("<HHH", 0xc000, 0xc000, 0xc000)
(folder/"ppu.nes").write_bytes(b"NES\x1a\x01\x01" + bytes(10) + prg + bytes(8192))

# 50 ms of silence at a different rate/channel count than the mixer.
class Info(C.Structure):
    _fields_ = [("frames", C.c_int64)] + [(field, C.c_int) for field in
                 ("samplerate", "channels", "format", "sections", "seekable")]

ogg = folder/"silent.ogg"
if not ogg.exists():
    lib = C.CDLL("libsndfile.so.1")
    lib.sf_open.argtypes = [C.c_char_p, C.c_int, C.POINTER(Info)]
    lib.sf_open.restype = C.c_void_p
    lib.sf_writef_short.argtypes = [C.c_void_p, C.POINTER(C.c_short), C.c_int64]
    lib.sf_writef_short.restype = C.c_int64
    lib.sf_close.argtypes = [C.c_void_p]
    f = lib.sf_open(bytes(ogg), 0x20, C.byref(Info(0, 22050, 1, 0x200060)))
    if not f or lib.sf_writef_short(f, (C.c_short * 1102)(), 1102) != 1102 or lib.sf_close(f):
        raise RuntimeError("Cannot create test Ogg")
