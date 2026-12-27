#!/usr/bin/env python3
"""Cuts the painted pictures into characters, and says which cell of which
picture has which one.

usage: tools/tiles.py

It reads art/pictures/ (tools/art/paint.py) and writes

  art/tiles/*.png       strips of characters, for tools/masks.py
  gfx/pictures.json     the strips, with the place of their characters on the tape
  src/game/cells.h      the size of cells.bin
  data/cells.bin        for the game: the character of each cell

A picture on the tape is a stream of cells, and each cell names a character of
a font. The painted cells of one character differ, so a character can have
more than one painted form. A strip has one form of some characters that are
together on the tape. tools/pack.py gives the strips their places in RAM, and
character n of the game is the 64 bytes at n * 64 from the first of them.

cells.bin has a word for each address from FIRST on: the character for the cell
that starts there, NONE for a cell with nothing in it, ROOM for one that shows
the room behind everything, or LIST + k when that
cell can have more than one character. At word k after the table is then a list:
how many, and for each the character of the font, the attribute, and the
painted character."""
import json
import os
import struct
import sys

import numpy as np
from PIL import Image

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(1, os.path.join(HERE, 'tapemap'))
import pack  # noqa: E402
import pictures as tables_of  # noqa: E402
import tape  # noqa: E402

FIRST, LAST = 0x9200, 0xD800
NONE, LIST = 0xFFFF, 0x8000
ROOM = 0xFFFE           # shows the room and hides what is behind the picture
CLEAR, BEHIND = 227, 226
# Pictures share cells. The first picture that has a cell gives its paint.
BEFORE = 0x9E61, 0x9647, 0x963B, 0xA18B
STRIPS = 600            # the index of SPO/OGE has room for about 680
PAGE_BLOCK, PAGE_TILES, PAGE = 48, 104, 8192


EMPTY = {bytes([CLEAR]) * 64: NONE, bytes([BEHIND]) * 64: ROOM}


def main():
    art = os.path.join(tape.TOP, 'art')
    cells = {}          # address: {(character, attribute): painted cell}
    for p in sorted(tape.roots(), key=lambda p: p not in BEFORE):
        try:
            forms = tape.poses(p)
        except tape.Bad:
            continue
        for n, pose in enumerate(forms):
            with Image.open(os.path.join(art, 'pictures', f'{p:04X}-{n}.png')) as im:
                px = np.array(im)
                palette = im.getpalette()
            x0, y0 = min(c.x for c in pose), min(c.y for c in pose)
            for c in pose:
                x, y = (c.x - x0) * 8, (c.y - y0) * 8
                key = cells.setdefault(c.at, {})
                key.setdefault((c.char, c.attr), (c.font, px[y:y + 8, x:x + 8].tobytes()))
    forms = {}          # (font, character): its painted cells
    for a in sorted(cells):
        for (char, attr), (font, t) in cells[a].items():
            if t not in EMPTY:
                l = forms.setdefault((font, char), [])
                if t not in l:
                    l.append(t)
    strips = strips_make(forms)
    folder = os.path.join(art, 'tiles')
    os.makedirs(folder, exist_ok=True)
    for f in os.listdir(folder):
        os.remove(os.path.join(folder, f))
    pictures = []
    for font, first, last, v in strips:
        out = bytearray()
        for char in range(first, last + 1):
            l = forms.get((font, char), [])
            out += l[v] if v < len(l) else bytes([CLEAR]) * 64
        im = Image.frombytes('P', (8, 8 * (last - first + 1)), bytes(out))
        im.putpalette(palette)
        name = f'f{font}-{v:02}-{first:03}'
        im.save(os.path.join(folder, name + '.png'))
        pictures.append({'id': 'tiles/' + name, 'region': 'block', 'address': f'0x{tape.font(font) + first * 8:04X}',
                         'kind': 'font', 'width_bytes': 1, 'height': 8, 'count': last - first + 1, 'sets': ['game']})
    pages = -(-sum((s[2] - s[1] + 1) * 64 for s in strips) // PAGE) + 1
    write_tables(pictures, pages)
    number = {}
    lay = pack.Layout(tables_of.Tables(tables_of.TABLES))
    for p, page, offset in lay.pictures:
        if p.group != 'tiles':
            continue
        font, v, first = p.id.split('/f')[1].split('-')
        for i in range(p.size // 64):
            number[int(font), int(first) + i, int(v)] = (page - PAGE_TILES) * 128 + offset // 64 + i

    def painted(font, char, t):
        if t in EMPTY:
            return EMPTY[t]
        return number[font, char, forms[font, char].index(t)]

    table, lists = [NONE] * (LAST - FIRST), []
    for a, l in cells.items():
        got = {k: painted(font, k[0], t) for k, (font, t) in l.items()}
        if len(set(got.values())) == 1:
            table[a - FIRST] = next(iter(got.values()))
        else:
            table[a - FIRST] = LIST + len(lists)
            lists.append(len(got))
            for (char, attr), t in got.items():
                lists += [char | attr << 8, t]
    os.makedirs(os.path.join(tape.TOP, 'data'), exist_ok=True)
    with open(os.path.join(tape.TOP, 'data', 'cells.bin'), 'wb') as f:
        f.write(struct.pack(f'<{len(table) + len(lists)}H', *table, *lists))
    with open(os.path.join(tape.TOP, 'src', 'game', 'cells.h'), 'w') as f:
        f.write('/* Written by tools/tiles.py. Do not edit. */\n'
                f'#define CELLS_SIZE {(len(table) + len(lists)) * 2}UL     /* data/cells.bin */\n')
    print(f'{len(cells)} cells, {sum(map(len, forms.values()))} painted characters, {len(strips)} strips, '
          f'{pages} pages, {len(lists)} words of lists')


def strips_make(forms):
    """Runs of characters that have a form v. The smallest gaps are closed until
    there are few enough."""
    have = {}
    for (font, char), l in forms.items():
        for v in range(len(l)):
            have.setdefault((font, v), []).append(char)
    for gap in range(64):
        out = []
        for (font, v), chars in sorted(have.items()):
            chars.sort()
            first = last = chars[0]
            for c in chars[1:]:
                if c - last > gap + 1 or c - first >= 128:
                    out.append((font, first, last, v))
                    first = c
                last = c
            out.append((font, first, last, v))
        if len(out) <= STRIPS:
            return out


def write_tables(pictures, pages):
    tables = {
        'regions': [{'name': 'block', 'page': PAGE_BLOCK, 'first': f'0x{tape.FIRST:04X}',
                     'pieces': [{'file': 1, 'offset': tape.BLOCK, 'length': tape.LENGTH}]}],
        'groups': [{'name': 'game', 'region': 'block', 'page': PAGE_TILES, 'pages': pages, 'pictures': ['tiles', 'front']}],
        'sets': [{'name': 'game', 'first': 0, 'count': 256}],
        'pictures': pictures + [{'id': 'front/sign', 'region': 'block', 'address': '0xF749', 'kind': 'font',
                                 'width_bytes': 1, 'height': 8, 'count': 54, 'sets': ['game']}],
        'data': []}
    with open(os.path.join(tape.TOP, 'gfx', 'pictures.json'), 'w') as f:
        f.write('{\n')
        parts = []
        for k, v in tables.items():
            parts.append(f' {json.dumps(k)}: [' + (',\n  '.join([''] + [json.dumps(i) for i in v])[1:] if v else '') + '\n ]')
        f.write(',\n'.join(parts) + '\n}\n')


if __name__ == '__main__':
    main()
