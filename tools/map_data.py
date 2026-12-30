"""Reads and writes a map's data file, resources/data/map_*.bin, for the tools that make the maps one after the other.

All numbers are little-endian, and src/c/map_file.h has the same layout for the watch:

    u16 width, rows, slopes, snowy    how many there are of the parts below
    u8 flags                          for each pixel: land, height, cover ...
    i8 east, i8 north                 the slope, for each pixel with HAS_SLOPE, in the order of the pixels. Most have none.
    u16 pixel, u8 points[12]          for each pixel that ever has snow: how many of its 16 points do, by month
    u16 seasonal                      the number of the next ones
    u16 pixel, u16 months             for each pixel with an "off season": bit 0 for January (see gen_seasons.py)
"""
import collections
import os
import struct

import numpy as np

from map_grid import MAP_WIDTH
from pebble_colours import ROOT

FOLDER = os.path.join(ROOT, 'resources', 'data')
HAS_SLOPE = 8   # in the flags; the others are in gen_assets.py
MONTHS = 1 << np.arange(12)

# flags, east and north are rows x MAP_WIDTH; snow and is_off are 12 x rows x MAP_WIDTH
MapData = collections.namedtuple('MapData', 'flags east north snow is_off')


def write(name, data):
    has_slope = (data.flags & HAS_SLOPE) != 0
    snow = data.snow.reshape(12, -1).astype(np.uint8)
    months = (data.is_off.reshape(12, -1) * MONTHS[:, None]).sum(0)
    snowy, seasonal = np.nonzero(snow.any(0))[0], np.nonzero(months)[0]
    file = struct.pack('<4H', MAP_WIDTH, len(data.flags), has_slope.sum(), len(snowy)) + data.flags.astype(np.uint8).tobytes()
    file += np.stack([data.east[has_slope], data.north[has_slope]], axis=1).astype(np.int8).tobytes()
    file += b''.join(struct.pack('<H', pixel) + snow[:, pixel].tobytes() for pixel in snowy)
    file += struct.pack('<H', len(seasonal)) + b''.join(struct.pack('<HH', pixel, months[pixel]) for pixel in seasonal)
    with open(os.path.join(FOLDER, name), 'wb') as output:
        output.write(file)
    print('%s: %d rows, %d pixels with a slope, %d with snow, %d with an off season, %d bytes' %
          (name, len(data.flags), has_slope.sum(), len(snowy), len(seasonal), len(file)))


def read(name):
    with open(os.path.join(FOLDER, name), 'rb') as input_file:
        file = input_file.read()
    width, rows, slope_count, snow_count = struct.unpack_from('<4H', file)
    if width != MAP_WIDTH:
        raise SystemExit(name + ' has another width than map_grid.py')
    pixels, at = width * rows, 8
    flags = np.frombuffer(file, np.uint8, pixels, at).reshape(rows, width)
    at += pixels
    has_slope, slopes = (flags & HAS_SLOPE) != 0, np.frombuffer(file, np.int8, 2 * slope_count, at).reshape(-1, 2)
    at += 2 * slope_count
    east, north = np.zeros((2, rows, width), np.int8)
    east[has_slope], north[has_slope] = slopes.T
    snow, is_off = np.zeros((12, pixels), int), np.zeros((12, pixels), bool)
    for pixel, *points in struct.iter_unpack('<H12B', file[at:at + 14 * snow_count]):
        snow[:, pixel] = points
    at += 14 * snow_count
    for pixel, months in struct.iter_unpack('<HH', file[at + 2:]):
        is_off[:, pixel] = months & MONTHS
    shape = (12, rows, width)
    return MapData(flags, east, north, snow.reshape(shape), is_off.reshape(shape))
