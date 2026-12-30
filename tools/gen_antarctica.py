#!/usr/bin/env python3
"""Adds Antarctica and the sea around it to the flat map (resources/data/map_eq.bin): the rows that only its huge size shows.

    python3 tools/gen_antarctica.py FOLDER

Run it once, after gen_seasons.py. The other rows stay as they are. All the land here is of the kind LAND_ICE, which the
watch always draws white, so that it needs no list of snow.

The inputs in FOLDER aren't in the repository, because they're large. The ERA5 fields are 721 x 1440, a quarter of a
degree apart, and are from the Copernicus Climate Change Service:

    land.json          Natural Earth land, 1:50 million, as GeoJSON (public domain)
    land_sea_mask.npy, elevation.npy (in metres)   ERA5
    sic_YYYY_MM.npy    sea ice cover for each month of some years (ERA5)
"""
import os
import re
import sys

import numpy as np

import gen_assets
import map_data
from map_grid import MAP_HEIGHT, Grid

FROZEN_SHARE = 0.35   # of a pixel, as in gen_seasons.py


def frozen_months(folder, fine):
    """12 x rows x columns: whether each pixel is frozen, by the same rule as in gen_seasons.py."""
    by_month = [[] for _ in range(12)]
    for name in sorted(os.listdir(folder)):
        found = re.match(r'sic_\d{4}_(\d\d)\.npy$', name)
        if found:
            by_month[int(found.group(1)) - 1].append(np.nan_to_num(np.load(os.path.join(folder, name))) >= 0.5)
    cells = fine.era5_cells()
    return np.stack([fine.mean((np.mean(years, axis=0) >= 0.5)[cells]) >= FROZEN_SHARE for years in by_month])


def make_south(folder):
    grid, fine = Grid('south'), Grid('south', 4)
    cells = fine.era5_cells()

    def average(name):
        return fine.mean(np.load(os.path.join(folder, name + '.npy')).astype(np.float32)[cells])
    rings = [ring for feature in gen_assets.read_features(folder, 'land.json') for ring in gen_assets.outlines(feature)]
    # ERA5 counts the ice shelves as land, and from space they look like it. Natural Earth leaves them out.
    is_land = gen_assets.draw_land(rings, grid) | (average('land_sea_mask') > 0.5)
    heights = average('elevation')
    flags = gen_assets.pixel_flags(heights, is_land, grid) | (is_land * gen_assets.LAND_ICE).astype(np.uint8) << gen_assets.KIND_SHIFT
    is_frozen = frozen_months(folder, fine) & ~is_land
    return map_data.MapData(flags, *gen_assets.slopes(heights, grid), np.zeros_like(is_frozen, int), is_frozen)


def main():
    flat = map_data.read('map_eq.bin')
    if len(flat.flags) != MAP_HEIGHT:
        raise SystemExit('map_eq.bin already has Antarctica: make the maps again with gen_assets.py first')
    south = make_south(sys.argv[1])
    map_data.write('map_eq.bin', map_data.MapData(*(np.concatenate(parts, axis=-2) for parts in zip(flat, south))))


if __name__ == '__main__':
    main()
