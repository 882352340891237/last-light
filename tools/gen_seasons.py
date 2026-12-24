#!/usr/bin/env python3
"""Adds the seasons to the maps that gen_assets.py has just made (resources/data/map_eq.bin and map_rb.bin).

    python3 tools/gen_seasons.py FOLDER

Run it once after gen_assets.py: it can't be run again on its own result. In order, it

  - corrects the snow along coasts and on small islands, where ERA5's cells are mostly sea
  - keeps glaciers white all year, so ranges that look white from space do here too. They come out a little larger than
    they are.
  - adds a list of pixels with an "off season": u16 number of them, and for each u16 pixel and u16 months, with bit 0 for
    January. For sea that's when it's frozen, for forest when its leaves turn, and for other land when it's dry or dormant.

The inputs in FOLDER aren't in the repository, because they're large. ERA5 is from the Copernicus Climate Change Service.

    sic_YYYY_MM.npy                              sea ice cover for each month of some years (ERA5, 721 x 1440)
    type_of_high_vegetation_2020_01.npy, high_vegetation_cover_2020_01.npy, land_sea_mask_2020_01.npy   (ERA5)
    nd_YYYYMMDD.npy                              greenness (NDVI) from the VIIRS satellites, 720 x 1440 from 90 north and
                                                 180 west, NaN under cloud (NOAA climate data record)
    glacier_hi.npy                               Natural Earth's glaciated areas drawn on a grid of 0.05 degrees
"""
import collections
import os
import re
import struct
import sys
import warnings

import numpy as np

from gen_assets import IS_INSIDE, IS_LAND, KIND_SHIFT, LAND_ARID, LAND_FOREST, OUTPUT
from map_grid import MAP_HEIGHT, MAP_WIDTH, Grid

PIXELS = MAP_WIDTH * MAP_HEIGHT
SAMPLES = 4
POINTS = SAMPLES * SAMPLES   # in a pixel; the snow list counts how many are white
FROZEN_POINTS = 0.35 * POINTS   # a pixel is drawn as ice from here on, by the watch's own rule for snow
NORTHERN_AUTUMN, SOUTHERN_AUTUMN = (8, 9, 10), (2, 3, 4)   # months from 0
LEAF_DROPPING = (3, 5, 18)   # ERA5's kinds of trees: deciduous needleleaf and broadleaf, and mixed
SNOW_ENTRY = 14   # bytes: u16 pixel, 12 months


class Climate:
    """The inputs, read once for both maps."""

    def __init__(self, folder):
        def load(name):
            return np.load(os.path.join(folder, name)).astype(np.float32)

        by_month = [[] for _ in range(12)]
        greenness = {}   # (year, month): the greenest it was, to see past the clouds
        total, seen = np.zeros((720, 1440), np.float32), np.zeros((720, 1440), np.int32)
        for name in sorted(os.listdir(folder)):
            ice = re.match(r'sic_\d{4}_(\d\d)\.npy$', name)
            if ice:
                by_month[int(ice.group(1)) - 1].append(np.nan_to_num(load(name)) >= 0.5)
            day = re.match(r'nd_(\d{4})(\d\d)\d\d\.npy$', name)
            if day:
                picture = load(name)
                key = (day.group(1), int(day.group(2)) - 1)
                greenness[key] = np.fmax(greenness[key], picture) if key in greenness else picture
                is_seen = np.isfinite(picture)
                total += np.where(is_seen, picture, 0)
                seen += is_seen
        # Frozen: at least half covered in at least half of the years, the same rule as for the snow
        self.is_frozen = [np.mean(years, axis=0) >= 0.5 for years in by_month]
        self.greenness = [np.nanmean([picture for (_, month), picture in greenness.items() if month == wanted], axis=0) for wanted in range(12)]
        self.mean_greenness = np.where(seen > 0, total / np.maximum(seen, 1), np.nan).astype(np.float32)
        self.tree_kind = load('type_of_high_vegetation_2020_01.npy')
        self.tree_cover = load('high_vegetation_cover_2020_01.npy')
        self.land_share = load('land_sea_mask_2020_01.npy')
        self.glaciers = np.load(os.path.join(folder, 'glacier_hi.npy'))


MapFile = collections.namedtuple('MapFile', 'pixels is_land is_sea kinds snow')   # pixels: the bytes for each pixel, as they are


def read_map(path):   # snow: 12 x PIXELS, and which pixels have any
    with open(path, 'rb') as file:
        data = file.read()
    width, height, count = struct.unpack('<HHH', data[:6])
    if (width, height) != (MAP_WIDTH, MAP_HEIGHT):
        raise SystemExit(path + ' has another size than map_grid.py')
    snow_at = 6 + 3 * PIXELS
    if len(data) != snow_at + count * SNOW_ENTRY:
        raise SystemExit(path + ' already has seasons: make the maps again with gen_assets.py first')
    flags = np.frombuffer(data, np.uint8, PIXELS, 6)
    is_land = (flags & IS_LAND) != 0
    snow = np.zeros((12, PIXELS), int)
    for entry in range(count):
        at = snow_at + entry * SNOW_ENTRY
        snow[:, struct.unpack_from('<H', data, at)[0]] = list(data[at + 2:at + SNOW_ENTRY])
    return MapFile(data[6:snow_at], is_land, ((flags & IS_INSIDE) != 0) & ~is_land, flags >> KIND_SHIFT, snow)


def around(values, counts, has_middle, is_open_edge):
    """The mean for each pixel of the pixels around it (and itself, with has_middle) that count, and how many do."""
    values, counts = (values * counts).reshape(12, MAP_HEIGHT, MAP_WIDTH), counts.reshape(MAP_HEIGHT, MAP_WIDTH)
    total, number = np.zeros(values.shape), np.zeros(counts.shape)
    for down in (-1, 0, 1):
        for right in (-1, 0, 1):
            if not (down or right or has_middle):
                continue
            counts_there = np.roll(counts, (down, right), (0, 1))
            if down and not is_open_edge:   # there's nothing above the top row and below the last
                counts_there[0 if down == 1 else -1] = False
            total += np.roll(values, (down, right), (1, 2)) * counts_there
            number += counts_there
    return (total / np.maximum(number, 1)).reshape(12, -1), number.reshape(-1)


def correct_snow(map_file, fine, ice_points, climate):
    """The snow with the coasts and islands done better: 12 x PIXELS, from 0 to POINTS."""
    SOME = 6   # points; less snow than this isn't worth adding
    snow, is_land = map_file.snow.copy(), map_file.is_land
    has_snow = snow.any(0)

    # Points at sea never have snow, so scale it to the land.
    land_points = fine.count((climate.land_share[fine.era5_cells()] >= 0.5) & fine.is_inside).reshape(-1)
    is_coast = has_snow & (land_points > 0) & (land_points < POINTS)
    snow[:, is_coast] = np.minimum(POINTS, (snow[:, is_coast] * POINTS + land_points[is_coast] // 2) // land_points[is_coast])

    # Land without any, beside land with a lot, is a small island that ERA5 misses.
    nearby, neighbours = around(snow, is_land, has_middle=False, is_open_edge=False)
    is_missed = is_land & ~has_snow & (neighbours >= 2) & (nearby.max(0) >= SOME)
    snow[:, is_missed] = np.rint(nearby[:, is_missed])

    # An island in a frozen sea is as white as the ice around it.
    ice_nearby, sea_neighbours = around(ice_points, map_file.is_sea, has_middle=True, is_open_edge=True)
    is_island = is_land & (sea_neighbours >= 1) & (ice_nearby.max(0) >= SOME)
    snow[:, is_island] = np.maximum(snow[:, is_island], np.rint(ice_nearby[:, is_island]))
    return snow


def find_glaciers(grid_name, climate):
    """The pixels to keep white: with a quarter of ice, or the iciest one for some way around, so that no range is lost."""
    ENOUGH, LEAST, REACH = 0.25, 0.05, 3
    fine = Grid(grid_name, 16)
    share = fine.mean(climate.glaciers[fine.raster_cells(*climate.glaciers.shape)] & fine.is_inside)
    padded, highest = np.pad(share, REACH), np.zeros_like(share)
    for down in range(2 * REACH + 1):
        for right in range(2 * REACH + 1):
            highest = np.maximum(highest, padded[down:down + MAP_HEIGHT, right:right + MAP_WIDTH])
    return ((share >= ENOUGH) | ((share >= LEAST) & (share >= highest))).reshape(-1)


def find_off_seasons(map_file, fine, climate):
    """12 x PIXELS: the months in which land is dry or dormant, and forest turns."""
    cells = fine.raster_cells(720, 1440)
    green = np.stack([fine.known_mean(month[cells]) for month in climate.greenness]).reshape(12, -1)
    mean_green = fine.known_mean(climate.mean_greenness[cells]).reshape(-1)
    latitude = np.abs(Grid(fine.projection).latitude.reshape(-1))
    is_north = Grid(fine.projection).latitude.reshape(-1) > 0
    greenest, barest = np.nanmax(green, 0), np.nanmin(green, 0)

    is_dry = (green < np.maximum(0.32, 0.6 * greenest)) & (greenest - green > 0.15) & (greenest >= 0.4)
    # Scrub that's never green is brown all year, as it is from space. Not the tundra, which is grey in winter only.
    is_dry |= (mean_green < 0.28) & (greenest < 0.5) & (latitude < 50) & np.isfinite(green)

    # Leaves turn while the green is part of the way down from summer and still going down.
    before, after = np.roll(green, 1, 0), np.roll(green, -1, 0)
    fallen = (greenest - green) / (greenest - barest)
    is_turning = (fallen >= 0.2) & (fallen <= 0.65) & (after < green) & (green < before) & (greenest - barest > 0.2)
    for month in range(12):
        is_turning[month] &= (is_north & (month in NORTHERN_AUTUMN)) | (~is_north & (month in SOUTHERN_AUTUMN))

    era5 = fine.era5_cells()
    drops_leaves = np.isin(np.round(climate.tree_kind[era5]), LEAF_DROPPING) & (climate.tree_cover[era5] >= 0.5) & fine.is_inside
    is_deciduous = (fine.mean(drops_leaves).reshape(-1) >= 0.5) & (latitude > 25)
    is_forest = map_file.kinds == LAND_FOREST
    return np.where(is_forest, is_turning & is_deciduous, is_dry & (map_file.kinds != LAND_ARID)) & map_file.is_land


def add_seasons(path, projection, climate):
    map_file, fine = read_map(path), Grid(projection, SAMPLES)
    cells = fine.era5_cells()
    ice_points = np.stack([fine.count(month[cells] & fine.is_inside) for month in climate.is_frozen]).reshape(12, -1)
    snow = correct_snow(map_file, fine, ice_points, climate)
    is_glacier = map_file.is_land & find_glaciers(projection, climate)
    snow[:, is_glacier] = POINTS
    is_off = find_off_seasons(map_file, fine, climate) | ((ice_points >= FROZEN_POINTS) & map_file.is_sea)
    months = (is_off * (1 << np.arange(12))[:, None]).sum(0)

    snowy, seasonal = np.nonzero(snow.any(0))[0], np.nonzero(months)[0]
    data = struct.pack('<HHH', MAP_WIDTH, MAP_HEIGHT, len(snowy)) + map_file.pixels
    data += b''.join(struct.pack('<H12B', pixel, *snow[:, pixel]) for pixel in snowy)
    data += struct.pack('<H', len(seasonal)) + b''.join(struct.pack('<HH', pixel, months[pixel]) for pixel in seasonal)
    with open(path, 'wb') as file:
        file.write(data)
    print('%s: %d pixels with snow (%d of them glaciers), %d with an off season, %d bytes' %
          (os.path.basename(path), len(snowy), is_glacier.sum(), len(seasonal), len(data)))


def main():
    warnings.filterwarnings('ignore', 'Mean of empty slice|All-NaN slice')   # places that no satellite picture shows
    np.seterr(divide='ignore', invalid='ignore')
    climate = Climate(sys.argv[1])
    for projection, name in (('flat', 'map_eq.bin'), ('robinson', 'map_rb.bin')):
        add_seasons(os.path.join(OUTPUT, name), projection, climate)


if __name__ == '__main__':
    main()
