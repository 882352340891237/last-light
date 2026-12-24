"""The flat icons that are drawn here and not in resources/icons: weather, wind, the map's sun and the small compass."""
import numpy as np
from PIL import Image, ImageDraw

from pebble_colours import displayed

WHITE = (255, 255, 255)
LIGHT_GREY = (171, 171, 171)
DARK_GREY = (84, 84, 84)
SUN_COLOUR = displayed((255, 255, 85))
RAIN_COLOUR = displayed((85, 170, 255))
MARKER_COLOUR = displayed((255, 238, 171))
NORTH_COLOUR = displayed((255, 170, 0))

SUN = ['...y..y...', '..........', 'y..yyyy..y', '...yyyy...', '..yyyyyy..', '..yyyyyy..', '...yyyy...', 'y..yyyy..y', '..........',
       '...y..y...']
MOON = ['...wwww.', '.www....', 'www.....', 'ww......', 'ww......', 'ww......', 'www.....', '.www...w', '...wwww.']
CLOUD = ['....wwww....', '..ww....w...', '.w.......ww.', 'w..........w', 'w..........w', '.wwwwwwwwww.']
SMALL_SUN = ['..y.y.', '......', 'y.yyy.', '..yyyy', 'y.yyyy']
SMALL_MOON = ['..www', '.ww..', 'ww...', 'ww...']
SMALL_CLOUD = ['...www....', '.ww...w...', 'w......ww.', 'w........w', '.wwwwwwww.']
FLAKE = ['....w....', '.w..w..w.', '..w.w.w..', '...www...', 'wwwwwwwww', '...www...', '..w.w.w..', '.w..w..w.', '....w....']
SMALL_FLAKE = ['..w..', 'w.w.w', '.www.', 'w.w.w', '..w..']
DROPS = {
    'rain': ['b...b...b...', '............', '.b...b...b..'],
    'heavy_rain': ['b.b.b.b.b.b.', '.b.b.b.b.b.b', 'b.b.b.b.b.b.', '.b.b.b.b.b.b'],
    'sleet': ['b...w...b...', '............', '.w...b...w..'],
}
WEATHER = ('sun', 'night', 'partly', 'partly_night', 'cloudy', 'rain', 'heavy_rain', 'sleet', 'snow', 'heavy_snow', 'unknown')


def _empty(width, height):
    return Image.new('RGBA', (width, height), (0, 0, 0, 0))


def _put(icon, art, left, top, white=WHITE):
    colours = {'w': white, 'y': SUN_COLOUR, 'b': RAIN_COLOUR}
    for y, row in enumerate(art):
        for x, letter in enumerate(row):
            if letter != '.':
                icon.putpixel((left + x, top + y), colours[letter] + (255,))


def weather_icon(kind):   # one of WEATHER
    icon = _empty(12, 12)
    if kind == 'sun':
        _put(icon, SUN, 1, 1)
    elif kind == 'night':
        _put(icon, MOON, 2, 1)
    elif kind == 'partly':
        _put(icon, SMALL_SUN, 6, 0)
        _put(icon, SMALL_CLOUD, 0, 6)
    elif kind == 'partly_night':
        _put(icon, SMALL_MOON, 6, 1, white=LIGHT_GREY)
        _put(icon, SMALL_CLOUD, 0, 6)
    elif kind == 'cloudy':
        _put(icon, CLOUD, 0, 3)
    elif kind in DROPS:
        _put(icon, CLOUD, 0, 1)
        _put(icon, DROPS[kind], 0, 8)
    elif kind == 'snow':
        _put(icon, FLAKE, 1, 1)
    elif kind == 'heavy_snow':
        for left, top in ((0, 0), (7, 3), (2, 7)):
            _put(icon, SMALL_FLAKE, left, top)
    elif kind == 'unknown':
        _put(icon, CLOUD, 0, 3, white=LIGHT_GREY)
    return icon


def wind_icon(strength):   # 0 calm to 3 strong: more and longer lines, each with a hook
    LINES = (((5, 7), (8, 6)), ((5, 7), (8, 6)), ((3, 8), (6, 6), (9, 7)), ((2, 8), (5, 9), (8, 6), (11, 7)))   # (y, length)
    icon = _empty(12, 12)
    draw = ImageDraw.Draw(icon)
    colour = (WHITE if strength else LIGHT_GREY) + (255,)
    for y, length in LINES[strength]:
        draw.line([(0, y), (length, y)], fill=colour)
        draw.point([(length + 1, y - 1), (length + 1, y - 2), (length, y - 3)], fill=colour)
    return icon


def sun_marker():   # a disc with eight rays of one pixel that don't touch it
    icon = _empty(15, 15)
    draw = ImageDraw.Draw(icon)
    draw.ellipse((3, 3, 11, 11), fill=MARKER_COLOUR + (255,))
    for dx, dy in ((0, -7), (7, 0), (0, 7), (-7, 0), (5, -5), (5, 5), (-5, 5), (-5, -5)):
        draw.point((7 + dx, 7 + dy), fill=MARKER_COLOUR + (255,))
    return icon


def compass_plate(size):
    """What doesn't move in the small compass: a raised grey plate with a ring and four rivets, and a black dial in it.

    Returns the picture, and the dial's centre and radius."""
    BLACK = (0, 0, 0)
    centre = (size - 1) // 2
    radius, ring = centre - 3, size // 2 + 2
    last = size - 1
    plate = _empty(size, size)
    draw = ImageDraw.Draw(plate)

    def circle(target, x, y, r, **colours):
        target.ellipse((x - r, y - r, x + r, y + r), **colours)

    # The plate runs off the top left of the screen, so only the corner at the bottom right is round.
    draw.rounded_rectangle((-8, -8, last, last), radius=6, fill=LIGHT_GREY + (255,))
    for line in ([(0, 0), (size - 3, 0)], [(0, 0), (0, size - 3)]):
        draw.line(line, fill=WHITE + (255,))
    draw.arc((size - 13, size - 13, last, last), 0, 90, fill=DARK_GREY + (255,))
    for line in ([(last, 0), (last, size - 7)], [(0, last), (size - 7, last)]):
        draw.line(line, fill=DARK_GREY + (255,))

    # The ring is a little larger than the plate, and is cut off at its edges.
    outline, inside = Image.new('L', (size, size), 0), Image.new('L', (size, size), 0)
    circle(ImageDraw.Draw(outline), centre, centre, ring, outline=255)
    ImageDraw.Draw(inside).rectangle((1, 1, size - 3, size - 3), fill=255)
    pixels = np.array(plate)
    pixels[np.minimum(np.array(outline), np.array(inside)) > 0] = DARK_GREY + (255,)
    plate = Image.fromarray(pixels)
    draw = ImageDraw.Draw(plate)

    for x, y in ((5, 5), (size - 7, 5), (5, size - 7), (size - 7, size - 7)):
        circle(draw, x, y, 2, outline=DARK_GREY + (255,))
        draw.arc((x - 2, y - 2, x + 2, y + 2), 180, 270, fill=WHITE + (255,))
    circle(draw, centre, centre, radius, fill=BLACK + (255,))
    circle(draw, centre, centre, radius, outline=WHITE + (255,))
    top = centre - radius
    draw.polygon([(centre, top + 5), (centre - 3, top), (centre + 3, top)], fill=NORTH_COLOUR + (255,))
    return plate, centre, radius
