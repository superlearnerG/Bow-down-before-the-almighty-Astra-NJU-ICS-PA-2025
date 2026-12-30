"""One set of rooms and artwork for a 6502 cartridge and the PAL/Navy port."""
from pathlib import Path
from struct import pack
import sys
from PIL import Image, ImageDraw

out = Path("build")
# spawn X, spike strip X (0 = none), three (left, right-exclusive, top) ledges
levels = [
    (16, 0, [(24,88,160), (96,160,128), (168,232,96)]),
    (224, 112, [(184,232,160), (104,152,128), (24,72,96)]),
    (16, 144, [(64,120,160), (152,200,128), (72,120,96)]),
]
messages = ["<> MOVE   J JUMP   P PAUSE", "PAUSED   -   ENTER RESUME",
            "LINKED!   ENTER FOR NEXT", "ALL CLEAR!   ENTER REPLAY"]
# Four background palettes per stage, four sprite palettes.
palettes = [
    [0x0f,0x14,0x25,0x37, 0x0f,0x02,0x12,0x24, 0x0f,0x15,0x26,0x38, 0x0f,0x02,0x1c,0x3c],
    [0x0f,0x11,0x2c,0x30, 0x0f,0x0c,0x1c,0x2b, 0x0f,0x11,0x21,0x3c, 0x0f,0x0c,0x28,0x38],
    [0x0f,0x14,0x26,0x30, 0x0f,0x04,0x14,0x25, 0x0f,0x14,0x25,0x36, 0x0f,0x04,0x2b,0x39],
]
palettes = [bytes(p + [0x0f,0x27,0x38,0x30, 0x0f,0x16,0x26,0x30,
                       0x0f,0x21,0x3c,0x25, 0x0f,0x12,0x22,0x30]) for p in palettes]
# Hand-set 5x7 lettering. Each byte describes one row.
font = dict(zip("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789!-/<>", [
    "0e11111f111111","1e11111e11111e","0f10101010100f","1e11111111111e",
    "1f10101e10101f","1f10101e101010","0f10101711110f","1111111f111111",
    "1f04040404041f","0702020202120c","11121418141211","1010101010101f",
    "111b1515111111","11191915131311","0e11111111110e","1e11111e101010",
    "0e11111115120d","1e11111e141211","0f10100e01011e","1f040404040404",
    "1111111111110e","111111110a0a04","1111111515150a","11110a040a1111",
    "11110a04040404","1f01020408101f","0e11131519110e","040c040404040e",
    "0e11010204081f","1e01010e01011e","02060a121f0202","1f10101e01011e",
    "0e10101e11110e","1f010204080808","0e11110e11110e","0e11110f01010e",
    "04040404040004","0000001f000000","01010204081010","02040810080402",
    "08040201020408",
], strict=True))
first = 0x4e  # earlier tile numbers belong to first_nes
patterns = []


def tile(im):
    pixels = list(im.getdata())
    raw = bytes(sum(((pixels[y*8+x] >> bit) & 1) << (7-x) for x in range(8))
                for bit in range(2) for y in range(8))
    if not any(raw):
        return 0
    if raw not in patterns:
        patterns.append(raw)
    return first + patterns.index(raw)


def icon(rows):
    im = Image.new("L", (8, 8))
    im.putdata([int(c) for row in rows for c in row])
    return im


gem = icon(["00011000","00133100","01332210","13222221","12222211","01221110","00111100","00011000"])
spike = icon(["00033000","00033000","00322100","00322100","03211210","03211210","32111121","11111111"])
socket = icon(["00011000","00100100","01000010","10000001","10000001","01000010","00100100","00011000"])


def text(im, x, y, s, size=1):
    for c in s:
        if c != " ":
            for j, row in enumerate(bytes.fromhex(font[c])):
                for i in range(5):
                    if row & (16 >> i):
                        for dy in range(size):
                            for dx in range(size):
                                im.putpixel((x + i*size + dx, y + j*size + dy), 3 if j < 4 else 2)
        x += 8 if size == 1 else 12


def message(s):
    im = Image.new("L", (256, 8))
    text(im, (32-len(s))//2 * 8+1, 0, s)
    return bytes(tile(im.crop((x, 0, x+8, 8))) for x in range(0,256,8))


def room(number):
    _, hazard, ledges = levels[number]
    scene = Image.new("L", (256, 240))
    pen = ImageDraw.Draw(scene)
    attr = [[1 if 2 <= j <= 12 else 0 for i in range(16)] for j in range(16)]
    text(scene, 12, 10, "NEON RELAY", 2)
    text(scene, 150, 14, f"0{number+1}/03")
    for i in range(3):
        scene.paste(socket, (204+14*i, 14))
    pen.line((8, 29, 247, 29), 1)
    for x in (8, 240):
        pen.line((x,29,x+7,29),3)
    # Star clusters, orbital trails and a striped solar disc.
    for k in range(50):
        x, y = ((k*13+k*k*7)%31)*8+3, (k*3+k//3)%10*8+35
        if 92 <= x <= 163:
            continue
        pen.point((x,y), 2 if k%4 else 3)
        if k % 9 == 0:
            pen.line((x-2,y,x+2,y), 2)
            pen.line((x,y-2,x,y+2), 2)
            pen.point((x,y), 3)
    for x,y in ((16,78),(64,54),(182,70),(224,46)):
        pen.line((x,y,x+12,y-6),1)
        pen.line((x+10,y-5,x+12,y-6),3)
    for j in range(2,6):
        for i in range(6,10):
            attr[j][i] = 2
    pen.ellipse((96,34,159,95), fill=3)
    for y in range(50,96):
        for x in range(96,160):
            if scene.getpixel((x,y)):
                color = 2 if y < 72 else 1
                if y >= 60 and y%6 < 1+(y-60)//14: color = 0
                pen.point((x,y), color)
    # Tile-aligned city silhouettes with roof aerials and lit windows.
    for i in range(32):
        x, y = i*8, 120+((i*11+i//2)%5)*8
        pen.rectangle((x,y,x+7,199), 1)
        pen.line((x,y,x+7,y), 2)
        if i%4 == 1:
            pen.line((x+4,y-16,x+4,y), 1)
            pen.point((x+4,y-16),3)
    for i in range(16):
        x, y = i*16, 152+((i*7+i//3)%5)*8
        pen.rectangle((x,y,x+14,199), 0)
        pen.line((x,y,x+14,y), 2)
        pen.line((x,y,x,199), 2)
        for j in range(y+4,192,8):
            pen.rectangle((x+3,j,x+5,j+1), 2 if i%3 else 3)
            pen.rectangle((x+9,j,x+11,j+1), 1)
    for left, right, y in ledges + [(0,256,192)]:
        for x in range(left, right, 8):
            attr[y//16][x//16] = 3
            pen.rectangle((x,y,x+7,y+7), 0)
            pen.rectangle((x,y,x+7,y+1), 3)
            pen.line((x,y+2,x+7,y+2), 2)
            pen.rectangle((x+1,y+3,x+6,y+6), 1)
            pen.line((x+2,y+4,x+3,y+4), 2)
            if y == 192:
                pen.rectangle((x,200,x+7,207), 1)
                pen.line((x,205,x+5,200), 0, 3)
    if hazard:
        for x in range(hazard, hazard+32, 8):
            scene.paste(spike, (x,184))
            attr[11][x//16] = 0
    pen.line((8,230,247,230),1)
    ids = [tile(scene.crop((x,y,x+8,y+8))) for y in range(0,240,8) for x in range(0,256,8)]
    ids[27*32:28*32] = message(messages[0])
    for j in range(0,16,2):
        for i in range(0,16,2):
            ids.append(attr[j][i] | attr[j][i+1]<<2 | attr[j+1][i]<<4 | attr[j+1][i+1]<<6)
    assert len(ids) == 1024
    return bytes(ids)


def tiles():
    assert tile(gem) == first
    (out/"messages.bin").write_bytes(b"".join(map(message,messages)))
    (out/"rooms.bin").write_bytes(b"".join(room(i) for i in range(len(levels))))
    (out/"palettes.bin").write_bytes(b"".join(palettes))
    assert first+len(patterns) <= 256
    (out/"extra.chr").write_bytes(b"".join(patterns))
    print(f"Neon Relay: {first+len(patterns)}/256 addressable tiles")
    with (out/"rooms.inc").open("w") as f:
        def array(name, data):
            print(name+": .byte "+",".join(map(str,data)),file=f)
        array("SpawnX", [l[0] for l in levels])
        array("SpikeX", [l[1] for l in levels])
        all_ledges = [ledge for _,_,ledges in levels for ledge in [(0,248,192)]+ledges]
        for idx,name in enumerate(["RoomLeft","RoomRight","RoomTop"]):
            array(name, [l[idx] for l in all_ledges])
        array("GemsX", [(x+r)//2-4 for _,_,ledges in levels for x,r,y in ledges])
        array("GemsY", [y-18 for _,_,ledges in levels for x,r,y in ledges])


# Navy uses an indexed PAL surface. Index 0 in a sprite is transparent.
rgb = {0x0f:0x0c0b20,0x02:0x24215b,0x04:0x3d1549,0x0c:0x07374d,
       0x11:0x206bbd,0x12:0x4241a0,0x14:0x873ba6,0x15:0xbf2775,0x16:0xe63a42,
       0x1c:0x158ca4,0x21:0x418ded,0x22:0x778eff,0x24:0xb774fc,0x25:0xff589d,
       0x26:0xff8255,0x27:0xed8e22,0x28:0xffbb27,0x2b:0x57c67c,0x2c:0x32dbcc,
       0x30:0xfff8ed,0x36:0xffbf98,0x37:0xffda94,0x38:0xffeb57,0x39:0xb7ed72,0x3c:0x87fff3}


def rle(im):
    w,h = im.size
    data = bytearray(pack("<HH",w,h))
    for y in range(h):
        x = 0
        while x < w:
            start, solid = x, bool(im.getpixel((x,y)))
            while x < min(start+127,w) and bool(im.getpixel((x,y))) == solid:
                x += 1
            data.append((0 if solid else 128) + x-start)
            if solid:
                data.extend(im.crop((start,y,x,y+1)).tobytes())
    return data + bytes(len(data)%2)


def indexed(parts, fmt, unit):
    offset = (len(parts)+1)*(2 if fmt=="H" else 4)
    header = bytearray()
    for part in parts+[b""]:
        assert offset%unit == 0
        header.extend(pack("<"+fmt,offset//unit))
        offset += len(part)
    return header+b"".join(parts)


def cartridge():
    header, prg, chrdata = [(out/name).read_bytes() for name in ("header.bin","program.bin","tiles.bin")]
    assert header[:7] == b"NES\x1a\x01\x01\x01" and len(header)==16 and len(prg)==16384 and len(chrdata)==8192
    Path("../rom/relay.nes").write_bytes(header+prg+chrdata)

    def decode(index, palette):
        p = chrdata[index*16:index*16+16]
        im = Image.new("L", (8,8))
        for y in range(8):
            for x in range(8):
                value = ((p[y] >> (7-x)) & 1) + 2*((p[8+y] >> (7-x)) & 1)
                im.putpixel((x,y), palette*4+value if value else 0)
        return im

    frames = []
    for tl,bl in ((0x36,0x38),(0x3a,0x3c),(0x36,0x4a),(0x36,0x4c)):
        pose = Image.new("L",(16,16))
        for n,i in enumerate((tl,tl+1,bl,bl+1)):
            pose.paste(decode(i,6),(n%2*8,n//2*8))
        frames += [rle(pose),rle(pose.transpose(Image.Transpose.FLIP_LEFT_RIGHT))]
    frames.append(rle(decode(first,4)))
    for s in messages:
        im = Image.new("L",(256,8))
        text(im,(32-len(s))//2*8+1,0,s)
        frames.append(rle(im))
    chunks = [indexed(frames, "H", 2)]
    for n,(spawn,spike_x,ledges) in enumerate(levels):
        colors = b"".join(rgb[c].to_bytes(3,"big") for c in palettes[n])
        geo = bytes([spawn,spike_x]+[a for ledge in ledges for a in ledge])
        plane = (out/"rooms.bin").read_bytes()[1024*n:1024*(n+1)]
        im = Image.new("L",(256,240))
        for y in range(30):
            for x in range(32):
                quadrant = plane[960+y//4*8+x//4] >> ((y&2)*2+(x&2))
                im.paste(decode(plane[y*32+x], quadrant&3),(x*8,y*8))
        chunks.append(geo + colors + im.tobytes())
    (out/"relay.mkf").write_bytes(indexed(chunks,"I",1))


if __name__ == "__main__":
    out.mkdir(exist_ok=True)
    {"tiles":tiles,"pack":cartridge}[sys.argv[1]]()
