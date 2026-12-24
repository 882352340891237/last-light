#!/usr/bin/env python3
"""Makes the 3D icons: each one lit from 16 directions, so that the watch can light them from where the sun is on the map.

    python3 tools/gen_icons3d.py     writes resources/data/icons3d.bin and src/c/gen_icons3d.h

Needs Pillow. The shapes come from resources/icons, and the weather's from here. icons3d.bin is like icons.bin, but with a
u16 for the number of icons. An angle is where the light comes from: 0 is straight above, then clockwise.
"""
import math
import os
import struct

from PIL import Image

from pebble_colours import OPAQUE, ROOT

DIRECTIONS = 16
NEIGHBOURS = ((1, 0), (-1, 0), (0, 1), (0, -1))
WEATHER_SIZE = 12

# The pictures are lists of strings with a letter for each pixel: these colours, '.' for clear, and '#' in a plain shape.
COLOURS = {
    'D': (170, 0, 0), 'R': (255, 0, 0), 'P': (255, 170, 170), 'W': (255, 255, 255), 'G': (170, 170, 170), 'g': (85, 85, 85),
    'b': (0, 85, 170), 'U': (85, 170, 255), 'u': (170, 255, 255), 'Y': (255, 255, 170), 'O': (255, 170, 0), 'B': (170, 85, 0),
    'k': (0, 0, 0)}

CLOUD = ['....####....', '..#######...', '.##########.', '############', '############', '.##########.']
SMALL_CLOUD = ['...###....', '.#######..', '#########.', '##########', '.########.']
MOON = ['...####.', '.####...', '####....', '###.....', '###.....', '###.....', '####....', '.####..#', '...####.']
SMALL_MOON = ['..###.', '.##...', '##....', '##....', '.##..#', '..###.']
FLAKE = ['....#....', '.#..#..#.', '..#.#.#..', '...###...', '#########', '...###...', '..#.#.#..', '.#..#..#.', '....#....']
SMALL_FLAKE = ['..#..', '#.#.#', '.###.', '#.#.#', '..#..']
DROPS = {
    'RAIN': ['............', '..U...U...U.', '..b...b...b.', '.b...b...b..'],
    'HEAVY_RAIN': ['............', '.U..U..U..U.', '.b..b..b..b.', 'b..b..b..b..'],
    'SLEET': ['............', '..U.......U.', '..b..WW...b.', '.b...WG..b..']}


def read_shape(name):
    picture = Image.open(os.path.join(ROOT, 'resources', 'icons', name + '.png')).convert('RGBA')

    def letter(red, green, blue, alpha):
        return '#' if alpha >= 128 and max(red, green, blue) > 40 else '.'
    return [''.join(letter(*picture.getpixel((x, y))) for x in range(picture.width)) for y in range(picture.height)]


def to_light(angle):   # one step towards the light, as (x, y)
    return math.sin(math.radians(angle)), -math.cos(math.radians(angle))


def draw(shape, pick):   # pick(x, y) gives the letter for each pixel of the shape
    return [''.join('.' if letter == '.' else pick(x, y) for x, letter in enumerate(row)) for y, row in enumerate(shape)]


def slopes(shape):
    """{(x, y): (dx, dy)}: which way each pixel faces, if the shape were a cushion as high as the distance to its edge."""
    FLAT = 16   # at 4 pixels from the edge, squared, it's as high as it gets
    MARGIN = 3
    width, height = len(shape[0]), len(shape)
    places = [(x, y) for x in range(-MARGIN, width + MARGIN) for y in range(-MARGIN, height + MARGIN)]
    solid = {(x, y) for x, y in places if 0 <= x < width and 0 <= y < height and shape[y][x] == '#'}
    outside = [place for place in places if place not in solid]
    heights = {(x, y): math.sqrt(min(FLAT, min((x - a) ** 2 + (y - b) ** 2 for a, b in outside))) if (x, y) in solid else 0 for x, y in places}

    def slope(x, y):   # Sobel's filter
        across = sum(weight * (heights[x + 1, y + i] - heights[x - 1, y + i]) for i, weight in ((-1, 1), (0, 2), (1, 1)))
        down = sum(weight * (heights[x + i, y + 1] - heights[x + i, y - 1]) for i, weight in ((-1, 1), (0, 2), (1, 1)))
        return -across / 8, -down / 8
    return {place: slope(*place) for place in solid}


def cushion(shape, angle, dark, light, limit=-0.3):
    """The side away from the light dark."""
    light_x, light_y = to_light(angle)
    facing = {place: x * light_x + y * light_y for place, (x, y) in slopes(shape).items()}
    return draw(shape, lambda x, y: dark if facing[x, y] < limit else light)


def glossy(shape, angle, dark, base, light, glint):
    """The same, with a glint towards the light."""
    picture = [list(row) for row in cushion(shape, angle, dark, base, limit=-0.42)]
    light_x, light_y = to_light(angle)
    solid = [(x, y) for x in range(len(shape[0])) for y in range(len(shape)) if shape[y][x] == '#']
    middle_x, middle_y = (len(shape[0]) - 1) / 2, (len(shape) - 1) / 2 - (0.8 if len(shape) > 6 else 0)

    def towards_light(place):
        x, y = place[0] - middle_x, place[1] - middle_y
        return x * light_x + y * light_y - 0.12 * abs(x * light_y - y * light_x)
    inner = [(x, y) for x, y in solid if all((x + dx, y + dy) in solid for dx, dy in NEIGHBOURS)]
    if inner:
        glint_x, glint_y = max(inner, key=towards_light)
        for dx, dy in NEIGHBOURS:
            if dx * light_x + dy * light_y > -0.5:
                picture[glint_y + dy][glint_x + dx] = light
        picture[glint_y][glint_x] = glint
    return [''.join(row) for row in picture]


def ball(size, angle, colours, darkest):
    """A lit ball. colours: [(letter, how bright from there on)], brightest first."""
    light_x, light_y = to_light(angle)

    def letter(x, y):
        dx, dy = (x - (size - 1) / 2) / (size / 2), (y - (size - 1) / 2) / (size / 2)
        from_middle = dx * dx + dy * dy
        if from_middle > 1:
            return '.'
        brightness = dx * light_x * 0.85 + dy * light_y * 0.85 + math.sqrt(max(0, 1 - from_middle)) * 0.45
        return next((colour for colour, limit in colours if brightness > limit), darkest)
    return [''.join(letter(x, y) for x in range(size)) for y in range(size)]


def sun_ball(size, angle):
    return ball(size, angle, (('W', 0.92), ('Y', 0.35)), 'O')


def thin(shape, angle):
    """For icons of thin lines: a pixel with more of the icon on its bright side is in the shade of that."""
    step_x, step_y = (round(step * 1.2) for step in to_light(angle))

    def is_solid(x, y):
        return 0 <= x < len(shape[0]) and 0 <= y < len(shape) and shape[y][x] == '#'
    return draw(shape, lambda x, y: 'G' if is_solid(x + step_x, y + step_y) else 'W')


def waves(shape, angle):
    """The tide icons: the crests catch the light, and the slopes that face it are lighter."""
    WAVE = 6   # pixels from one to the next
    CREST_ROWS = (2, 3, 6, 7)
    from_left = to_light(angle)[0] < 0

    def is_solid(x, y):
        return 0 <= x < len(shape[0]) and shape[y][x] == '#'

    def letter(x, y):
        is_top = y == 0 or (not is_solid(x, y - 1) and not (is_solid(x - 1, y - 1) and is_solid(x + 1, y - 1)))
        if is_top and y in CREST_ROWS and not any(is_solid(x, above) for above in range(max(0, y - 2), y)):
            return 'u'
        return 'U' if (x % WAVE < WAVE / 2) == from_left else 'b'
    return draw(shape, letter)


def canvas():
    return [['.'] * WEATHER_SIZE for _ in range(WEATHER_SIZE)]


def put(picture, art, left, top):
    for y, row in enumerate(art, top):
        for x, letter in enumerate(row, left):
            if letter != '.' and 0 <= x < WEATHER_SIZE and 0 <= y < WEATHER_SIZE:
                picture[y][x] = letter


def half_sun(angle, is_rising):
    """Half a sun on the horizon, with an arrow over it."""
    colours, darkest = ((('W', 0.92), ('Y', 0)), 'O') if is_rising else ((('W', 0.95), ('Y', 0.72), ('O', -0.12)), 'B')
    arrow = ['.....W.....', '....WWW....', '...WWWWW...']
    picture = canvas()
    put(picture, arrow if is_rising else arrow[::-1], 0, 0)
    put(picture, ball(11, angle, colours, darkest)[:6], 0, 4)
    put(picture, ['.' * WEATHER_SIZE], 0, 10)
    picture[11] = list('WWWWWWWWWWW.')
    return picture


def full_sun(angle):
    RAYS = ((0, 5), (11, 5), (5, 0), (5, 11), (1, 1), (10, 1), (1, 10), (10, 10))
    picture = canvas()
    put(picture, sun_ball(8, angle), 2, 2)
    for x, y in RAYS:
        picture[y][x] = 'Y'
    return picture


def partly_cloudy(angle, is_day):
    picture = canvas()
    if is_day:
        put(picture, sun_ball(6, angle), 5, 1)
        for x, y in ((4, 1), (11, 1), (8, 0)):
            picture[y][x] = 'Y'
    else:
        put(picture, cushion(SMALL_MOON, angle, 'G', 'W'), 6, 0)
    gap = [row.replace('#', 'k') for row in SMALL_CLOUD]   # a black edge, so that the cloud stands clear
    for dx, dy in ((0, -1), (1, 0), (1, -1)):
        put(picture, gap, dx, 6 + dy)
    put(picture, cushion(SMALL_CLOUD, angle, 'G', 'W'), 0, 6)
    return picture


def weather(kind, angle):
    if kind == 'SUN':
        return full_sun(angle)
    if kind.startswith('PARTLY'):
        return partly_cloudy(angle, kind == 'PARTLY')
    picture = canvas()
    if kind == 'NIGHT':
        put(picture, cushion(MOON, angle, 'G', 'W'), 2, 1)
    elif kind == 'CLOUDY':
        put(picture, cushion(CLOUD, angle, 'G', 'W'), 0, 3)
    elif kind == 'UNKNOWN':
        put(picture, cushion(CLOUD, angle, 'g', 'G'), 0, 3)
    elif kind == 'SNOW':
        put(picture, thin(FLAKE, angle), 1, 1)
    elif kind == 'HEAVY_SNOW':
        for left, top in ((0, 0), (7, 3), (2, 7)):
            put(picture, thin(SMALL_FLAKE, angle), left, top)
    else:
        put(picture, cushion(CLOUD, angle, 'G', 'W'), 0, 0)
        put(picture, DROPS[kind], 0, 7)
    return picture


def umbrella(angle, colours):
    CANOPY = 4   # rows; the handle under it is white
    shape = read_shape('umbrella')
    return glossy(shape[:CANOPY], angle, *colours) + [row.replace('#', 'W') for row in shape[CANOPY:]]


SETS = [   # name in gen_icons3d.h, and what draws it from an angle
    ('HEART', lambda angle: glossy(read_shape('heart'), angle, *'DRPW')),
    ('UMBRELLA', lambda angle: umbrella(angle, 'GWWW')),
    ('UMBRELLA_BLUE', lambda angle: umbrella(angle, 'bUuW')),
    ('SUN_UP', lambda angle: half_sun(angle, True)),
    ('SUN_DOWN', lambda angle: half_sun(angle, False)),
    ('WX_SUN', full_sun),
    *((name.upper(), lambda angle, name=name: thin(read_shape(name), angle)) for name in ('globe', 'bt', 'walk', 'sleep')),
    *((name.upper(), lambda angle, name=name: waves(read_shape(name), angle)) for name in ('tide_hi', 'tide_lo')),
    *(('WX_' + kind, lambda angle, kind=kind: weather(kind, angle)) for kind in
      ('NIGHT', 'PARTLY', 'PARTLY_NIGHT', 'CLOUDY', 'RAIN', 'HEAVY_RAIN', 'SLEET', 'SNOW', 'HEAVY_SNOW', 'UNKNOWN')),
]


def to_byte(letter):
    if letter == '.':
        return 0
    red, green, blue = (level // 85 for level in COLOURS[letter])
    return OPAQUE | red << 4 | green << 2 | blue


def main():
    pictures = [draw_icon(number * 360 / DIRECTIONS) for _, draw_icon in SETS for number in range(DIRECTIONS)]
    head, pixels = bytearray(struct.pack('<H', len(pictures))), bytearray()
    for picture in pictures:
        head += struct.pack('<BBH', len(picture[0]), len(picture), len(pixels))
        pixels += bytes(to_byte(letter) for row in picture for letter in row)
    with open(os.path.join(ROOT, 'resources', 'data', 'icons3d.bin'), 'wb') as file:
        file.write(head + pixels)
    lines = ['// Generated by tools/gen_icons3d.py: the 3D icons in icons3d.bin, %d light directions each (0 = from above, clockwise).' % DIRECTIONS,
             '#pragma once', '#define IC3D_DIRS %d' % DIRECTIONS]
    lines += ['#define IC3D_%s %d' % (name, DIRECTIONS * number) for number, (name, _) in enumerate(SETS)]
    with open(os.path.join(ROOT, 'src', 'c', 'gen_icons3d.h'), 'w', encoding='utf8') as file:
        file.write('\n'.join(lines) + '\n')
    print(len(pictures), 'icons,', len(head) + len(pixels), 'bytes')


if __name__ == '__main__':
    main()
