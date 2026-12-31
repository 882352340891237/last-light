#!/usr/bin/env python3
"""Makes the watch's fonts, icons, colours and maps.

    python3 tools/gen_assets.py            fonts.bin, icons.bin, colours.bin and src/c/gen_layout.h
    python3 tools/gen_assets.py FOLDER     also map_eq.bin, map_rb.bin (flat, Robinson), cities_eq.bin and cities_rb.bin

Needs numpy and Pillow (pip install numpy pillow). Run gen_seasons.py and then gen_antarctica.py after making the maps, and
gen_icons3d.py after changing an icon in resources/icons. The inputs in FOLDER aren't in the repository, because they're large:

    land.json           Natural Earth land, 1:50 million, as GeoJSON (public domain)
    deserts.json        Natural Earth geography regions, ne_10m_geography_regions_polys, as GeoJSON
    places.json         Natural Earth ne_50m_populated_places_simple, as GeoJSON
    snow.npy            12 x 721 x 1440: the share of years with snow on the 15th of each month (ERA5)
    elevation.npy       721 x 1440, in metres (ERA5), and so are these, by the names that ERA5 gives them:
    high_vegetation_cover.npy, low_vegetation_cover.npy, lake_cover.npy, model_bathymetry.npy, land_sea_mask.npy

ERA5 is from the Copernicus Climate Change Service. Its grid is in map_grid.Grid.era5_cells().
"""
import json
import os
import struct
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFont

import flat_icons
import map_data
import map_grid
from map_grid import MAP_HEIGHT, MAP_WIDTH, Grid
from pebble_colours import BLACK, DISPLAYED, OPAQUE, ROOT, nearest

RESOURCES = os.path.join(ROOT, 'resources')
OUTPUT = map_data.FOLDER
HEADER = os.path.join(ROOT, 'src', 'c', 'gen_layout.h')

# Where the parts of the face are. The C code gets these through gen_layout.h.
LAYOUT = {
    'MAP_X': 34, 'MAP_Y': 0, 'ROW_H': 17, 'BOX_H': 90, 'TL_ROWS': 3,   # TL: the block to the left of the map
    'BOX_TIME_Y': 4, 'BOX_LINE_Y': 66, 'BOX_DATE_Y': 71,               # in the time box, at its full size
}
PLATE_SIZE = 87         # covers the map and the row under it
SMALL_PLATE_SIZE = 79   # when the time box is right under the map
SLOPE_SCALE = 64        # a slope in the map files, as a whole number
SLOPE_EXAGGERATION = 70.0   # at the map's scale, real slopes are far too gentle to see


def write(name, data):
    with open(os.path.join(OUTPUT, name), 'wb') as file:
        file.write(data)
    print(name, len(data), 'bytes')


# ---- Fonts

LETTERS = ''.join(chr(code) for code in range(32, 127)) + '°'
TEXT_FONT, DIGIT_FONT = 'TerminessNerdFontMono-Bold.ttf', 'DSEG7ClassicMini-Bold.ttf'
FONTS = (   # file, size, letters, the letter whose top is a line's y, width; gfx.h names them in the same order
    (TEXT_FONT, 18.5, LETTERS, 'H', 1),
    (TEXT_FONT, 14.5, LETTERS, 'H', 1),
    (TEXT_FONT, 22.5, LETTERS, 'H', 1),
    (DIGIT_FONT, 57, '0123456789: !', '8', 1),
    (DIGIT_FONT, 16, '0123456789- ', '8', 1),
    (DIGIT_FONT, 48, '0123456789:!', '8', 1),
    (DIGIT_FONT, 35, '0123456789:!', '8', 1),
    (DIGIT_FONT, 22, '0123456789', '8', 0.9),   # the seconds are narrow, for the room beside a 24-hour time
    (DIGIT_FONT, 30, '0123456789', '8', 0.68),
)


def render_font(name, size, letters, tallest, width_factor):
    """[(code, width in quarter pixels, left, top, width, height, pixels)], and how far below the font's own top capitals start."""
    MARGIN, SHADE_STEP = 50, 255 / 3   # two bits for a pixel: clear, and three shades
    font = ImageFont.truetype(os.path.join(RESOURCES, 'fonts', name), size)

    def draw(letter):
        picture = Image.new('L', (200, 200))
        ImageDraw.Draw(picture).text((MARGIN, MARGIN), letter, font=font, fill=255)
        if width_factor == 1:
            return picture
        squeeze = (1 / width_factor, 0, MARGIN - MARGIN / width_factor, 0, 1, 0)   # keeps the margin where it is
        return picture.transform(picture.size, Image.Transform.AFFINE, squeeze, Image.Resampling.BICUBIC)

    capital_top = draw(tallest).getbbox()[1] - MARGIN
    ruler = ImageDraw.Draw(Image.new('L', (1, 1)))
    glyphs = []
    for letter in letters:
        shades = np.rint(np.array(draw(letter)) / SHADE_STEP).astype(np.uint8)
        advance = int(round(ruler.textlength(letter, font=font) * width_factor * 4))
        rows, columns = np.nonzero(shades)
        if len(rows) == 0:
            glyphs.append((ord(letter), advance, 0, 0, 0, 0, b''))
            continue
        left, top = columns.min(), rows.min()
        ink = shades[top:rows.max() + 1, left:columns.max() + 1]
        height, width = ink.shape
        row_bytes = (width + 3) // 4
        pixels = bytearray(row_bytes * height)
        for y in range(height):
            for x in range(width):
                pixels[y * row_bytes + x // 4] |= int(ink[y, x]) << (6 - 2 * (x % 4))
        glyphs.append((ord(letter), advance, left - MARGIN, top - MARGIN - capital_top, width, height, bytes(pixels)))
    return glyphs, capital_top


def pack_fonts(fonts):
    """u8 number of fonts, and a u16 offset for each. A font: u8 number of glyphs, for each u8 code (Latin-1), u8 advance,
    i8 left, i8 top, u8 width, u8 height, u16 offset of its pixels; then the pixels."""
    packed = []
    for glyphs in fonts:
        head, pixels = bytearray([len(glyphs)]), bytearray()
        for *metrics, data in glyphs:
            head += struct.pack('<BBbbBBH', *metrics, len(pixels))
            pixels += data
        packed.append(bytes(head + pixels))
    file = bytearray([len(packed)])
    offset = 1 + 2 * len(packed)
    for font in packed:
        file += struct.pack('<H', offset)
        offset += len(font)
    return bytes(file) + b''.join(packed)


# ---- Icons

ICON_FILES = ('sun_up', 'sun_down', 'globe', 'umbrella', 'tide_hi', 'tide_lo', 'walk', 'sleep', 'heart', 'bt')


def make_icons():   # {name: picture}, in the order of their numbers
    icons = {}
    for name in ICON_FILES:
        icons[name] = Image.open(os.path.join(RESOURCES, 'icons', name + '.png')).convert('RGBA')
    for kind in flat_icons.WEATHER:
        icons['wx_' + kind] = flat_icons.weather_icon(kind)
    for strength in range(4):
        icons['wind%d' % strength] = flat_icons.wind_icon(strength)
    icons['sunmark'] = flat_icons.sun_marker()
    icons['plate'] = flat_icons.compass_plate(PLATE_SIZE)[0]
    icons['plate_small'] = flat_icons.compass_plate(SMALL_PLATE_SIZE)[0]
    return icons


def pack_icons(icons):
    """u8 number of icons, for each u8 width, u8 height, u16 offset; then a byte for each pixel, 0 for a clear one."""
    head, pixels = bytearray([len(icons)]), bytearray()
    for icon in icons:
        head += struct.pack('<BBH', icon.width, icon.height, len(pixels))
        for red, green, blue, alpha in np.array(icon).reshape(-1, 4).tolist():
            pixels.append(OPAQUE | nearest((red, green, blue)) if alpha >= 128 else 0)
    return bytes(head + pixels)


# ---- Colours of the map: for each way of showing night, what every kind of ground looks like in every light

BANDS = 5     # of light: day, three of twilight, night
HEIGHTS = 3   # low, high, very high
SHADES = 3    # no slope, away from the sun, towards the sun
NAVY = (0, 30, 65)
NIGHTS = (   # the NIGHT setting: how far each band is from day (0) to night (1), and the colour of the sea at night
    ((0, 0.35, 0.65, 0.85, 1), NAVY),
    ((0, 0.5, 0.8, 0.95, 1), NAVY),
    ((0, 0.35, 0.65, 0.85, 1), BLACK),
    ((0, 0.5, 0.8, 0.95, 1), BLACK),
    ((0, 0.42, 0.72, 0.9, 1), BLACK),
    ((0, 0.5, 0.8, 0.95, 1), 'staged'),   # navy through twilight, then black
)
GREEN_BY_HEIGHT = ((142, 227, 145), (200, 200, 120), (170, 120, 70))   # as on a school map: green, khaki, brown


def mix(day, night, share):
    return [a * (1 - share) + b * share for a, b in zip(day, night)]


def scaled(colour, factor):
    return [value * factor for value in colour]


def shaded_land(colour, shade):
    if shade == 1:
        return scaled(colour, 0.6)
    if shade == 2:
        return mix(colour, (255, 255, 255), 0.4)
    return colour


def plain_colours(night, has_height_colours):
    """Sea, land and snow in colour: [surface][height][shade][band]. Snow has no colours by height, so that it stays white."""
    shares, night_sea = night
    is_staged = night_sea == 'staged'
    sea = NAVY if is_staged else night_sea or (0, 0, 0)
    colours = bytearray()
    for surface in ('sea', 'land', 'snow'):
        for height in range(HEIGHTS):
            for shade in range(SHADES):
                for band, share in enumerate(shares):
                    if surface == 'sea':
                        colour = mix((0, 67, 135), sea, share)
                        if is_staged and band == BANDS - 1:
                            colour = (0, 0, 0)
                    elif surface == 'land':
                        day = GREEN_BY_HEIGHT[height] if has_height_colours else GREEN_BY_HEIGHT[0]
                        colour = mix(day, (43, 74, 44), share)
                        if height and not has_height_colours:
                            colour = scaled(colour, (0.8, 0.55)[height - 1])
                        colour = shaded_land(colour, shade)
                    else:
                        colour = scaled(mix((255, 255, 255), (84, 84, 84), share), 0.67 if shade == 1 else 1)
                    colours.append(OPAQUE | nearest([int(value) for value in colour]))
    return bytes(colours)


def grey_colours(night):
    """The same without colour, from the four greys."""
    GREYS = {0: 0b000000, 84: 0b010101, 171: 0b101010, 255: 0b111111}
    LEVELS = {'sea': (0, 0), 'land': (171, 84), 'snow': (255, 171)}   # by day, at night
    colours = bytearray()
    for surface, (day, dark) in LEVELS.items():
        for height in range(HEIGHTS):
            for shade in range(SHADES):
                for band, share in enumerate(night[0]):
                    level = day * (1 - share) + dark * share
                    if surface == 'land':
                        if height and band == 0:
                            level = 84
                        level = level * (1, 0.45, 1.6)[shade]
                    elif surface == 'snow' and shade == 1:
                        level *= 0.67
                    level = min(255, int(level))
                    colours.append(OPAQUE | GREYS[min(GREYS, key=lambda grey, level=level: abs(grey - level))])
    return bytes(colours)


DEEP, SHELF, GRASS, FOREST, ARID, TUNDRA, SNOW = range(7)
ATLAS_DAY = {DEEP: (0, 67, 135), SHELF: (0, 120, 160), GRASS: (120, 190, 80), FOREST: (40, 120, 55), ARID: DISPLAYED[0b101000],
             TUNDRA: (130, 160, 120), SNOW: (255, 255, 255)}
DARKEST_GREEN, DARKEST_OLIVE = 0b000100, 0b010100


def atlas_colours(night):
    """The atlas style: [surface][height][shade][band]. Lakes look like the shelf."""
    shares, night_sea = night
    is_staged = night_sea == 'staged'
    sea = NAVY if is_staged else night_sea or (0, 0, 0)
    dark = {surface: tuple(int(value * 0.3) for value in day) for surface, day in ATLAS_DAY.items()}
    dark.update({DEEP: sea, SHELF: tuple(value + 12 for value in sea), SNOW: (84, 84, 84), ARID: (85, 85, 0)})
    colours = bytearray()
    for surface, day in ATLAS_DAY.items():
        is_land = GRASS <= surface <= TUNDRA
        for height in range(HEIGHTS):
            for shade in range(SHADES):
                for band, share in enumerate(shares):
                    colour = mix(day, dark[surface], share)
                    if surface <= SHELF and is_staged and band == BANDS - 1:
                        colour = (0, 0, 0)
                    if is_land:
                        if height and band == 0:   # paler with height by day, darker at night
                            colour = mix(colour, (150,) * 3, 0.15) if height == 1 else mix(colour, (140,) * 3, 0.4)
                        elif height:
                            colour = scaled(colour, 0.85 if height == 1 else 0.7)
                        colour = shaded_land(colour, shade)
                    elif surface == SNOW and shade == 1:
                        colour = scaled(colour, 0.67)
                    index = nearest([int(value) for value in colour])
                    if is_land and index == BLACK:   # black land looks like a hole
                        index = DARKEST_OLIVE if surface == ARID else DARKEST_GREEN
                    colours.append(OPAQUE | index)
    return bytes(colours)


def make_colours(night):   # in the order of the MAP_STYLE setting
    return plain_colours(night, False) + grey_colours(night) + atlas_colours(night) + plain_colours(night, True)


# ---- The maps

HIGH, VERY_HIGH, HILLS_FROM = 1200, 2500, 500   # metres
CITY_STEPS = 256   # to a pixel, for the places of the city lights: city_lights.c
IS_LAND, HEIGHT_SHIFT, HAS_SLOPE, IS_INSIDE, KIND_SHIFT = 1, 1, map_data.HAS_SLOPE, 16, 5   # a pixel's flags: map_file.h
SEA_DEEP, SEA_SHELF = 0, 1
LAND_GRASS, LAND_FOREST, LAND_ARID, LAND_TUNDRA, LAND_LAKE, LAND_ICE = range(6)


def read_features(folder, name):
    with open(os.path.join(folder, name), encoding='utf8') as file:
        return json.load(file)['features']


def outlines(feature):
    """The outer rings of a GeoJSON feature. Lakes and other holes don't matter at this size."""
    geometry = feature['geometry']
    polygons = geometry['coordinates'] if geometry['type'] == 'MultiPolygon' else [geometry['coordinates']]
    return [polygon[0] for polygon in polygons]


def draw_land(rings, grid):
    """Which pixels are land: those with at least 43% of it, which keeps islands without closing straits."""
    SHARE = 110
    if grid.projection == 'flat':
        north, south, samples = map_grid.FLAT_NORTH, map_grid.FLAT_SOUTH, 4
        picture = Image.new('L', (MAP_WIDTH * samples, MAP_HEIGHT * samples), 0)
    else:
        north, south = 90, -90
        picture = Image.new('L', (3600, 1800), 0)
    draw = ImageDraw.Draw(picture)
    for ring in rings:
        longitude, latitude = np.array([point[0] for point in ring]), np.array([point[1] for point in ring])
        draw.polygon(list(zip((longitude + 180) / 360 * picture.width, (north - latitude) / (north - south) * picture.height)), fill=255)
    if grid.projection == 'flat':
        return np.roll(np.array(picture.resize((MAP_WIDTH, MAP_HEIGHT), Image.BOX)) >= SHARE, -map_grid.CUT_COLUMNS, axis=1)
    fine = Grid(grid.projection, 4)
    is_land = np.array(picture)[fine.raster_cells(picture.height, picture.width)] > 127
    return fine.mean(is_land & fine.is_inside) >= SHARE / 255


def slopes(heights, grid):
    """How steep each pixel is towards the east and the north."""
    METRES_PER_DEGREE = 111e3
    southwards, eastwards = np.gradient(heights)
    width = 360 / (MAP_WIDTH * grid.row_lengths[:, None]) * METRES_PER_DEGREE * np.cos(np.radians(grid.latitude))
    height = (map_grid.FLAT_NORTH - map_grid.FLAT_SOUTH) / MAP_HEIGHT * METRES_PER_DEGREE

    def pack(slope):
        return np.clip(np.round(slope * SLOPE_EXAGGERATION * SLOPE_SCALE), -127, 127).astype(np.int8)
    return pack(eastwards / np.maximum(width, 1e3)), pack(-southwards / height)


def draw_deserts(folder):
    """Natural Earth's named deserts, as an ERA5 field. Their shrubs count as cover in ERA5, so it doesn't see them."""
    NOT_DESERTS = {'CAATINGAS', 'PUNJAB'}   # dry forest and farmland
    picture = Image.new('L', (1440, 721), 0)
    draw = ImageDraw.Draw(picture)
    for feature in read_features(folder, 'deserts.json'):
        if feature['properties'].get('FEATURECLA') != 'Desert' or feature['properties'].get('NAME') in NOT_DESERTS:
            continue
        for ring in outlines(feature):
            draw.polygon([((longitude + 180) / 0.25, (90 - latitude) / 0.25) for longitude, latitude in ring], fill=1)
    return np.roll(np.array(picture, np.float32), -720, axis=1)


def ground_kinds(folder, is_land, grid, average):
    """The kind of sea or land of each pixel, for the atlas style. average() makes an ERA5 field into pixels."""
    def field(name):
        return np.load(os.path.join(folder, name + '.npy'))
    land_share = field('land_sea_mask')
    high, low, lake, land = average(field('high_vegetation_cover')), average(field('low_vegetation_cover')), average(field('lake_cover')), average(land_share)
    is_shallow = average(((field('model_bathymetry') < 200) | (land_share > 0.5)).astype(np.float32)) > 0.5
    # The covers are shares of the whole cell, so coasts and small islands would look bare: compare with the land in it.
    bare = np.clip(1 - (high + low) / np.maximum(land, 0.2), 0, 1)
    is_forest = high > 0.45
    kinds = np.where(is_forest, LAND_FOREST, LAND_GRASS)
    kinds[(bare > 0.6) & ~is_forest & (land > 0.6)] = LAND_ARID
    kinds[(average(draw_deserts(folder)) > 0.5) & ~is_forest] = LAND_ARID
    kinds[(np.abs(grid.latitude) > 60) & ~is_forest] = LAND_TUNDRA
    kinds[lake > 0.5] = LAND_LAKE
    return np.where(is_land, kinds, np.where(is_shallow, SEA_SHELF, SEA_DEEP)).astype(np.uint8)


def pixel_flags(heights, is_land, grid):
    band = np.where(heights > VERY_HIGH, 2, np.where(heights > HIGH, 1, 0)) * is_land
    flags = is_land * IS_LAND | band << HEIGHT_SHIFT | (is_land & (heights > HILLS_FROM)) * HAS_SLOPE | grid.is_inside * IS_INSIDE
    return flags.astype(np.uint8)


def make_map(folder, projection, rings):
    """The map without seasons, which gen_seasons.py adds."""
    grid, fine = Grid(projection), Grid(projection, 4)
    cells = fine.era5_cells()

    def average(field):
        return fine.mean(field[cells])
    is_land = draw_land(rings, grid) & grid.is_inside
    heights = average(np.load(os.path.join(folder, 'elevation.npy')).astype(np.float32))
    flags = pixel_flags(heights, is_land, grid) | ground_kinds(folder, is_land, grid, average) << KIND_SHIFT
    snow = np.stack([fine.count((month[cells] >= 0.5) & fine.is_inside) * is_land for month in np.load(os.path.join(folder, 'snow.npy'))])
    return map_data.MapData(flags, *slopes(heights, grid), snow, np.zeros_like(snow, bool))


def make_cities(folder, projection):
    """The city lights: u16 number of them, then u16 across, u16 down and u8 whether it's one of the largest.

    The places are in parts of a pixel. The larger sizes of the map draw a light in 1 of the 2 or 3 screen pixels that a
    pixel of the map covers, and from whole pixels, crowded places such as eastern China turned into a regular grid."""
    SMALLEST, LARGE = 1.5e6, 8e6   # people
    row_lengths = Grid(projection).row_lengths
    lights = set()
    for feature in read_features(folder, 'places.json'):
        place = feature['properties']
        latitude, people = place['latitude'], place['pop_max']
        if people < SMALLEST:
            continue
        across = ((place['longitude'] - map_grid.CUT_LONGITUDE) % 360) / 180 - 1   # -1 to 1
        if projection == 'flat':
            row = (map_grid.FLAT_NORTH - latitude) / (map_grid.FLAT_NORTH - map_grid.FLAT_SOUTH) * MAP_HEIGHT
        else:
            row = map_grid.robinson_row(latitude)
        if not 0 <= row < MAP_HEIGHT:
            continue
        column = (across * row_lengths[int(row)] + 1) / 2 * MAP_WIDTH
        lights.add((people > LARGE, int(column * CITY_STEPS), int(row * CITY_STEPS)))   # the largest last, on top
    return struct.pack('<H', len(lights)) + b''.join(struct.pack('<HHB', x, y, is_large) for is_large, x, y in sorted(lights))


# ---- What the C code has to know

def write_header(icon_names, font_tops, colour_bytes):
    lines = ['// Generated by tools/gen_assets.py. Do not edit.', '#pragma once']

    def define(name, value, comment=''):
        lines.append('#define %s %d%s' % (name, value, comment and '  // ' + comment))
    for number, name in enumerate(icon_names):
        define('IC_' + name.upper(), number)
    define('NUM_ICONS', len(icon_names))
    define('MAP_X', LAYOUT['MAP_X'])
    define('MAP_Y', LAYOUT['MAP_Y'])
    define('MAP_W', MAP_WIDTH)
    define('MAP_H', MAP_HEIGHT)
    define('MAP_SOUTH_H', map_grid.SOUTH_HEIGHT, 'the rows below those, on the huge flat map')
    define('MAP_LATN', map_grid.FLAT_NORTH)
    define('MAP_LATS', map_grid.FLAT_SOUTH)
    define('ROB_LATN', map_grid.ROBINSON_NORTH)
    define('ROB_LATS', map_grid.ROBINSON_SOUTH)
    define('MAP_CUT_E6', round(map_grid.CUT_LONGITUDE * 1e6), 'effective left-edge longitude, micro-degrees')
    define('GRAD_SCALE', SLOPE_SCALE)
    for name in ('ROW_H', 'BOX_H', 'TL_ROWS', 'BOX_TIME_Y', 'BOX_LINE_Y', 'BOX_DATE_Y'):
        define(name, LAYOUT[name])
    for prefix, size in (('PLATE', PLATE_SIZE), ('PLATE_SMALL', SMALL_PLATE_SIZE)):
        _, centre, radius = flat_icons.compass_plate(size)
        define(prefix + '_CX', centre)
        define(prefix + '_R', radius)
        define(prefix + '_SIZE', size)
    for name, values, scale in zip(('ROB_LAT_E4', 'ROB_XF_Q16'), map_grid.robinson_rows(np.arange(MAP_HEIGHT) + 0.5), (1e4, 65536)):
        lines.append('static const int32_t %s[MAP_H] = {%s};' % (name, ','.join(str(int(round(value * scale))) for value in values)))
    for number, top in enumerate(font_tops):
        lines.append('// font %d: cap_top=%d' % (number, top))
    define('COLOUR_TABLE', colour_bytes)
    with open(HEADER, 'w', encoding='utf8') as file:
        file.write('\n'.join(lines) + '\n')


def main():
    fonts = [render_font(*font) for font in FONTS]
    write('fonts.bin', pack_fonts([glyphs for glyphs, _ in fonts]))
    icons = make_icons()
    write('icons.bin', pack_icons(icons.values()))
    colours = [make_colours(night) for night in NIGHTS]
    write('colours.bin', b''.join(colours))
    write_header(list(icons), [top for _, top in fonts], len(colours[0]))
    if len(sys.argv) < 2:
        return
    folder = sys.argv[1]
    rings = [ring for feature in read_features(folder, 'land.json') for ring in outlines(feature)]
    for projection, suffix in (('flat', 'eq'), ('robinson', 'rb')):
        map_data.write('map_%s.bin' % suffix, make_map(folder, projection, rings))
        write('cities_%s.bin' % suffix, make_cities(folder, projection))


if __name__ == '__main__':
    main()
