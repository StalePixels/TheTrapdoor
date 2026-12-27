#!/usr/bin/env python3
"""Paints the loading screen of the tape: art/loading/screen.png. The materials
are those of tools/art/paint.py, each in its part of the screen.

usage: tools/art/loading.py"""
import os
import sys

import numpy as np

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(1, HERE)
import paint as p  # noqa: E402
import tape  # noqa: E402
from palette import BLACK  # noqa: E402

SCREEN = 796            # in the tape: 6144 bytes of pixels, 768 of attributes


class Page:
    """As paint.Pose, for a whole screen."""

    def __init__(self, data):
        self.w, self.h = 256, 192
        y, x = np.mgrid[:192, :256]
        a = data[6144 + (y >> 3) * 32 + (x >> 3)]
        self.ink = data[(y & 0xC0) << 5 | (y & 7) << 8 | (y & 0x38) << 2 | x >> 3] >> (7 - (x & 7)) & 1 > 0
        self.colour = np.where(self.ink, a & 7, a >> 3 & 7).astype(int)
        self.there = np.ones((192, 256), bool)
        self.out = np.full((192, 256), p.TRANSPARENT)

    put = p.Pose.put


def main():
    with open(tape.TAP, 'rb') as f:
        data = np.frombuffer(f.read()[SCREEN:SCREEN + 6912], np.uint8)
    s = Page(data)
    y, x = np.mgrid[:192, :256]
    low = y >= 82
    fish = (x < 136) & (y < 84)
    parts = (
        (1, low, p.solid('berk', 12, .10, .88, .12, 3)),
        (1, ~low, p.flat('berk', .30)),
        (2, y >= 0, p.solid('red', 6, .12, .98, .05, 2)),
        (4, y >= 0, p.flat('slime', .55)),
        (5, fish, p.solid('steel', 4, .25, 1.05, .1, 1)),
        (5, ~fish, p.solid('ghost', 7, .12, 1.0, .1, 2)),
        (6, low & (x > 60) & (x < 136), p.solid('gold', 6, .12, 1.0, .1, 2)),
        (6, ~(low & (x > 60) & (x < 136)), p.solid('gold', 2, .5, 1.0, 0, 0)),
        (7, (x < 40) & low, p.solid('bone', 4, .35, 1.05, 0, 1)),
        (7, (x >= 40) | ~low, p.solid('white', 4, .3, 1.1, 0, 1)),
        (3, y >= 0, p.solid('magenta', 4)),
    )
    for colour, where, material in parts:
        m = (s.colour == colour) & where
        if m.any():
            material(s, m)
    s.put(s.out == p.TRANSPARENT, BLACK)
    p.png(os.path.join(tape.TOP, 'art', 'loading', 'screen.png'), s.out)


if __name__ == '__main__':
    main()
