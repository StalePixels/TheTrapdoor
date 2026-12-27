#!/usr/bin/env python3
"""The walls and floors behind the pictures, for each of the six screens. All of
it is ours: the original has black there. It writes data/rooms.bin, one byte for
a pixel, the screens one after the other, and art/rooms/N.png to look at.

usage: tools/art/rooms.py

A screen is 256 x 160. The floor starts at line 128, in the cellar at 120."""
import os
import sys

import numpy as np

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(1, HERE)
from paint import png, tint  # noqa: E402

TOP = os.path.dirname(os.path.dirname(HERE))
W, H, FLOOR = 256, 160, 128


def wall(seed):
    """Large dark stones in rows that are not quite straight. Each has one tone,
    with a light upper edge and a dark joint, and a few have a crack."""
    r = np.random.RandomState(seed)
    v = np.zeros((H, W))
    at = 0
    while at < H:
        tall = r.randint(13, 21)
        edge = at + np.rint(1.6 * np.sin(np.arange(W) / r.randint(14, 30) + r.rand() * 6)).astype(int)
        x0 = -r.randint(0, 20)
        while x0 < W:
            wide = r.randint(18, 40)
            tone = r.choice([.34, .34, .50])
            for c in range(max(x0, 0), min(x0 + wide, W)):
                for row in range(max(edge[c], 0), H):
                    d = row - edge[c]
                    v[row, c] = .12 if not d or c == x0 else tone + (.17 if d == 1 or c == x0 + 1 else 0)
            if r.rand() < .3 and wide > 24:
                c, row = x0 + r.randint(8, wide - 6), at + 3
                for _ in range(r.randint(4, 8)):
                    if 0 <= c < W and row < min(H, at + tall - 2):
                        v[row, c] = .16
                    row += 1
                    c += r.randint(-1, 2)
            x0 += wide
        at += tall
    return v


def floor():
    """Lighter towards the front, in flat bands."""
    v = np.empty((H - FLOOR, W))
    for top, tone in ((0, .25), (2, .5), (17, .75)):
        v[top:] = tone
    return v


def dark(v, x0, y0, x1, y1, deep=.16):
    """An opening: it gets darker away from its edges."""
    y, x = np.mgrid[y0:y1, x0:x1]
    d = np.minimum(np.minimum(x - x0, x1 - 1 - x), (y - y0) + 3)
    v[y0:y1, x0:x1] *= np.clip(.36 - d * .04, deep, 1)


OPENINGS = (
    ((16, 0, 64, 72), (192, 0, 240, 72)),
    ((192, 0, 240, 72),),
    ((30, 42, 64, 78),),
    ((100, 90, 156, 128), (196, 72, 240, 128)),
    ((14, 92, 66, 128), (84, 90, 140, 128)),
)


def sky(out, x0, x1, y1):
    """The evening behind the fence."""
    v = np.repeat(np.linspace(.05, 1.05, y1)[:, None], x1 - x0, 1)
    out[:y1, x0:x1] = tint(np.clip(v, 0, 1), 'sky')


def pit(out):
    """What is under the trap door. The door hides it when it is shut."""
    for y in range(136, 152):
        side = (y - 136) * 7 // 16
        out[y, 104 - side:152 + side] = tint(np.full((1, 48 + 2 * side), 0 if y > 139 else .1), 'wall')


def cellar():
    """The same stones, darker, and slime with ripples."""
    r = np.random.RandomState(5)
    v = wall(45)
    dark(v, 16, 0, 64, 72)
    out = tint(np.where(v > .3, v - .16, v), 'wall')
    s = np.full((H - 120, W), .10)
    s[0] = .02
    for row in range(3, H - 120, 5):
        x = r.randint(0, 20)
        while x < W:
            n = r.randint(12, 40)
            s[row, x:x + n] = .24 + .004 * row
            s[row + 1, x + 2:x + n - 2] = .04
            x += n + r.randint(10, 34)
    return np.concatenate([out[:120], tint(s, 'moss')])


def main():
    rooms = []
    for i, openings in enumerate(OPENINGS):
        v = wall(40 + i)
        for box in openings:
            dark(v, *box)
        out = tint(np.clip(v, 0, 1), 'wall')
        out[FLOOR:] = tint(floor(), 'floor')
        if not i:
            sky(out, 80, 176, 40)
        if i == 2:
            pit(out)
        rooms.append(out)
    rooms.append(cellar())
    with open(os.path.join(TOP, 'data', 'rooms.bin'), 'wb') as f:
        for i, out in enumerate(rooms):
            png(os.path.join(TOP, 'art', 'rooms', f'{i}.png'), out)
            f.write(out.astype(np.uint8).tobytes())


if __name__ == '__main__':
    main()
