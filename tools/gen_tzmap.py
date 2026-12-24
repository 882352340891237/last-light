#!/usr/bin/env python3
"""Makes resources/data/tzmap.bin and src/c/gen_tzmap.h: the time zone of each pixel of the small map, for the world time
screen. Zones that have the same time from FIRST_YEAR up to END_YEAR count as one, and each gets its best-known city.

    NODE_PATH=<node_modules> python3 tools/gen_tzmap.py FOLDER

FOLDER has Natural Earth's populated places (ne_10m_populated_places_simple.shp and .dbf, public domain). Needs pyshp,
numpy, and the npm package @photostructure/tz-lookup (MIT; its borders are from timezone-boundary-builder, ODbL). The rules
for daylight saving are this computer's (zoneinfo), so update those first.

The file, little-endian:
    u16                     number of zones
    u8 x pixels, twice      the zone of each pixel, on the flat map and on the Robinson map; 255 for none
    u16 for each zone       where its times start in the file: i16 minutes from UTC at the start, u8 number of changes, and
                            for each i32 UTC time, i16 minutes from UTC after it
    for each zone           its city: 12 letters, i16 latitude, i16 longitude (x 100). No name at sea: the watch then
                            shows "UTC+n"
"""
import collections
import datetime
import json
import os
import struct
import subprocess
import sys
import zoneinfo

import numpy as np
import shapefile

from map_grid import CUT_LONGITUDE, FLAT_NORTH, FLAT_SOUTH, MAP_HEIGHT, MAP_WIDTH, robinson_rows, wrap_longitude

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FIRST_YEAR, END_YEAR = 2026, 2033
NO_ZONE = 255
NAME_BYTES = 12   # with a 0 at the end
PIXELS = MAP_WIDTH * MAP_HEIGHT
# The main settlement of zones without a city in Natural Earth's list
SMALL_PLACES = {
    'Pacific/Gambier': (-23.12, -134.97), 'Pacific/Pitcairn': (-25.07, -130.10), 'Pacific/Kiritimati': (1.87, -157.40),
    'Pacific/Marquesas': (-9.00, -139.50), 'Pacific/Easter': (-27.12, -109.35), 'Pacific/Norfolk': (-29.03, 167.95),
    'Australia/Lord_Howe': (-31.55, 159.08), 'Australia/Eucla': (-31.68, 128.88), 'America/Miquelon': (46.78, -56.18)}


def look_up(points):   # the zone's name for each (latitude, longitude)
    script = os.path.join(ROOT, 'tools', 'sample_time_zones.js')
    return json.loads(subprocess.run(['node', script], input=json.dumps(points).encode(), capture_output=True, check=True).stdout)


def zones_of_pixels(projection):
    """The zone that most of nine points in each pixel are in; '' beside the Robinson globe."""
    POINTS = [(down, right) for down in (0.17, 0.5, 0.83) for right in (0.17, 0.5, 0.83)]
    row_latitudes, row_lengths = robinson_rows(np.arange(MAP_HEIGHT) + 0.5)
    pixels, points = [], []
    for pixel in range(PIXELS):
        row, column = divmod(pixel, MAP_WIDTH)
        for down, right in POINTS:
            across = 2 * (column + right) / MAP_WIDTH - 1
            if projection == 'flat':
                latitude = FLAT_NORTH - (row + down) * (FLAT_NORTH - FLAT_SOUTH) / MAP_HEIGHT
            else:
                latitude = float(row_latitudes[row])
                across /= float(row_lengths[row])
            if abs(across) <= 1:
                pixels.append(pixel)
                points.append((max(-89.9, min(89.9, latitude)), wrap_longitude(CUT_LONGITUDE + (across + 1) * 180)))
    votes = [collections.Counter() for _ in range(PIXELS)]
    for pixel, zone in zip(pixels, look_up(points)):
        votes[pixel][zone] += 1
    return [vote.most_common(1)[0][0] if vote else '' for vote in votes]


def times_of(name):
    """A zone's minutes from UTC at the start of FIRST_YEAR, and every change after it: (minutes, ((UTC time, minutes), ...))."""
    zone, utc = zoneinfo.ZoneInfo(name), datetime.timezone.utc

    def offset_at(moment):
        return int(moment.astimezone(zone).utcoffset().total_seconds() // 60)
    day, end = datetime.datetime(FIRST_YEAR, 1, 1, tzinfo=utc), datetime.datetime(END_YEAR, 1, 1, tzinfo=utc)
    first = offset = offset_at(day)
    changes = []
    while day < end:
        next_day = day + datetime.timedelta(days=1)
        if offset_at(next_day) != offset:
            before, after = day, next_day
            while (after - before).total_seconds() > 1:
                middle = before + (after - before) / 2
                if offset_at(middle) == offset:
                    before = middle
                else:
                    after = middle
            offset = offset_at(next_day)
            changes.append((int(after.timestamp()), offset))
        day = next_day
    return first, tuple(changes)


class Zones:
    """Numbers the zones with different times in the order in which they turn up."""

    def __init__(self):
        self.names = {}     # number -> a name for it, not one of the sea's if there's another
        self._numbers, self._by_name = {}, {'': NO_ZONE}

    def number_of(self, name):
        if name not in self._by_name:
            number = self._by_name[name] = self._numbers.setdefault(times_of(name), len(self._numbers))
            if number not in self.names or (is_sea(self.names[number]) and not is_sea(name)):
                self.names[number] = name
        return self._by_name[name]

    def times(self):
        return list(self._numbers)   # in the order of their numbers


def is_sea(name):
    return name.startswith('Etc/')


def largest_cities(folder, zones):   # {zone's number: (name, latitude, longitude)}
    places = shapefile.Reader(os.path.join(folder, 'ne_10m_populated_places_simple')).records()
    found = look_up([(place['latitude'], place['longitude']) for place in places])
    best = {}
    for place, zone in zip(places, found):
        if not zone or is_sea(zone):
            continue
        number, people = zones.number_of(zone), place['pop_max'] or 0
        if number not in best or people > best[number][0]:
            best[number] = (people, place['nameascii'] or place['name'], place['latitude'], place['longitude'])
    return {number: city[1:] for number, city in best.items()}


def place_without_city(number, name, flat_map):
    """The zone's own place name, where that is known or in the middle of its pixels."""
    if is_sea(name):
        return '', 0, 0
    label = name.split('/')[-1].replace('_', ' ')
    pixels = [divmod(pixel, MAP_WIDTH) for pixel, zone in enumerate(flat_map) if zone == number]
    if name in SMALL_PLACES or not pixels:
        return (label, *SMALL_PLACES.get(name, (0, 0)))
    row = sum(row for row, _ in pixels) / len(pixels) + 0.5
    column = sum(column for _, column in pixels) / len(pixels) + 0.5
    return label, FLAT_NORTH - row * (FLAT_NORTH - FLAT_SOUTH) / MAP_HEIGHT, wrap_longitude(CUT_LONGITUDE + column * 360 / MAP_WIDTH)


def main():
    zones = Zones()
    flat_map, robinson_map = ([zones.number_of(name) for name in zones_of_pixels(projection)] for projection in ('flat', 'robinson'))
    cities = largest_cities(sys.argv[1], zones)
    all_times = zones.times()
    count = len(all_times)
    if count >= NO_ZONE:
        raise SystemExit('%d zones are too many for a byte' % count)

    head = struct.pack('<H', count) + bytes(flat_map) + bytes(robinson_map)
    offsets, times = [], b''
    for first, changes in all_times:
        offsets.append(len(head) + 2 * count + len(times))
        times += struct.pack('<hB', first, len(changes)) + b''.join(struct.pack('<ih', *change) for change in changes)
    head += struct.pack('<%dH' % count, *offsets) + times
    places = b''
    for number in range(count):
        name, latitude, longitude = cities.get(number) or place_without_city(number, zones.names[number], flat_map)
        letters = name.encode('ascii', 'replace')[:NAME_BYTES - 1]
        places += struct.pack('<%dshh' % NAME_BYTES, letters, round(latitude * 100), round(longitude * 100))
        print(number, 'UTC%+d min' % all_times[number][0], letters.decode() or '-', zones.names[number])
    with open(os.path.join(ROOT, 'resources', 'data', 'tzmap.bin'), 'wb') as file:
        file.write(head + places)
    with open(os.path.join(ROOT, 'src', 'c', 'gen_tzmap.h'), 'w', encoding='utf8') as file:
        file.write('// Generated by tools/gen_tzmap.py: layout of resources/data/tzmap.bin\n'
                   '#define TZ_PATTERN_COUNT %d\n#define TZ_FLAT_MAP_AT 2\n#define TZ_ROBINSON_MAP_AT %d\n#define TZ_PATTERNS_AT %d\n'
                   '#define TZ_CITIES_AT %d\n' % (count, 2 + PIXELS, 2 + 2 * PIXELS, len(head)))


if __name__ == '__main__':
    main()
