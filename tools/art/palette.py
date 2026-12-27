"""The colours of the game: one palette of 256 for everything that shows during
play. A ramp is a row of indexes from dark to light."""

TRANSPARENT = 227
BEHIND = 226            # not a colour: shows the room, but hides what is behind
BLACK = 0
# 0 to 15: the Spectrum's colours, for the texts and the panel
SPECTRUM = [((n >> 1 & 1) * v, (n >> 2 & 1) * v, (n & 1) * v) for v in (182, 255) for n in range(8)]

RAMPS = {
    # name: colours that the ramp goes through, how many steps
    'berk': ([(0, 0, 60), (0, 20, 150), (10, 60, 230), (70, 130, 255), (170, 215, 255)], 12),
    'boot': ([(20, 10, 60), (60, 40, 150), (120, 110, 230), (200, 200, 255)], 7),
    'slime': ([(0, 36, 10), (10, 100, 20), (50, 180, 30), (130, 235, 60), (225, 255, 150)], 11),
    'moss': ([(16, 20, 18), (44, 56, 36), (84, 100, 62), (128, 146, 92), (190, 206, 146)], 10),
    'stone': ([(18, 18, 26), (60, 58, 70), (112, 108, 116), (170, 164, 164), (240, 234, 220)], 11),
    'wood': ([(28, 12, 4), (84, 42, 14), (146, 82, 32), (204, 136, 64), (250, 208, 136)], 11),
    'gold': ([(56, 26, 0), (130, 76, 0), (208, 146, 0), (252, 214, 50), (255, 252, 180)], 11),
    'red': ([(44, 0, 6), (120, 8, 10), (206, 34, 22), (250, 104, 60), (255, 190, 140)], 11),
    'clay': ([(46, 14, 8), (120, 48, 26), (188, 90, 50), (232, 146, 94), (255, 206, 160)], 9),
    'magenta': ([(50, 0, 40), (130, 10, 100), (214, 44, 160), (250, 120, 206), (255, 206, 240)], 10),
    'steel': ([(8, 22, 34), (30, 72, 92), (70, 132, 150), (138, 200, 206), (226, 252, 250)], 10),
    'ghost': ([(0, 60, 90), (30, 150, 170), (110, 226, 226), (220, 255, 250)], 8),
    'bone': ([(70, 62, 60), (140, 130, 116), (206, 198, 176), (252, 250, 236)], 8),
    'white': ([(110, 116, 150), (186, 194, 214), (255, 255, 255)], 6),
    'sky': ([(20, 16, 70), (70, 40, 120), (190, 80, 120), (250, 160, 90), (255, 226, 140)], 14),
    # colours that the Next has, because so dark there are few
    'wall': ([(0, 0, 0), (0, 0, 36), (36, 36, 36), (36, 36, 73), (73, 73, 73), (73, 73, 109), (109, 109, 109)], 7),
    'floor': ([(0, 0, 0), (36, 36, 36), (73, 73, 36), (109, 109, 73), (146, 146, 109)], 5),
    'fire': ([(120, 20, 0), (230, 80, 0), (255, 180, 20), (255, 250, 160)], 8),
}


def _mix(points, n):
    out = []
    for i in range(n):
        t = i * (len(points) - 1) / (n - 1)
        k = min(int(t), len(points) - 2)
        out.append(tuple(round(a + (b - a) * (t - k)) for a, b in zip(points[k], points[k + 1])))
    return out


def _nine(c):
    """The nearest colour of the Next: 3 bits for each part."""
    return tuple(round(round(v / 255 * 7) * 255 / 7) for v in c)


COLOURS = [(0, 0, 0)] * 256
RAMP = {}


def _build():
    at = 16
    for i, c in enumerate(SPECTRUM):
        COLOURS[i] = _nine(c)
    for name, (points, n) in RAMPS.items():
        RAMP[name] = []
        for c in _mix(points, n):
            RAMP[name].append(at)
            COLOURS[at] = _nine(c)
            at += 1
    assert at <= BEHIND, at
    COLOURS[BEHIND] = (182, 0, 255)
    COLOURS[TRANSPARENT] = (255, 0, 255)


_build()


def header():
    """src/game/colours.h: what the program has to know of the palette."""
    text = ('black', 'berk', 'red', 'magenta', 'slime', 'ghost', 'gold', 'bone')
    rows = []
    for name in text:
        r = RAMP.get(name, [BLACK] * 8)
        top = r[-8:] if len(r) >= 8 else r
        # light at the top of a letter; the lightest and the darkest are not used
        rows.append([top[max(len(top) - 2 - i // 2, 0)] for i in range(8)])
    signs = [RAMP[n][-9:][0] for n in ('red', 'magenta', 'slime', 'steel', 'gold')]
    out = ['/* Written by tools/art/palette.py. Do not edit. */', '#ifndef COLOURS_H', '#define COLOURS_H', '',
           f'#define C_CLEAR {TRANSPARENT}', f'#define C_SIGN {RAMP["bone"][0]}', '',
           '/* The eight rows of a letter, for each colour of the Spectrum. */', '#define TEXT_SHADES \\']
    out += ['    { ' + ', '.join(map(str, r)) + ' }' + (', \\' if i < 7 else '') for i, r in enumerate(rows)]
    out += ['', '/* The first of eight colours of the signs, for red to yellow. */',
            '#define SIGN_RAMPS ' + ', '.join(map(str, signs)), '', '#endif', '']
    return '\n'.join(out)


if __name__ == '__main__':
    import os
    import sys
    with open(sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(os.path.abspath(__file__)),
              '..', '..', 'src', 'game', 'colours.h'), 'w') as f:
        f.write(header())
