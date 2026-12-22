#!/usr/bin/env python3
"""Bakes the "3D" icon style: each shaded icon lit from 16 directions (0 = light from straight above,
then clockwise in 22.5 degree steps). The watch picks the direction from the icon towards the sun on
the map, so the shading follows the sun.

Writes resources/data/icons3d.bin (same layout as icons.bin) and src/c/gen_icons3d.h. The watch keeps only
the small header in memory and reads each icon from flash when it draws it.

    python3 tools/gen_icons3d.py
"""
import math, os, struct, sys
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ICONS = os.path.join(ROOT, 'resources', 'icons')
BIN = os.path.join(ROOT, 'resources', 'data', 'icons3d.bin')
HDR = os.path.join(ROOT, 'src', 'c', 'gen_icons3d.h')

# Palette letters (Pebble's 64 colours).
K = dict(D=(170, 0, 0), R=(255, 0, 0), P=(255, 170, 170), W=(255, 255, 255), G=(170, 170, 170), g=(85, 85, 85),
         b=(0, 85, 170), U=(85, 170, 255), u=(170, 255, 255), Y=(255, 255, 170), O=(255, 170, 0), B=(170, 85, 0),
         k=(0, 0, 0))


def argb(c):
    r, g, b = (min(3, int(round(v / 85))) for v in c)
    return 0xC0 | (r << 4) | (g << 2) | b


def rows(name, black=False):
    """'#' for lit pixels; with black=True, 'k' for the black pixels too (the sun icons' triangles)."""
    im = Image.open(os.path.join(ICONS, name + '.png')).convert('RGBA')
    out = []
    for y in range(im.height):
        r = ''
        for x in range(im.width):
            p = im.getpixel((x, y))
            r += '.' if p[3] < 128 else ('#' if max(p[:3]) > 40 else ('k' if black else '.'))
        out.append(r)
    return out


def normals(M):
    """A rounded height for each pixel (its distance to the outline) and its slope."""
    w, h = len(M[0]), len(M)
    on = lambda x, y: 0 <= x < w and 0 <= y < h and M[y][x] == '#'
    out = [(x, y) for x in range(-3, w + 3) for y in range(-3, h + 3) if not on(x, y)]
    H = {(x, y): math.sqrt(min(min((x - a) ** 2 + (y - b) ** 2 for a, b in out), 16)) if on(x, y) else 0
         for x in range(-3, w + 3) for y in range(-3, h + 3)}
    N = {}
    for y in range(h):
        for x in range(w):
            if on(x, y):
                gx = (H[x + 1, y] - H[x - 1, y]) * 2 + H[x + 1, y - 1] - H[x - 1, y - 1] + H[x + 1, y + 1] - H[x - 1, y + 1]
                gy = (H[x, y + 1] - H[x, y - 1]) * 2 + H[x + 1, y + 1] - H[x + 1, y - 1] + H[x - 1, y + 1] - H[x - 1, y - 1]
                N[x, y] = (-gx / 8, -gy / 8)
    return N


def shade(M, deg, cols):
    """Solid icons (heart, umbrella canopy): dark edge away from the light, and a glint towards it.
    cols: dark, base, light, white."""
    N = normals(M); t = math.radians(deg); lx, ly = math.sin(t), -math.cos(t)
    a = [['.'] * len(M[0]) for _ in M]
    for (x, y), n in N.items():
        a[y][x] = cols[0] if n[0] * lx + n[1] * ly < -.42 else cols[1]
    w, h = len(M[0]), len(M); cx, cy = (w - 1) / 2, (h - 1) / 2 - (.8 if h > 6 else 0)
    inner = [p for p in N if all((p[0] + i, p[1] + j) in N for i, j in ((1, 0), (-1, 0), (0, 1), (0, -1)))]
    if inner:
        gx, gy = max(inner, key=lambda p: (p[0] - cx) * lx + (p[1] - cy) * ly - .12 * abs((p[0] - cx) * ly - (p[1] - cy) * lx))
        for i, j in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            if (gx + i, gy + j) in N and i * lx + j * ly > -.5: a[gy + j][gx + i] = cols[2]
        a[gy][gx] = cols[3]
    return [''.join(r) for r in a]


def ball(n, deg, pick):
    c = (n - 1) / 2; t = math.radians(deg); lx, ly = math.sin(t), -math.cos(t); a = []
    for y in range(n):
        r = ''
        for x in range(n):
            dx, dy = (x - c) / (n / 2), (y - c) / (n / 2); q = dx * dx + dy * dy
            r += '.' if q > 1 else pick(dx * lx * .85 + dy * ly * .85 + math.sqrt(max(0, 1 - q)) * .45, x, y)
        a.append(r)
    return a


def orb(deg, name):   # sunrise / sunset: a lit ball in the icon's outline, the black triangle kept
    s = rows(name, black=True)
    b = ball(len(s), deg, lambda v, x, y: 'W' if v > .92 else 'Y' if v > .45 else 'O' if v > -.1 else 'B')
    return [''.join(c if s[y][x] == '#' else 'k' if s[y][x] == 'k' else '.' for x, c in enumerate(r)) for y, r in enumerate(b)]


def wsun(deg):   # the sunny weather icon: a lit ball with short rays
    b = ball(8, deg, lambda v, x, y: 'W' if v > .92 else 'Y' if v > .35 else 'O'); o = [['.'] * 12 for _ in range(12)]
    for y, r in enumerate(b):
        for x, c in enumerate(r): o[y + 2][x + 2] = c
    for x, y in ((0, 5), (11, 5), (5, 0), (5, 11), (1, 1), (10, 1), (1, 10), (10, 10)): o[y][x] = 'Y'
    return [''.join(r) for r in o]


def emboss(name, deg, lit='W', dark='G'):
    """Thin line icons: a pixel with more of the icon on its sunny side turns grey (it's in that part's shadow)."""
    s = rows(name); t = math.radians(deg); dx, dy = round(math.sin(t) * 1.2), round(-math.cos(t) * 1.2)
    w, h = len(s[0]), len(s); o = []
    for y in range(h):
        r = ''
        for x in range(w):
            if s[y][x] != '#': r += '.'; continue
            X, Y = x + dx, y + dy
            r += dark if 0 <= X < w and 0 <= Y < h and s[Y][X] == '#' else lit
        o.append(r)
    return o


def wave(deg, name):
    """Tide waves: crests catch the light, and the slopes facing the sun are lighter than the far ones."""
    s = rows(name); l = math.sin(math.radians(deg)); o = []
    for y, r in enumerate(s):
        t = ''
        for x, c in enumerate(r):
            if c != '#': t += '.'
            elif y == 0 or s[y - 1][x] != '#' and not (x > 0 and s[y - 1][x - 1] == '#' and x + 1 < len(r) and s[y - 1][x + 1] == '#'):
                t += 'u' if (y == 0 or all(s[yy][x] != '#' for yy in range(max(0, y - 2), y))) and y in (2, 3, 6, 7) else ('U' if (x % 6 < 3) == (l < 0) else 'b')
            else: t += 'U' if (x % 6 < 3) == (l < 0) else 'b'
        o.append(t)
    return o


def heart(deg): return shade(rows('heart'), deg, 'DRPW')


def umbrella(deg, blue):
    s = rows('umbrella'); top = shade(s[:4], deg, 'bUuW' if blue else 'GWWW')
    return top + [r.replace('#', 'W') for r in s[4:]]


SETS = [   # (name for the header, art function)
    ('HEART', heart),
    ('UMBRELLA', lambda d: umbrella(d, False)),
    ('UMBRELLA_BLUE', lambda d: umbrella(d, True)),
    ('SUN_UP', lambda d: orb(d, 'sun_up')),
    ('SUN_DOWN', lambda d: orb(d, 'sun_down')),
    ('WX_SUN', wsun),
    ('GLOBE', lambda d: emboss('globe', d)),
    ('BT', lambda d: emboss('bt', d)),
    ('WALK', lambda d: emboss('walk', d)),
    ('SLEEP', lambda d: emboss('sleep', d)),
    ('TIDE_HI', lambda d: wave(d, 'tide_hi')),
    ('TIDE_LO', lambda d: wave(d, 'tide_lo')),
]


def main():
    icons = []
    for _, fn in SETS:
        for d in range(16):
            art = fn(d * 22.5)
            w, h = len(art[0]), len(art)
            icons.append((w, h, bytes(0 if c == '.' else argb(K[c]) for r in art for c in r)))
    assert len(icons) < 256
    out = bytearray([len(icons)]); data = bytearray()
    for w, h, px in icons:
        out += struct.pack('<BBH', w, h, len(data)); data += px
    open(BIN, 'wb').write(bytes(out) + bytes(data))
    lines = ['// Generated by tools/gen_icons3d.py: the 3D icons in icons3d.bin, 16 light directions each (0 = from above, clockwise).',
             '#pragma once', '#define IC3D_DIRS 16']
    for k, (name, _) in enumerate(SETS):
        lines.append('#define IC3D_%s %d' % (name, 16 * k))
    open(HDR, 'w').write('\n'.join(lines) + '\n')
    print('icons:', len(icons), 'bytes:', len(out) + len(data))


if __name__ == '__main__':
    main()
