#!/usr/bin/env python3
"""Paints the pictures of the original in the colours of the game.

usage: tools/art/paint.py [--sheet FILE]

For each picture on the tape it writes art/pictures/ADDRESS-N.png, N for each
form that the picture has. It does not change a file that is there: draw in it,
or delete it to get a new one. tools/tiles.py cuts the files into characters.

A picture has parts, and each part a material: how its light falls and which
colours it has. The shapes are those of the tape. README.md has the design."""
import os
import sys

import numpy as np
from PIL import Image

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[1:1] = [os.path.join(os.path.dirname(HERE), 'tapemap'), HERE]
import tape  # noqa: E402
from palette import BEHIND, BLACK, COLOURS, RAMP, TRANSPARENT  # noqa: E402

ART = os.path.join(tape.TOP, 'art', 'pictures')


# --- shapes

def shift(m, dy, dx, fill=False):
    out = np.full_like(m, fill)
    h, w = m.shape
    out[max(0, dy):h + min(0, dy), max(0, dx):w + min(0, dx)] = \
        m[max(0, -dy):h + min(0, -dy), max(0, -dx):w + min(0, -dx)]
    return out


def grow(m, n=1, edge=False):
    for i in range(n):
        o = m.copy()
        for dy, dx in ((0, 1), (1, 0), (0, -1), (-1, 0)) + (((1, 1), (1, -1), (-1, 1), (-1, -1)) if i & 1 or edge else ()):
            o |= shift(m, dy, dx)
        m = o
    return m


def close(m, n):
    """Fills gaps of up to 2n pixels."""
    p = np.pad(m, n + 1)
    return ~grow(~grow(p, n), n)[n + 1:-n - 1, n + 1:-n - 1]


def outside(wall):
    """What can be reached from the edge without going through the wall."""
    p = np.pad(wall, 1)
    out = np.zeros_like(p)
    out[0] = out[-1] = out[:, 0] = out[:, -1] = True
    while True:
        new = (out | shift(out, 0, 1) | shift(out, 1, 0) | shift(out, 0, -1) | shift(out, -1, 0)) & ~p
        if (new == out).all():
            return out[1:-1, 1:-1]
        out = new


def depth(m, r):
    """How far each pixel is from the edge of the shape, to r."""
    p = np.pad(m, 1)
    d = np.where(p, float(r), 0.)
    for dy in range(-r, r + 1):
        for dx in range(-r, r + 1):
            e = (dy * dy + dx * dx) ** .5
            if 0 < e < r:
                d = np.where(~shift(p, dy, dx) & p & (d > e), e, d)
    return d[1:-1, 1:-1]


def blur(a, m, n=1):
    """The mean of the pixels of the shape around each one."""
    for _ in range(n):
        s, c = np.zeros_like(a), np.zeros_like(a)
        for dy in (-1, 0, 1):
            for dx in (-1, 0, 1):
                k = shift(m, dy, dx)
                s += np.where(k, shift(a, dy, dx, 0.), 0)
                c += k
        a = np.where(m, s / np.maximum(c, 1), 0)
    return a


# --- light

def round_light(m, r, soft=1):
    """0 to 1: a shape that is round at its edges, with light from the upper left."""
    d = np.minimum(depth(m, r), r)
    z = blur(np.sqrt(np.maximum(0, r * r - (r - d) ** 2)), m, soft)
    p = np.pad(z, 1, mode='edge')
    gx, gy = (p[1:-1, 2:] - p[1:-1, :-2]) / 2, (p[2:, 1:-1] - p[:-2, 1:-1]) / 2
    n = np.sqrt(gx * gx + gy * gy + 1)
    light = (gx * .50 + gy * .62 + .62) / n
    return np.clip(light, 0, 1.2) / 1.02


def tint(value, ramp):
    """Values from 0 to 1 as indexes of a ramp: whole steps, with clear edges."""
    r = np.array(RAMP[ramp])
    return r[np.clip(np.rint(value * (len(r) - 1)), 0, len(r) - 1).astype(int)]


# --- materials. Each takes the pose and the pixels of its part and changes `out`.

class Pose:
    def __init__(self, cells):
        x0, y0 = min(c.x for c in cells), min(c.y for c in cells)
        self.w = (max(c.x for c in cells) - x0 + 1) * 8
        self.h = (max(c.y for c in cells) - y0 + 1) * 8
        self.cells = [(c, (c.x - x0) * 8, (c.y - y0) * 8) for c in cells]
        self.ink = np.zeros((self.h, self.w), bool)     # a pixel of a character
        self.colour = np.full((self.h, self.w), -1)     # the Spectrum's colour, -1 outside
        for c, x, y in self.cells:
            b = np.array(tape.bits(c.font, c.char), bool)
            if c.attr & tape.FLIP:
                b = b[:, ::-1]
            paper = c.attr >> 3 & 7
            if not paper and not c.black:
                old = self.colour[y:y + 8, x:x + 8]
                under = np.where(old > 0, old, 0)
            else:
                under = np.full((8, 8), paper)
            self.ink[y:y + 8, x:x + 8] = b
            self.colour[y:y + 8, x:x + 8] = np.where(b, c.attr & 7, under)
        self.there = self.colour >= 0
        self.out = np.full((self.h, self.w), TRANSPARENT)

    def of(self, *colours):
        return np.isin(self.colour, colours)

    def put(self, m, colours):
        self.out = np.where(m, colours, self.out)


def solid(ramp, r=6, low=.10, high=.95, fade=.10, soft=2):
    """A full shape, round at the edges."""
    def paint(p, m):
        v = low + (high - low) * round_light(m, r, soft)
        v -= fade * (np.arange(p.h)[:, None] / max(p.h - 1, 1) - .3)
        p.put(m, tint(v, ramp))
    return paint


def flat(ramp, value=.7):
    def paint(p, m):
        p.put(m, tint(np.full(m.shape, value), ramp))
    return paint


def filled(wall):
    """A shape with its holes, also those that are open at the edge of the
    picture: what is outside is only what has room for a square of 13 pixels."""
    out = outside(wall)
    core = ~grow(~out, 6, True)
    return ~(grow(core, 6, True) & out)


def lined(ramp, r=5, gap=2, body=(.12, .52), line=.36, sealed=False):
    """A thing that the original draws with lines and dots: the body gets a
    colour of its own, and the lines are its light parts."""
    def paint(p, m):
        shape = (filled(m) if sealed else ~outside(close(m, gap))) & p.there
        light = round_light(shape, r, 1)
        v = body[0] + (body[1] - body[0]) * light
        near = grow(m) & shape
        v = np.where(near, v + line * .25, v)
        v = np.where(m, v + line, v)
        p.put(shape & (p.out == TRANSPARENT), tint(v, ramp))
    return paint


def cover(p, m):
    """What hides the lift: it looks like the wall that is behind it."""
    p.put(m, BEHIND)


def hole(p, m):
    p.put(m, BLACK)


def fence(p, m):
    m = m.copy()
    m[-8:] = False              # the wall below it
    p.put(m, BLACK)


def window(p, m):
    """The sky is in the picture of the room."""
    p.put(m, BEHIND)


def barrel(p, m):
    """Blue is the iron of the bands in the rows that have most of it, and the
    gaps between the boards in the others."""
    band = m & (m.sum(1) > 20)[:, None]
    p.put(m, tint(np.full(m.shape, .10), 'wood'))
    p.put(band, tint(.20 + .45 * round_light(band, 5, 1), 'steel'))


def glow(ramp):
    def paint(p, m):
        v = .45 + .6 * np.minimum(depth(m, 4), 4) / 4
        p.put(m, tint(v, ramp))
    return paint


def steps(p, m):
    """Stairs: a tread is light at its edge and goes dark below it."""
    v = np.zeros((p.h, p.w))
    last = np.full(p.w, 99)
    for y in range(p.h):
        side = m[y] & m[y - 1] if y else m[y] & False
        last = np.where(m[y] & ~side, 0, last + 1)
        v[y] = np.where(last < 2, .86, np.where(last < 5, .62 - .05 * last, np.maximum(.34 - .035 * (last - 5), .06)))
    v *= .55 + .45 * np.arange(p.h)[:, None] / p.h
    inside = ~outside(close(m, 3)) & p.there
    p.put(p.there & inside, tint(v, 'stone'))


def ice(p, m):
    """What drips from the roof of the cellar."""
    top = np.arange(p.h)[:, None] / p.h
    v = np.where(top > .35, .40 + .5 * top + .30 * (round_light(m, 3, 0) - .5), .45)
    p.put(m, tint(v, 'berk'))


def joints(p, m):
    """The floor: dark joints, with light on the stone below them."""
    under = shift(m, 1, 0) & ~m & p.there
    p.put(under, tint(np.full(m.shape, 1.), 'floor'))
    p.put(m, tint(np.full(m.shape, .25), 'floor'))


def moss_dots(p, m):
    p.put(m, tint(np.where(shift(m, 0, 1), .8, .6), 'moss'))


def boards(p, m):
    """The trap door."""
    v = np.full((p.h, p.w), .55)
    v = np.where(shift(~m, 1, 0) & m, .86, v)
    v = np.where(shift(~m, -1, 0) & m, .40, v)
    p.put(m, tint(v, 'wood'))
    p.put(p.of(0) & ~outside(m), tint(np.full((p.h, p.w), .02), 'wood'))


# --- which part is what: {colour of the Spectrum: material}, then how the
# picture ends: an edge of black around it, and what black inside it is

EYE = solid('white', 5, .35, 1.1, .0, 1)
BERK = {1: solid('berk', 11, .10, .86, .16, 3), 7: EYE, 4: solid('slime', 6)}
BRASS = solid('gold', 3, .16, 1.0, .05, 1)
MOSS, STONE, SAND = lined('moss'), lined('stone', line=.4), lined('wood', 3, body=(.2, .6), line=.3)
SEALED, SEALED_STONE = lined('moss', sealed=True), lined('stone', line=.4, sealed=True)
STEEL = lined('steel', 4, 2, (.10, .42), .5)
MONSTER = {4: solid('slime', 12, .10, .86, .14, 3), 7: solid('white', 3, .2, 1.05, 0, 1), 6: glow('fire'),
           2: solid('red', 4)}
BIRD = {3: solid('magenta', 9, .10, .88, .12, 2), 6: solid('gold', 3, .2, 1.0, 0, 1), 7: EYE}
HOPPER = {7: solid('white', 7, .3, 1.1, 0, 2), 2: solid('red', 4, .15, .95, 0, 1), 4: solid('slime', 6, .15, .85, .1),
          6: solid('gold', 4, .12, .95, .1, 1), 1: solid('boot', 4, .05, 1.0, .1, 1)}
DRUTT = {6: solid('gold', 5, .12, 1.0, .15, 2), 7: solid('white', 3, .4, 1.1, 0, 1), 3: solid('magenta', 3, .3, .9)}
WORM = {3: solid('magenta', 3, .14, 1.0, .05, 1), 7: solid('white', 3, .5, 1.1, 0, 1)}

LOOKS = (
    # from, to, materials, black edge
    (0x9207, 0x9C1F, BERK, 1),
    (0x9C20, 0x9D0E, {7: solid('bone', 3, .15, 1.05, .1, 1), 6: solid('wood', 3, .35, 1.0, .1, 1)}, 1),
    (0x9D0F, 0x9D2C, {6: lined('wood', 5, 2, (.14, .5), .42)}, 1),
    (0x9D2D, 0x9D4A, {6: solid('wood', 2, .3, .95)}, 1),
    (0x9D4B, 0x9D68, {6: lined('wood', 5, 2, (.14, .5), .42)}, 1),
    (0x9D69, 0x9DA1, {6: solid('gold', 5, .12, .92)}, 1),
    (0x9DA2, 0x9DB2, {7: lined('steel', 5, 2, (.16, .55), .42)}, 1),
    (0x9DB3, 0x9DBF, {7: solid('white', 6, .2, 1.05)}, 1),
    (0x9DC0, 0x9DD7, {7: solid('white', 5, .2, 1.05)}, 1),
    (0x9DD8, 0x9E2D, {7: solid('steel', 5, .2, 1.0), 2: solid('red', 5, .3, 1.0)}, 1),
    (0x9E2E, 0x9E3F, {7: solid('bone', 4)}, 1),
    (0x9E40, 0x9EC1, {6: BRASS, 2: solid('red', 9, .05, .75, .12, 2), 7: solid('white', 5, .2, 1.05)}, 1),
    (0x9EC2, 0x9F74, {6: lined('gold', 5, 2, (.2, .55), .4), 5: STEEL, 7: BRASS}, 1),
    (0x9F75, 0x9FBE, {2: lined('red', 9, 3, (.02, .46), .22), 5: glow('ghost')}, 1),
    (0x9FBF, 0xA032, {5: STEEL, 6: glow('fire'), 2: glow('fire')}, 1),
    (0xA033, 0xA03E, {7: solid('white', 5, .2, 1.05)}, 1),
    (0xA03F, 0xA081, {7: solid('steel', 2, .55, 1.05), 4: solid('slime', 6)}, 1),
    (0xA082, 0xA13E, {2: solid('clay', 7, .08, .92, .1), 3: solid('magenta', 3, .15, .95), 7: solid('white', 4, .2, 1.05)}, 1),
    (0xA13F, 0xA165, {5: solid('steel', 3, .3, .9), 7: solid('white', 3), 0: hole}, 0),
    (0xA166, 0xA1EE, {6: solid('wood', 5, .30, .80, .05, 1), 1: barrel,
                      2: solid('clay', 4, .12, .8), 4: solid('slime', 3, .3, 1.0)}, 0),
    (0xA1EF, 0xA200, {4: glow('slime'), 6: glow('gold')}, 0),
    (0xA201, 0xA2A7, {4: MOSS}, 0),
    (0xA2A8, 0xA2F0, {4: lined('moss', sealed=True), 0: fence, 5: window}, 0),
    (0xA2F1, 0xA3D7, {4: joints}, 0),
    (0xA3D8, 0xA3F2, {4: joints}, 0),
    (0xA3F3, 0xA452, {4: boards, 1: solid('berk', 6, .0, .35)}, 0),
    (0xA453, 0xA46B, {4: MOSS}, 0),
    (0xA46C, 0xA507, {4: SEALED}, 0),
    (0xA508, 0xA5B5, {7: SEALED_STONE, 4: SEALED}, 0),
    (0xA5B6, 0xA61B, {4: SEALED, 7: SEALED_STONE}, 0),
    (0xA61C, 0xA64E, {7: SEALED_STONE, 4: SEALED}, 0),
    (0xA64F, 0xA65A, {6: SAND}, 0),
    (0xA65B, 0xA6BA, {4: MOSS, 7: STONE}, 0),
    (0xA6BB, 0xA7C1, {4: SEALED, 7: STONE}, 0),
    (0xA7C2, 0xA7F0, {6: SAND}, 0),
    (0xA7F1, 0xA838, {6: BRASS}, 1),
    (0xA839, 0xA8CB, {1: steps}, 0),
    (0xA8CC, 0xA90A, {4: MOSS, 7: STONE}, 0),
    (0xA90B, 0xA920, {0: cover}, 0),
    (0xA921, 0xA928, {4: moss_dots, 2: flat('clay', .3)}, 0),
    (0xA929, 0xAA27, {1: ice}, 0),
    (0xAA28, 0xAAAA, {4: moss_dots, 2: flat('clay', .3)}, 0),
    (0xBDC3, 0xBDCF, {5: solid('ghost', 8, .1, 1.0, .15, 2)}, 1),
    (0xBDD0, 0xBE6C, {7: solid('white', 3, .4, 1.1)}, 1),
    (0xC102, 0xC2E3, BIRD, 1),
    (0xC70E, 0xCA22, MONSTER, 1),
    (0xCCB9, 0xCE4A, HOPPER, 1),
    (0xD234, 0xD3C7, DRUTT, 1),
    (0xD67D, 0xD7CC, WORM, 1),
)


def paint(p, cells):
    pose = Pose(cells)
    for first, last, parts, edge in LOOKS:
        if first <= p <= last:
            break
    else:
        raise SystemExit(f'{p:04X} has no materials')
    for colour, material in parts.items():
        m = pose.of(colour) & (pose.there if colour else True)
        if colour:
            m &= pose.colour > 0
        if m.any():
            material(pose, m)
    left = pose.of(*[c for c in range(1, 8) if c not in parts]) & (pose.out == TRANSPARENT)
    if left.any():
        print(f'{p:04X}: colours {sorted(set(pose.colour[left]))} have no material')
        pose.put(left, 7)
    if not edge and first >= 0xA201:
        # walls and floors hide what is behind their black cells
        for c, x, y in pose.cells:
            if c.black:
                part = pose.out[y:y + 8, x:x + 8]
                part[part == TRANSPARENT] = BEHIND
    if edge:
        body = (pose.out != TRANSPARENT)
        inside = ~outside(close(body, 2))
        pose.put(pose.there & ~body & inside, BLACK)
        body = (pose.out != TRANSPARENT)
        pose.put(pose.there & ~body & grow(body), BLACK)
    return pose


def png(path, out):
    im = Image.fromarray(out.astype(np.uint8), 'P')
    im.putpalette([v for c in COLOURS for v in c])
    im.info.pop('transparency', None)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    im.save(path)


def sign():
    """The sign of the title, 9 x 6 characters: its light only. The program puts
    a ramp of 8 colours in the place of `bone`."""
    m = np.zeros((48, 72), bool)
    for i in range(54):
        m[i // 9 * 8:i // 9 * 8 + 8, i % 9 * 8:i % 9 * 8 + 8] = ~np.array(tape.bits_at(0xF741 + (i + 1) * 8), bool)
    v = .12 + .85 * round_light(m, 4, 1) - .2 * (np.arange(48)[:, None] / 47 - .3)
    px = np.where(m, tint(v, 'bone'), BLACK)
    return np.concatenate([px[i // 9 * 8:i // 9 * 8 + 8, i % 9 * 8:i % 9 * 8 + 8] for i in range(54)])


def main():
    path = os.path.join(tape.TOP, 'art', 'front', 'sign.png')
    if not os.path.exists(path):
        png(path, sign())
    for p in tape.roots():
        try:
            forms = tape.poses(p)
        except tape.Bad:
            continue
        for n, cells in enumerate(forms):
            path = os.path.join(ART, f'{p:04X}-{n}.png')
            if not os.path.exists(path):
                png(path, paint(p, cells).out)


if __name__ == '__main__':
    main()
