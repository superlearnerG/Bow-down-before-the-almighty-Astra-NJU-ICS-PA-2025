#!/usr/bin/env python3

import os
from pathlib import Path

roms = []
cwd = Path('.')

(cwd / 'gen').mkdir(exist_ok=True)

for f in cwd.glob('rom/*.nes'):
  name = f.stem
  if not name.isascii() or not name.replace('_', 'a').isalnum():
    raise ValueError("ROM basenames may contain only letters, digits and _")
  dst = cwd / 'gen' / f'{name}.c'
  if not dst.exists() or dst.stat().st_mtime < f.stat().st_mtime:
    data = f.read_bytes()
    with dst.open('w') as out:
      print(f'const unsigned char rom_{name}_nes[] = {{', file=out)
      for off in range(0, len(data), 32):
        print(','.join(map(str, data[off:off+32])) + ',', file=out)
      print(f'}};\nunsigned int rom_{name}_nes_len = {len(data)};', file=out)
  roms.append(name)

for f in cwd.glob('gen/*.c'):
  if f.stem not in roms:
    f.unlink()

def h_file():
  for name in roms:
    yield 'extern const unsigned char rom_%s_nes[];' % (name)
    yield 'extern unsigned int rom_%s_nes_len;' % (name)
  yield '''
struct rom {
  const char *name;
  const void *body;
  unsigned int *size;
};

struct rom roms[] = {'''
  for name in roms:
    yield '  { .name = "%s", .body = rom_%s_nes, .size = &rom_%s_nes_len, },' % (name, name, name)
  yield '};'

  yield 'int nroms = %d;' % (len(roms))

with open('gen/roms.h', 'w') as fp:
  for line in h_file():
    fp.write(line)
    fp.write('\n')
