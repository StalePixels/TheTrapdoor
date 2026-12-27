"""The tape: the code block unlocked, and the pictures in it.

docs/tape-map.md describes the formats. Nothing here has bytes of the original:
everything is read from original/The Trapdoor.tap."""
import os
import random

TOP = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
TAP = os.path.join(TOP, 'original', 'The Trapdoor.tap')
BLOCK, LENGTH, FIRST = 7712, 35600, 0x6F04      # in the file; its address
LOCK_LAST, LOCK_COUNT = 0x86, 0x38
FONTS = 0x730B                                  # a word for each font
FLIP, OPAQUE = 0x80, 0x80                       # in an attribute; in a step


def unlock(data):
    out, last, count = bytearray(), LOCK_LAST, LOCK_COUNT
    for c in data[BLOCK:BLOCK + LENGTH]:
        c = int(f'{c:08b}'[::-1], 2)
        last = ~((c ^ last) + count) & 255
        count = count + 1 & 255
        out.append(last)
    return bytes(FIRST) + bytes(out) + bytes(0x10000 - FIRST - LENGTH)


with open(TAP, 'rb') as f:
    M = unlock(f.read())


def word(a):
    return M[a] | M[a + 1] << 8


def font(n):
    return word(FONTS + 2 * n)


class Cell:
    """A cell of a picture: its place, its character, and where it is in the
    stream. `chars` are all the characters that it can have."""
    __slots__ = 'x', 'y', 'font', 'char', 'attr', 'black', 'at', 'chars'

    def __init__(self, x, y, font_, char, attr, black, at, chars):
        self.x, self.y, self.font, self.char = x, y, font_, char
        self.attr, self.black, self.at, self.chars = attr, black, at, chars


class Bad(Exception):
    pass


def picture(p, pick=0, font_=None):
    """The cells of the picture at p. pick chooses where the picture has a
    choice. Returns the cells and the other pictures that it can go to."""
    s = dict(x=0, y=0, home=(0, 0), font=font_, fix=0, chars=None, n=0)
    cells, others = [], set()
    dice = random.Random(pick)

    def one(n):
        return pick % n if pick < 12 else dice.randrange(n)

    def run(i, depth):
        loop = None
        while True:
            s['n'] += 1
            if s['n'] > 3000 or i >= 0xFFF0:
                raise Bad(f'{p:04X}')
            c = M[i]
            if c < 0xEE:
                at = i
                a = s['fix'] or M[i + 1]
                i += 1 if s['fix'] else 2
                step = M[i]
                i += 1
                chars = s['chars'] or [c]
                char = chars[one(len(chars))]
                cells.append(Cell(s['x'], s['y'], s['font'], char, a, step & OPAQUE, at, chars))
                s['chars'] = None
                step = (step & 0x7F) - 0x20
                if step <= 0:
                    s['y'] += 1
                s['x'] += step
                continue
            i += 1
            if c == 0xEE:
                loop = [M[i], i + 1]
                i += 1
            elif c == 0xEF:
                if not loop:
                    raise Bad(f'{p:04X}')
                loop[0] -= 1
                if loop[0] > 0:
                    i = loop[1]
            elif c == 0xF0:
                i += 1
            elif c == 0xF1:
                i += 1 + 3 * one(M[i])
            elif c == 0xF2:
                s['fix'] = M[i]
                i += 1
            elif c == 0xF3:
                n = M[i + 1]
                others.update(word(i + 2 + 2 * k) for k in range(n))
                i = word(i + 2 + 2 * one(n))
            elif c == 0xF4:
                s['font'] = M[i]
                i += 1
            elif c in (0xF5, 0xF7):
                i += 2 * (c == 0xF7)
                n = M[i]
                s['chars'] = list(M[i + 1:i + 1 + n])
                i += n + 1
            elif c == 0xF6:
                n = M[i]
                others.update(word(i + 1 + 2 * k) for k in range(n))
                i = word(i + 1 + 2 * one(n))
            elif c == 0xF8:
                i = word(i)
            elif c == 0xF9:
                n = M[i]
                others.update(word(i + 4 + 4 * k) for k in range(n))
                i = word(i + 4 + 4 * one(n))
            elif c in (0xFA, 0xFE):
                s['y'] = s['y'] + (M[i] ^ 128) - 128
                s['x'] = s['x'] + (M[i + 1] ^ 128) - 128
                i += 2
                if c == 0xFE:
                    s['home'] = s['x'], s['y']
            elif c == 0xFB:
                if depth > 6:
                    raise Bad(f'{p:04X}')
                run(word(i), depth + 1)
                i += 2
            elif c == 0xFC:
                others.add(word(i))
                i += 2
            elif c == 0xFD:
                # by the width of what Berk carries: 0 to 3
                widths = [word(i + 2 * k) for k in range(4)]
                others.update(widths)
                i = widths[one(4)]
            else:
                s['fix'] = 0
                s['x'], s['y'] = s['home']
                return

    run(p, 0)
    return cells, others


def bits_at(a):
    """The 8 rows of the character at an address, as lists of 0 and 1."""
    return [[b >> (7 - x) & 1 for x in range(8)] for b in M[a:a + 8]]


def bits(font_, char):
    return bits_at(font(font_) + char * 8)


# where the scripts are: rows of words. A word below 256 is an operation, and
# three of them have a word after them
SCRIPTS = ((0xB9A5, 0xBBDF), (0xBBE0, 0xBC12), (0xBE6D, 0xBECD), (0xC2E8, 0xC378), (0xCA23, 0xCAA7),
           (0xCF44, 0xD012), (0xD3C8, 0xD446))
WITH_WORD = 1, 21, 33
OBJECTS = 0x8B69, 0x9207                        # 14 bytes each, the picture at 10
# pictures that the game puts in by itself, and tables of them
BY_CODE = [0x9C8A, 0x9C9E, 0x9D0F, 0x9D2D, 0x9D4B, 0x9D69, 0x9D7E, 0x9D8D, 0x9DA2, 0x9DB3, 0x9DC0, 0x9DD8, 0x9DE3,
           0x9E07, 0x9E40, 0x9E48, 0x9E61, 0x9F06, 0x9F55, 0x9F75, 0x9F9D, 0xA082, 0xA0B5, 0xA11B, 0xA13F, 0xA14E,
           0xA15B, 0xA166, 0xA18B, 0xA7FA, 0xA809, 0xA818, 0xA827]
TABLES = (0xCEC9, 12), (0xCC4B, 4)


def roots():
    """Every picture that an object can have, in the order of the tape."""
    found = set(BY_CODE)
    for a, n in TABLES:
        found.update(word(a + 2 * k) for k in range(n))
    for a in range(*OBJECTS, 14):
        found.add(word(a + 10))
    for a, end in SCRIPTS:
        skip = False
        while a < end - 1:
            v = word(a)
            if skip:
                skip = False
            elif v < 256:
                skip = v in WITH_WORD
            else:
                found.add(v)
            a += 2
    found.discard(0)
    return sorted(found)


PICKS = 60


def poses(p):
    """The picture at p in each of its forms, without doubles."""
    seen = []
    for pick in range(PICKS):
        cells, _ = picture(p, pick, 1)
        key = [(c.x, c.y, c.font, c.char, c.attr, c.at) for c in cells]
        if key and key not in [k for k, _ in seen]:
            seen.append((key, cells))
    return [cells for _, cells in seen]
