#!/usr/bin/env python3
"""Builds resources/data/tzmap.bin: which time zone each pixel of the small map is in (flat and Robinson),
and for each distinct zone "pattern" (its UTC offsets and daylight-saving changes, 2026-2032) the
best-known city in it. The watch uses it to outline or highlight the real time zone on the world time
map, and to have one city for every UTC offset in use.

Inputs: Natural Earth populated places (public domain) in NE_DIR, and the npm package
@photostructure/tz-lookup (MIT; built from timezone-boundary-builder, ODbL) for tools/tz_sample.js.
  NE_DIR=<dir with ne_10m_populated_places_simple.*> NODE_PATH=<node_modules> python3 tools/gen_tzmap.py

Layout (little-endian):
  u16 npat
  u8  flat[MAP_W*MAP_H], u8 rob[MAP_W*MAP_H]       pattern index per pixel, 255 = none
  u16 pat_at[npat]                                  byte offset of each pattern from the start of the file
  pattern: i16 off0 (minutes), u8 n, n x (i32 utc time, i16 offset after)
  city[npat]: char name[12], i16 lat_e2, i16 lon_e2   (name empty: no city; the watch uses "UTC+n")
"""
import json, os, re, struct, subprocess, sys, datetime, zoneinfo
import shapefile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
lay = open(os.path.join(ROOT, 'src/c/gen_layout.h')).read()
def num(name): return int(re.search(r'#define %s (-?\d+)' % name, lay).group(1))
def arr(name): return [int(v) for v in re.search(r'%s\[MAP_H\] = \{([^}]*)\}' % name, lay).group(1).split(',')]
W, H = num('MAP_W'), num('MAP_H')
places = shapefile.Reader(os.path.join(os.environ.get('NE_DIR', '/tmp/tzdl'), 'ne_10m_populated_places_simple'))
cities = [(r['latitude'], r['longitude'], r['nameascii'] or r['name'], r['pop_max'] or 0) for r in places.records()]
inp = {'W': W, 'H': H, 'cut': num('MAP_CUT_E6') / 1e6, 'latn': num('MAP_LATN'), 'lats': num('MAP_LATS'),
       'rob_lat': [v / 1e4 for v in arr('ROB_LAT_E4')], 'rob_xf': [v / 65536 for v in arr('ROB_XF_Q16')],
       'cities': [[c[0], c[1]] for c in cities]}
res = json.loads(subprocess.run(['node', os.path.join(ROOT, 'tools/tz_sample.js')], input=json.dumps(inp).encode(),
                                capture_output=True, check=True).stdout)

T0 = datetime.datetime(2026, 1, 1, tzinfo=datetime.timezone.utc)
T1 = datetime.datetime(2033, 1, 1, tzinfo=datetime.timezone.utc)
def off_at(z, t): return int(t.astimezone(z).utcoffset().total_seconds() // 60)
patcache = {}
def pattern(name):
    if name in patcache: return patcache[name]
    z = zoneinfo.ZoneInfo(name)
    o0 = off_at(z, T0); prev = o0; tr = []
    t = T0
    while t < T1:
        t2 = t + datetime.timedelta(days=1)
        o = off_at(z, t2)
        if o != prev:
            lo, hi = t, t2   # find the change to the second
            while (hi - lo).total_seconds() > 1:
                mid = lo + (hi - lo) / 2
                if off_at(z, mid) == prev: lo = mid
                else: hi = mid
            tr.append((int(hi.timestamp()), o)); prev = o
        t = t2
    patcache[name] = (o0, tuple(tr))
    return patcache[name]

pats, pzone = {}, {}
def pid(name):
    if not name: return 255
    p = pattern(name)
    if p not in pats: pats[p] = len(pats)
    i = pats[p]
    if not name.startswith('Etc/') and (i not in pzone or pzone[i].startswith('Etc/')): pzone[i] = name
    pzone.setdefault(i, name)
    return i
flat = [pid(z) for z in res['flat']]
rob = [pid(z) for z in res['rob']]
best = {}
for (lat, lon, nm, pop), z in zip(cities, res['cities']):
    if not z or z.startswith('Etc/'): continue
    p = pid(z)
    if p not in best or pop > best[p][3]: best[p] = (lat, lon, nm, pop)
npat = len(pats)
assert npat < 255, npat
plist = sorted(pats, key=lambda p: pats[p])
print('patterns', npat, 'with a city', len(best), file=sys.stderr)

head = struct.pack('<H', npat) + bytes(flat) + bytes(rob)
at0 = len(head) + 2 * npat
blobs, ats = b'', []
for p in plist:
    ats.append(at0 + len(blobs))
    blobs += struct.pack('<hB', p[0], len(p[1])) + b''.join(struct.pack('<ih', t, o) for t, o in p[1])
cityb = b''
for i in range(npat):
    if i in best:
        lat, lon, nm, _ = best[i]
        name = nm.encode('ascii', 'replace')[:11]
    else:   # no city in the list: the zone's own place name, or nothing for open ocean ("UTC+n" on the watch)
        z = pzone.get(i, '')
        lat = lon = 0
        name = b'' if z.startswith('Etc/') or not z else z.split('/')[-1].replace('_', ' ').encode()[:11]
        KNOWN = {'Pacific/Gambier': (-23.12, -134.97), 'Pacific/Pitcairn': (-25.07, -130.10), 'Pacific/Kiritimati': (1.87, -157.40),
                 'Pacific/Marquesas': (-9.00, -139.50), 'Pacific/Easter': (-27.12, -109.35), 'Pacific/Norfolk': (-29.03, 167.95),
                 'Australia/Lord_Howe': (-31.55, 159.08), 'Australia/Eucla': (-31.68, 128.88), 'America/Miquelon': (46.78, -56.18)}
        if z in KNOWN: lat, lon = KNOWN[z]
        elif name:   # place it at the middle of its pixels on the flat map
            pts = [(k // W, k % W) for k, v in enumerate(flat) if v == i]
            if pts:
                yy = sum(a for a, b in pts) / len(pts); xx = sum(b for a, b in pts) / len(pts)
                lat = inp['latn'] - (yy + 0.5) * (inp['latn'] - inp['lats']) / H
                lon = (inp['cut'] + (xx + 0.5) * 360 / W + 180) % 360 - 180
    cityb += name.ljust(12, b'\0') + struct.pack('<hh', round(lat * 100), round(lon * 100))
out = head + struct.pack('<%dH' % npat, *ats) + blobs + cityb
city_at = len(head) + 2 * npat + len(blobs)
open(os.path.join(ROOT, 'resources/data/tzmap.bin'), 'wb').write(out)
open(os.path.join(ROOT, 'src/c/gen_tzmap.h'), 'w').write(
    '// Generated by tools/gen_tzmap.py: layout of resources/data/tzmap.bin\n'
    '#define TZ_PATTERN_COUNT %d\n#define TZ_FLAT_MAP_AT 2\n#define TZ_ROBINSON_MAP_AT %d\n#define TZ_PATTERNS_AT %d\n#define TZ_CITIES_AT %d\n'
    % (npat, 2 + W * H, 2 + 2 * W * H, city_at))
print('bytes', len(out), file=sys.stderr)
for i, p in enumerate(plist):
    c = best.get(i)
    print(i, p[0], len(p[1]), c[2] if c else '-', pzone.get(i), file=sys.stderr)
