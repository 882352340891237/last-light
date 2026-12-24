"""Builds src/pkjs/holgrid.js: which country, and region where its holidays differ, each half-degree cell is in.
The phone looks the watch's place up here, so the location isn't sent anywhere for holidays.

Run after tools/gen_holidays.js:  python3 tools/gen_holiday_grid.py <folder with the two Natural Earth files>
  ne_10m_admin_0_countries.geojson, ne_10m_admin_1_states_provinces.geojson
  (https://github.com/nvkelso/natural-earth-vector, public domain)
Format: {w: 720, h: 360, codes: ["", "GB", "GB-SCT", ...], rows: base64}. Cell (row r from 90N, column c from
180W) runs from the top. Each row is a list of (run length, code index) pairs, both as LEB128 varints."""
import base64, json, os, sys, unicodedata
from PIL import Image, ImageDraw

W, H = 720, 360
HERE = os.path.dirname(os.path.abspath(__file__))
hol = json.load(open(os.path.join(HERE, '..', 'holidays', 'holidays.json')))
ne = sys.argv[1]
GB = {'England': 'ENG', 'Scotland': 'SCT', 'Wales': 'WLS', 'Northern Ireland': 'NIR'}

def norm(s): return ''.join(ch for ch in unicodedata.normalize('NFD', s or '') if ch.isalnum()).lower()

def polys(geom):
    cs = geom['coordinates'] if geom['type'] == 'MultiPolygon' else [geom['coordinates']]
    for poly in cs:
        yield [((x + 180) * 2, (90 - y) * 2) for x, y in poly[0]], [[((x + 180) * 2, (90 - y) * 2) for x, y in hole] for hole in poly[1:]]

codes = ['']
idx = {}
def code(c):
    if c not in idx: idx[c] = len(codes); codes.append(c)
    return idx[c]

img = Image.new('I', (W, H), 0)
d = ImageDraw.Draw(img)
def paint(geom, v):
    for outer, holes in polys(geom):
        d.polygon(outer, fill=v)
        for hole in holes: d.polygon(hole, fill=0)

for f in json.load(open(os.path.join(ne, 'ne_10m_admin_0_countries.geojson')))['features']:
    p = f['properties']
    cc = p.get('ISO_A2_EH') if p.get('ISO_A2_EH') not in (None, '-99') else p.get('ISO_A2')
    if cc in hol['c'] and f['geometry']: paint(f['geometry'], code(cc))

# regions, only for countries whose holidays differ by region
try:
    import subprocess
    names = json.loads(subprocess.check_output(['node', '-e', 'const H=require("date-holidays");const h=new H();const o={};'
        'for(const c of Object.keys(h.getCountries("en")))o[c]=h.getStates(c,"en")||{};console.log(JSON.stringify(o))']))
except Exception:
    names = {}
miss = {}
for f in json.load(open(os.path.join(ne, 'ne_10m_admin_1_states_provinces.geojson')))['features']:
    p = f['properties']; cc = p.get('iso_a2')
    regs = hol['c'].get(cc, {}).get('r')
    if not regs or not f['geometry']: continue
    reg = None
    if cc == 'GB': reg = GB.get(p.get('geonunit'))
    else:
        sub = (p.get('iso_3166_2') or '').split('-')[-1]
        grp = (p.get('region_cod') or '').split('.')[-1]   # the larger region a province belongs to, e.g. ES.CT
        if sub in names.get(cc, {}): reg = sub
        elif grp in names.get(cc, {}): reg = grp
        else:
            want = {norm(p.get(k)) for k in ('name', 'name_en', 'name_alt', 'gn_name', 'woe_name', 'region')}
            for k, v in names.get(cc, {}).items():
                if norm(v) in want: reg = k
    if reg is None: miss[cc] = miss.get(cc, 0) + 1; continue
    if reg in regs: paint(f['geometry'], code(cc + '-' + reg))

out = bytearray()
def varint(n):
    while True:
        b = n & 127; n >>= 7
        out.append(b | (128 if n else 0))
        if not n: return
px = img.load()
for r in range(H):
    c = 0
    while c < W:
        v = px[c, r]; n = 1
        while c + n < W and px[c + n, r] == v: n += 1
        varint(n); varint(v); c += n
js = ('// Made by tools/gen_holiday_grid.py from Natural Earth borders (public domain). Do not edit.\n'
      'module.exports = ' + json.dumps({'w': W, 'h': H, 'codes': codes, 'rows': base64.b64encode(bytes(out)).decode()}) + ';\n')
open(os.path.join(HERE, '..', 'src', 'pkjs', 'holgrid.js'), 'w').write(js)
print('codes', len(codes), 'bytes', len(js), 'unmatched regions', miss)
