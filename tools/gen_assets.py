#!/usr/bin/env python3
"""Generate the watchface's baked resources.

Outputs (resources/data/):
  fonts.bin    anti-aliased glyph atlases (2 bits per pixel, 4 levels)
  icons.bin    icons as Pebble 8-bit ARGB2222 pixels (alpha 0 = transparent)
  map_eq.bin   equirectangular map data (land, height tint, hillshade gradient, snow climatology)
  map_rb.bin   the same for the Robinson projection
  colours.bin  colour look-up table for map pixels
and src/c/gen_layout.h with constants the C code needs.

Inputs: Natural Earth 50m land (public domain), ERA5 monthly snow climatology and surface
elevation (Copernicus Climate Change Service, see README.md, Credits).

Run with:  python3 -I tools/gen_assets.py <land50.json> <clim.npy> <elev.npy>
"""
import json, math, os, struct, sys
import numpy as np
from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
RES = os.path.join(ROOT, 'resources')
OUT = os.path.join(RES, 'data')
FONTS = os.path.join(RES, 'fonts')
TERM = os.path.join(FONTS, 'TerminessNerdFontMono-Bold.ttf')
DSEG = os.path.join(FONTS, 'DSEG7ClassicMini-Bold.ttf')
D2R = math.pi / 180

# ------------------------------------------------------------------ geometry shared with C
MAP_X, MAP_Y, MAP_W, MAP_H = (int(os.environ.get(k, v)) for k, v in (('MAP_X', 34), ('MAP_Y', 0), ('MAP_W', 166), ('MAP_H', 69)))
# face layout: row height, time box height, rows in the top-left block
ROW_H, BOX_H, TL_ROWS = (int(os.environ.get(k, v)) for k, v in (('ROW_H', 17), ('BOX_H', 90), ('TL_ROWS', 3)))
# inside the time box: where the time, the dividing line and the date go
BOX_TIME_Y, BOX_LINE_Y, BOX_DATE_Y = (int(os.environ.get(k, v)) for k, v in (('BOX_TIME_Y', 4), ('BOX_LINE_Y', 66), ('BOX_DATE_Y', 71)))
LATN, LATS = 80.0, -60.0
# Robinson shows the whole globe; ROB_XS is the share of the box width the equator spans (0.786 = true shape)
RLATN, RLATS = 90.0, -90.0
ROB_XS = float(os.environ.get('ROB_XS', 0))   # set below from the map size when 0
if not ROB_XS: ROB_XS = min(1.0, MAP_H * 1.9716 / MAP_W)   # Robinson's true width:height is 1.97
CUT = -169.0                      # map's left edge, the Bering Strait
CUT_K = round((CUT + 180) / 360 * MAP_W)
CUT_EFF = -180 + CUT_K * 360 / MAP_W

# ------------------------------------------------------------------ palette
DISP = json.load(open(os.path.join(ROOT, 'tools', 'displut.json')))   # palette index -> displayed RGB


def nearest(rgb):
    return min(range(64), key=lambda i: sum((a - b) ** 2 for a, b in zip(DISP[i], rgb)))


def argb(idx, alpha=3):
    return (alpha << 6) | idx


# ------------------------------------------------------------------ fonts
CHARSET = ''.join(chr(c) for c in range(32, 127)) + '°'


def render_font(path, size, chars, ref='H'):
    f = ImageFont.truetype(path, size)
    probe = Image.new('L', (200, 200))
    ImageDraw.Draw(probe).text((50, 50), ref, font=f, fill=255)
    cap_top = probe.getbbox()[1] - 50
    d0 = ImageDraw.Draw(Image.new('L', (1, 1)))
    glyphs = []
    for ch in chars:
        im = Image.new('L', (200, 200))
        dd = ImageDraw.Draw(im); dd.fontmode = 'L'
        dd.text((50, 50), ch, font=f, fill=255)
        a = np.array(im)
        lv = np.rint(a / 85.0).astype(np.uint8)          # 4 levels, as the mock-ups did
        ys, xs = np.nonzero(lv)
        adv_q = int(round(d0.textlength(ch, font=f) * 4))
        if len(xs) == 0:
            glyphs.append((ord(ch), adv_q, 0, 0, 0, 0, b''))
            continue
        x0, x1, y0, y1 = xs.min(), xs.max(), ys.min(), ys.max()
        sub = lv[y0:y1 + 1, x0:x1 + 1]
        w, h = sub.shape[1], sub.shape[0]
        rb = (w + 3) // 4
        data = bytearray(rb * h)
        for y in range(h):
            for x in range(w):
                data[y * rb + x // 4] |= int(sub[y, x]) << (6 - 2 * (x % 4))
        glyphs.append((ord(ch), adv_q, x0 - 50, y0 - 50 - cap_top, w, h, bytes(data)))
    return glyphs, cap_top


def pack_fonts(fonts):
    """fonts.bin: u8 nfonts; per font u16 offset. Font: u8 n; n x (u8 code, u8 adv_q, i8 x0, i8 y0,
    u8 w, u8 h, u16 data_off); data. Codes are Latin-1."""
    blobs = []
    for glyphs in fonts:
        hdr = bytearray([len(glyphs)])
        data = bytearray()
        for code, adv, x0, y0, w, h, d in glyphs:
            hdr += struct.pack('<BBbbBBH', code, adv, x0, y0, w, h, len(data))
            data += d
        blobs.append(bytes(hdr) + bytes(data))
    out = bytearray([len(blobs)])
    off = 1 + 2 * len(blobs)
    for b in blobs:
        out += struct.pack('<H', off); off += len(b)
    for b in blobs:
        out += b
    return bytes(out)


# ------------------------------------------------------------------ icons
def grid(rows, col):
    h = len(rows); w = max(len(r) for r in rows)
    im = Image.new('RGBA', (w, h), (0, 0, 0, 0))
    for y, r in enumerate(rows):
        for x, c in enumerate(r):
            if c != '.':
                im.putpixel((x, y), (col[c] if isinstance(col, dict) else col) + (255,))
    return im


WH = (255, 255, 255); GR = (171, 171, 171); DG = (84, 84, 84)
YE = tuple(DISP[nearest((255, 255, 85))]); BL = tuple(DISP[nearest((85, 170, 255))])
CLOUD = ["....wwww....", "..ww....w...", ".w.......ww.", "w..........w", "w..........w", ".wwwwwwwwww."]


def wx_icon(kind):
    """12x12 condition icons in the style of the mock-up's cloud."""
    c = Image.new('RGBA', (12, 12), (0, 0, 0, 0))
    def put(im, x, y): c.alpha_composite(im, (x, y))
    sun_rows = ["...y..y...", "..........", "y..yyyy..y", "...yyyy...", "..yyyyyy..", "..yyyyyy..", "...yyyy...", "y..yyyy..y", "..........", "...y..y..."]
    if kind == 'sun':
        put(grid([r.ljust(10, '.') for r in sun_rows], {'y': YE}), 1, 1)
    elif kind == 'night':
        put(grid(["...wwww.", ".www....", "www.....", "ww......", "ww......", "ww......", "www.....", ".www...w", "...wwww."], {'w': WH}), 2, 1)
    elif kind in ('partly', 'partly_night'):
        if kind == 'partly':
            put(grid(["..y.y.", "......", "y.yyy.", "..yyyy", "y.yyyy"], {'y': YE}), 6, 0)
        else:
            put(grid(["..www", ".ww..", "ww...", "ww..."], {'w': GR}), 6, 1)
        cl = grid(["...www....", ".ww...w...", "w......ww.", "w........w", ".wwwwwwww."], {'w': WH})
        put(cl, 0, 6)
    elif kind == 'cloudy':
        put(grid(CLOUD, {'w': WH}), 0, 3)
    elif kind in ('rain', 'heavy_rain', 'sleet'):
        put(grid(CLOUD, {'w': WH}), 0, 1)
        if kind == 'rain':
            drops = ["b...b...b...", "..........", ".b...b...b.."]
        elif kind == 'heavy_rain':
            drops = ["b.b.b.b.b.b.", ".b.b.b.b.b.b", "b.b.b.b.b.b.", ".b.b.b.b.b.b"]
        else:
            drops = ["b...w...b...", "..........", ".w...b...w.."]
        put(grid([r.ljust(12, '.') for r in drops], {'b': BL, 'w': WH}), 0, 8)
    elif kind in ('snow', 'heavy_snow'):
        flake = ["....w....", ".w..w..w.", "..w.w.w..", "...www...", "wwwwwwwww", "...www...", "..w.w.w..", ".w..w..w.", "....w...."]
        if kind == 'snow':
            put(grid(flake, {'w': WH}), 1, 1)
        else:
            small = ["..w..", "w.w.w", ".www.", "w.w.w", "..w.."]
            put(grid(small, {'w': WH}), 0, 0); put(grid(small, {'w': WH}), 7, 3); put(grid(small, {'w': WH}), 2, 7)
    elif kind == 'unknown':
        put(grid(CLOUD, {'w': GR}), 0, 3)
    return c


def wind_icon(level):
    c = Image.new('RGBA', (12, 12), (0, 0, 0, 0)); d = ImageDraw.Draw(c)
    col = (GR if level == 0 else WH) + (255,)
    lines = {0: ((5, 7), (8, 6)), 1: ((5, 7), (8, 6)), 2: ((3, 8), (6, 6), (9, 7)), 3: ((2, 8), (5, 9), (8, 6), (11, 7))}[level]
    for y, L in lines:
        d.line([(0, y), (L, y)], fill=col); d.point((L + 1, y - 1), fill=col); d.point((L + 1, y - 2), fill=col); d.point((L, y - 3), fill=col)
    if level == 3:  # four lines need tighter hooks; trim anything that fell off
        pass
    return c


def sun_marker():
    """The map's sun: a radius-4 disc with eight single-pixel rays at distance 7 (diagonals 5,5)."""
    c = Image.new('RGBA', (15, 15), (0, 0, 0, 0)); d = ImageDraw.Draw(c); s = tuple(DISP[nearest((255, 238, 171))]) + (255,)
    d.ellipse((3, 3, 11, 11), fill=s)
    for dx, dy in ((0, -7), (7, 0), (0, 7), (-7, 0), (5, -5), (5, 5), (-5, 5), (-5, -5)):
        d.point((7 + dx, 7 + dy), fill=s)
    return c


PLATE_S = int(os.environ.get('PLATE_S', '87'))


def compass_plate(s=79, ring=41):
    """Static parts of the compass overlay (raised grey plate, bezel ring, rivets, sunken dial)."""
    LG = (171, 171, 171)
    im = Image.new('RGBA', (s, s), (0, 0, 0, 0)); d = ImageDraw.Draw(im)
    d.rounded_rectangle((-8, -8, s - 1, s - 1), radius=6, fill=LG + (255,))
    d.line([(0, 0), (s - 3, 0)], fill=WH + (255,)); d.line([(0, 0), (0, s - 3)], fill=WH + (255,))
    d.arc((s - 13, s - 13, s - 1, s - 1), 0, 90, fill=DG + (255,))
    d.line([(s - 1, 0), (s - 1, s - 7)], fill=DG + (255,)); d.line([(0, s - 1), (s - 7, s - 1)], fill=DG + (255,))
    cx = cy = (s - 1) // 2; r = (s - 1) // 2 - 3
    lay = Image.new('L', (s, s), 0); ImageDraw.Draw(lay).ellipse((cx - ring, cy - ring, cx + ring, cy + ring), outline=255)
    clip = Image.new('L', (s, s), 0); ImageDraw.Draw(clip).rectangle((1, 1, s - 3, s - 3), fill=255)
    m = np.minimum(np.array(lay), np.array(clip))
    a = np.array(im); a[m > 0] = DG + (255,); im = Image.fromarray(a); d = ImageDraw.Draw(im)
    for x, y in ((5, 5), (s - 7, 5), (5, s - 7), (s - 7, s - 7)):
        d.ellipse((x - 2, y - 2, x + 2, y + 2), outline=DG + (255,))
        d.arc((x - 2, y - 2, x + 2, y + 2), 180, 270, fill=WH + (255,))
    d.ellipse((cx - r, cy - r, cx + r, cy + r), fill=(0, 0, 0, 255))
    d.ellipse((cx - r, cy - r, cx + r, cy + r), outline=WH + (255,))
    d.polygon([(cx, cy - r + 5), (cx - 3, cy - r), (cx + 3, cy - r)], fill=tuple(DISP[nearest((255, 170, 0))]) + (255,))
    return im, cx, r


def pack_icons(icons):
    """icons.bin: u8 n; n x (u8 w, u8 h, u16 off); data = w*h bytes ARGB2222."""
    hdr = bytearray([len(icons)]); data = bytearray()
    for im in icons:
        a = np.array(im.convert('RGBA'))
        hdr += struct.pack('<BBH', im.width, im.height, len(data))
        for y in range(im.height):
            for x in range(im.width):
                r, g, b, al = a[y, x]
                data.append(0 if al < 128 else argb(nearest((int(r), int(g), int(b)))))
    return bytes(hdr) + bytes(data)


# ------------------------------------------------------------------ map data
def robinson_tables():
    lat = np.arange(0, 95, 5.0)
    X = np.array([1.0, 0.9986, 0.9954, 0.9900, 0.9822, 0.9730, 0.9600, 0.9427, 0.9216, 0.8962, 0.8679, 0.8350, 0.7986, 0.7597, 0.7186, 0.6732, 0.6213, 0.5722, 0.5322])
    Y = np.array([0.0, 0.0620, 0.1240, 0.1860, 0.2480, 0.3100, 0.3720, 0.4340, 0.4958, 0.5571, 0.6176, 0.6769, 0.7346, 0.7903, 0.8435, 0.8936, 0.9394, 0.9761, 1.0])
    return lat, X * ROB_XS, Y


class Proj:
    """Pixel centre -> (lon, lat). Rows are parallels in both projections."""
    def __init__(self, kind):
        self.kind = kind
        w, h = MAP_W, MAP_H
        xs = np.arange(w) + 0.5; ys = np.arange(h) + 0.5
        if kind == 'eq':
            self.lat = np.repeat((LATN - ys / h * (LATN - LATS))[:, None], w, 1)
            self.lon = np.repeat((((CUT_EFF + xs / w * 360 + 180) % 360) - 180)[None, :], h, 0)
            self.inside = np.ones((h, w), bool)
        else:
            lt, X, Y = robinson_tables()
            yN = np.interp(RLATN, lt, Y); yS = -np.interp(-RLATS, lt, Y)
            yv = yN - ys / h * (yN - yS)                     # Robinson y of each row
            latr = np.sign(yv) * np.interp(np.abs(yv), Y, lt)
            xf = np.interp(np.abs(latr), lt, X)               # half-width factor of each row
            u = (xs / w - 0.5) * 2                            # -1..1 across the box
            frac = u[None, :] / xf[:, None]
            self.inside = np.abs(frac) <= 1.0
            self.lat = np.repeat(latr[:, None], w, 1)
            self.lon = ((CUT_EFF + (frac + 1) * 180 + 180) % 360) - 180
            self.row_lat = latr; self.row_xf = xf
        self.w, self.h = w, h


def rasterise_land(rings, proj, ss=4):
    w, h = MAP_W * ss, MAP_H * ss
    im = Image.new('L', (w, h), 0); d = ImageDraw.Draw(im)
    if proj.kind == 'eq':
        for r in rings:
            lon = np.array([p[0] for p in r]); lat = np.array([p[1] for p in r])
            d.polygon(list(zip((lon + 180) / 360 * w, (LATN - lat) / (LATN - LATS) * h)), fill=255)
        a = np.array(im.resize((MAP_W, MAP_H), Image.BOX)) >= 110
        return np.roll(a, -CUT_K, axis=1)
    # Robinson: sample the equirectangular high-res land raster at each sub-pixel's lon/lat
    hi = Image.new('L', (3600, 1800), 0); dh = ImageDraw.Draw(hi)
    for r in rings:
        lon = np.array([p[0] for p in r]); lat = np.array([p[1] for p in r])
        dh.polygon(list(zip((lon + 180) / 360 * 3600, (90 - lat) / 180 * 1800)), fill=255)
    hi = np.array(hi) > 127
    sub = Proj.__new__(Proj); lat_, lon_, ins = sub_samples(proj, ss)
    ii = np.clip(((90 - lat_) / 180 * 1800).astype(int), 0, 1799); jj = (((lon_ + 180) % 360) / 360 * 3600).astype(int) % 3600
    v = hi[ii, jj] & ins
    return v.reshape(MAP_H, ss, MAP_W, ss).mean(axis=(1, 3)) >= 110 / 255


def sub_samples(proj, ss):
    """lon/lat of ss x ss sub-samples per pixel, shape (H*ss, W*ss)."""
    w, h = MAP_W, MAP_H
    xs = (np.arange(w * ss) + 0.5) / ss; ys = (np.arange(h * ss) + 0.5) / ss
    if proj.kind == 'eq':
        lat = np.repeat((LATN - ys / h * (LATN - LATS))[:, None], w * ss, 1)
        lon = np.repeat((((CUT_EFF + xs / w * 360 + 180) % 360) - 180)[None, :], h * ss, 0)
        return lat, lon, np.ones_like(lat, bool)
    lt, X, Y = robinson_tables()
    yN = np.interp(RLATN, lt, Y); yS = -np.interp(-RLATS, lt, Y)
    yv = yN - ys / h * (yN - yS); latr = np.sign(yv) * np.interp(np.abs(yv), Y, lt)
    xf = np.interp(np.abs(latr), lt, X); u = (xs / w - 0.5) * 2; frac = u[None, :] / xf[:, None]
    lat = np.repeat(latr[:, None], w * ss, 1); lon = ((CUT_EFF + (frac + 1) * 180 + 180) % 360) - 180
    return lat, lon, np.abs(frac) <= 1


def grid_idx(lat, lon):
    ii = np.clip(np.round((90 - lat) / 0.25).astype(int), 0, 720); jj = np.round((lon % 360) / 0.25).astype(int) % 1440
    return ii, jj


EX = 70.0      # hillshade exaggeration (user asked for stronger mountains)
GSCALE = 64    # gradient stored as int8 = round(grad * EX * GSCALE)


ERA = os.environ.get('ERA_DIR', 'era5/')   # ERA5 invariant fields (vegetation cover, lakes, wave-model bathymetry); set ERA_DIR


def build_map(kind, rings, clim, elev):
    p = Proj(kind)
    land = rasterise_land(rings, p) & p.inside
    # mean elevation per pixel (4x4 sub-samples)
    lat4, lon4, ins4 = sub_samples(p, 4)
    ii, jj = grid_idx(lat4, lon4)
    mean = elev[ii, jj].reshape(MAP_H, 4, MAP_W, 4).mean(axis=(1, 3))
    tint = np.where(mean > 2500, 2, np.where(mean > 1200, 1, 0)) * land
    # gradient in metres per metre, with longitude spacing shrinking towards the poles
    gy, gx = np.gradient(mean)
    if kind == 'eq':
        dx = (360 / MAP_W) * 111e3 * np.cos(p.lat * D2R)
    else:
        dx = (360 / (MAP_W * p.row_xf[:, None] / 1.0)) * 111e3 * np.cos(p.lat * D2R)
    dy = ((LATN - LATS) / MAP_H) * 111e3
    dzde = gx / np.maximum(dx, 1e3) * EX; dzdn = -gy / dy * EX
    hs = land & (mean > 500)
    ge = np.clip(np.round(dzde * GSCALE), -127, 127).astype(np.int8) * hs
    gn = np.clip(np.round(dzdn * GSCALE), -127, 127).astype(np.int8) * hs
    # snow: per month, count of 4x4 sub-samples whose 0.25 deg cell had snow on the 15th in >= half the years
    snowfrac = np.zeros((12, MAP_H, MAP_W), np.uint8)
    for m in range(12):
        s = (clim[m][ii, jj] >= 0.5) & ins4
        snowfrac[m] = s.reshape(MAP_H, 4, MAP_W, 4).sum(axis=(1, 3))
    snowfrac *= land[None]
    # atlas class (bits 5-7): sea 0 deep, 1 shelf; land 0 grass, 1 forest, 2 arid, 3 tundra, 4 lake
    cvh = np.load(ERA + 'high_vegetation_cover.npy'); cvl = np.load(ERA + 'low_vegetation_cover.npy')
    lake = np.load(ERA + 'lake_cover.npy'); bath = np.load(ERA + 'model_bathymetry.npy'); lsm = np.load(ERA + 'land_sea_mask.npy')
    def px(a): return a[ii, jj].reshape(MAP_H, 4, MAP_W, 4).mean(axis=(1, 3))
    hv, lv, lk = px(cvh), px(cvl), px(lake)
    shallow = px(((bath < 200) | (lsm > 0.5)).astype(np.float32)) > 0.5
    lm = px(lsm)
    # ERA5 vegetation covers are fractions of the whole cell, so coasts and small islands looked bare:
    # measure bare ground against the cell's land part, and only call it arid on mostly-land cells
    bare = np.clip(1 - (hv + lv) / np.maximum(lm, 0.2), 0, 1)
    cls = np.zeros((MAP_H, MAP_W), np.uint8)
    cls[~land & shallow] = 1
    lc = np.zeros_like(cls)
    lc[hv > 0.45] = 1
    lc[(bare > 0.6) & (hv <= 0.45) & (lm > 0.6)] = 2
    lc[(px(desert_grid()) > 0.5) & (hv <= 0.45)] = 2   # named deserts (Australia, Atacama, Kalahari...) whose shrubs ERA5 counts as cover
    lc[(np.abs(p.lat) > 60) & (hv <= 0.45)] = 3
    lc[lk > 0.5] = 4
    cls = np.where(land, lc, cls)
    flags = (land.astype(np.uint8)) | (tint.astype(np.uint8) << 1) | (hs.astype(np.uint8) << 3) | (p.inside.astype(np.uint8) << 4) | (cls << 5)
    ever = np.nonzero((snowfrac >= 1).any(0).ravel())[0]
    # map_*.bin: u16 w, u16 h, u16 nsnow; flags[w*h]; ge[w*h]; gn[w*h]; nsnow x (u16 idx, u8 frac[12])
    out = bytearray(struct.pack('<HHH', MAP_W, MAP_H, len(ever)))
    out += flags.astype(np.uint8).tobytes(); out += ge.astype(np.int8).tobytes(); out += gn.astype(np.int8).tobytes()
    sf = snowfrac.reshape(12, -1)
    for i in ever:
        out += struct.pack('<H', int(i)) + bytes(int(v) for v in sf[:, i])
    return bytes(out), p


# Night darkness setting A-D: (how far each band is from day 0 to night 1, night sea colour)
DARKNESS = [([0, 0.35, 0.65, 0.85, 1], (0, 30, 65)),     # A: version 1
            ([0, 0.5, 0.8, 0.95, 1], (0, 30, 65)),       # B: darker twilight
            ([0, 0.35, 0.65, 0.85, 1], (0, 0, 0)),       # C: black night sea
            ([0, 0.5, 0.8, 0.95, 1], (0, 0, 0)),         # D: both
            ([0, 0.42, 0.72, 0.9, 1], (0, 0, 0)),        # E: black night sea, twilight between C and D
            ([0, 0.5, 0.8, 0.95, 1], 'staged')]          # F: sea goes navy through twilight, black at full night
STAGED_TWILIGHT_SEA = (0, 30, 65)
TWILIGHT_T, NIGHT_SEA = DARKNESS[1]
TABLE = 135 * 2 + 315 + 135   # bytes per darkness: colour, no colour, atlas, height colours (P1)


def desert_grid():
    """1 inside Natural Earth's named deserts on the ERA5 0.25 degree grid (721 x 1440, lon 0..360)."""
    from PIL import Image as _I, ImageDraw as _D
    g = json.load(open(ERA + '../ne2/ne_10m_geography_regions_polys.json'))
    im = _I.new('L', (1440, 721), 0); d = _D.Draw(im)
    skip = {'CAATINGAS', 'PUNJAB'}   # dry forest and farmland, not desert
    for f in g['features']:
        pr = f['properties']
        if pr.get('FEATURECLA') != 'Desert' or pr.get('NAME') in skip: continue
        geom = f['geometry']; polys = geom['coordinates'] if geom['type'] == 'MultiPolygon' else [geom['coordinates']]
        for poly in polys:
            d.polygon([((lo + 180) / 0.25, (90 - la) / 0.25) for lo, la in poly[0]], fill=1)
    a = np.array(im, np.float32)
    return np.roll(a, -720, axis=1)   # -180..180 columns to the grid's 0..360


def atlas_table(tt, night_sea):
    """[surface 7][tint 3][shade 3][band 5]: surfaces deep sea, shelf, grass, forest, arid, tundra, snow (lakes use shelf)."""
    day = [(0, 67, 135), (0, 120, 160), (120, 190, 80), (40, 120, 55), (215, 185, 120), (130, 160, 120), (255, 255, 255)]
    out = bytearray()
    day[4] = tuple(DISP[int(os.environ.get('ARID_IDX', 40))])   # deserts: olive (palette 170,170,0), user's pick
    for si, d in enumerate(day):
        if si < 2 and night_sea == 'staged': n = STAGED_TWILIGHT_SEA if si == 0 else (12, 42, 77)
        elif si < 2: n = night_sea if si == 0 else tuple(min(255, v + 12) for v in night_sea)
        elif si == 6: n = (84, 84, 84)
        elif si == 4: n = (85, 85, 0)   # arid: 0.3x rounds to black on this palette, which reads as a hole
        else: n = tuple(int(v * 0.3) for v in d)
        for tint in range(3):
            for shade in range(3):
                for band in range(5):
                    c = [d[i] * (1 - tt[band]) + n[i] * tt[band] for i in range(3)]
                    if si < 2 and night_sea == 'staged' and band == 4: c = [0, 0, 0]
                    if 2 <= si <= 5:
                        if tint == 1: c = [v * 0.85 + 150 * 0.15 for v in c] if band == 0 else [v * 0.85 for v in c]
                        if tint == 2: c = [v * 0.6 + 140 * 0.4 for v in c] if band == 0 else [v * 0.7 for v in c]
                        if shade == 1: c = [v * 0.6 for v in c]
                        if shade == 2: c = [v * 0.6 + 255 * 0.4 for v in c]
                    elif si == 6 and shade == 1:
                        c = [v * 0.67 for v in c]
                    idx = nearest([int(v) for v in c])
                    if 2 <= si <= 5 and idx == 0:   # land never goes pure black: it reads as a hole
                        idx = 0b010100 if si == 4 else 0b000100   # (85,85,0) arid, (0,85,0) otherwise
                    out.append(argb(idx))
    return bytes(out)


def colour_table_all():
    out = bytearray()
    global TWILIGHT_T, NIGHT_SEA
    for tt, ns in DARKNESS:
        TWILIGHT_T, NIGHT_SEA = tt, ns
        global LOOK
        keep = LOOK; LOOK = 0
        t = colour_table() + atlas_table(tt, ns)
        LOOK = 1
        t += colour_table()[:135]   # style 3: physical-map greens to khaki to brown by height
        LOOK = keep
        assert len(t) == TABLE
        out += t
    return bytes(out)


def cities():
    """cities_eq/rb.bin: u16 n; n x (u8 x, u8 y, u8 big). Natural Earth populated places over 1.5 million."""
    g = json.load(open(ERA + '../ne3/places.json'))
    res = {}
    for kind in ('eq', 'rb'):
        p = Proj(kind); pts = set()
        lt, X, Y = robinson_tables()
        yN = np.interp(RLATN, lt, Y); yS = -np.interp(-RLATS, lt, Y)
        for f in g['features']:
            q = f['properties']
            if q['pop_max'] < 1500000: continue
            la, lo = q['latitude'], q['longitude']
            if kind == 'eq' and not (LATS < la < LATN): continue
            fr = ((lo - CUT_EFF) % 360) / 180 - 1
            if kind == 'eq':
                x = int((fr + 1) / 2 * MAP_W); y = int((LATN - la) / (LATN - LATS) * MAP_H)
            else:
                yv = np.sign(la) * np.interp(abs(la), lt, Y); y = int((yN - yv) / (yN - yS) * MAP_H)
                y = min(max(y, 0), MAP_H - 1); x = int((fr * p.row_xf[y] + 1) / 2 * MAP_W)
            if 0 <= x < MAP_W and 0 <= y < MAP_H: pts.add((x, y, 1 if q['pop_max'] > 8e6 else 0))
        pts = sorted(pts)
        res[kind] = struct.pack('<H', len(pts)) + b''.join(struct.pack('<BBB', *t) for t in pts)
    return res


# land colour by height: 0 = darker with height (the first look), 1 = physical-map greens to khaki to brown
LOOK = int(os.environ.get('LOOK', 0))
PHYS = [(142, 227, 145), tuple(int(v) for v in os.environ.get('PHYS1', '200,200,120').split(',')), tuple(int(v) for v in os.environ.get('PHYS2', '170,120,70').split(','))]


def colour_table():
    """colours.bin: [style][surface][tint][shade][band] palette bytes. style 0 colour, 1 no colour.
    surface 0 sea, 1 land, 2 snow; tint 0 low, 1 high, 2 very high; shade 0 none, 1 dark, 2 lit;
    band 0 day .. 4 night. Snow keeps its whiteness: it ignores the height tint and only shows
    shading as light grey, so mountains and snow are both visible."""
    staged = NIGHT_SEA == 'staged'
    STY = {0: dict(land=((142, 227, 145), (43, 74, 44)), sea=((0, 67, 135), STAGED_TWILIGHT_SEA if staged else NIGHT_SEA), snow=((255, 255, 255), (84, 84, 84))),
           1: dict(land=((171, 171, 171), (84, 84, 84)), sea=((0, 0, 0), (0, 0, 0)), snow=((255, 255, 255), (171, 171, 171)))}
    GREYS = {0: 0, 84: 21, 171: 42, 255: 63}
    def grey(c):   # no-colour map: nearest of the four greys
        l = 0.3 * c[0] + 0.59 * c[1] + 0.11 * c[2]
        return GREYS[min(GREYS, key=lambda g: abs(g - l))]
    tt = TWILIGHT_T
    out = bytearray()
    for st in (0, 1):
        for surf in ('sea', 'land', 'snow'):
            a, b = STY[st][surf]
            for tint in range(3):
                for shade in range(3):
                    for band in range(5):
                        a0 = a
                        if surf == 'land' and st == 0 and LOOK == 1: a0 = PHYS[tint]   # physical-map colours by height
                        c = [a0[i] * (1 - tt[band]) + b[i] * tt[band] for i in range(3)]
                        if staged and st == 0 and surf == 'sea' and band == 4: c = [0, 0, 0]
                        if surf == 'land':
                            if st == 0:
                                if LOOK == 0 and tint == 1: c = [v * 0.8 for v in c]
                                if LOOK == 0 and tint == 2: c = [v * 0.55 for v in c]
                                if shade == 1: c = [v * 0.6 for v in c]
                                if shade == 2: c = [v * 0.6 + 255 * 0.4 for v in c]
                            else:
                                if tint and band == 0: c = [84] * 3            # high ground darker by day
                                if shade == 1: c = [v * 0.45 for v in c]
                                if shade == 2: c = [min(255, v * 1.6) for v in c]
                        elif surf == 'snow':
                            if shade == 1: c = [v * 0.67 for v in c]           # shadowed snow: light grey
                        c = [int(v) for v in c]
                        out.append(argb(grey(c) if st == 1 else nearest(c)))
    return bytes(out)


# ------------------------------------------------------------------ main
def main():
    land_path, clim_path, elev_path = sys.argv[1:4]
    os.makedirs(OUT, exist_ok=True)
    geo = json.load(open(land_path)); rings = []
    for f in geo['features']:
        g = f['geometry']; polys = g['coordinates'] if g['type'] == 'MultiPolygon' else [g['coordinates']]
        for p in polys: rings.append(p[0])
    clim = np.load(clim_path).astype(np.float32); elev = np.load(elev_path).astype(np.float32)

    # fonts: 0 row text, 1 small labels, 2 date, 3 time digits, 4 small LCD digits
    fonts = [render_font(TERM, 18.5, CHARSET), render_font(TERM, 14.5, CHARSET), render_font(TERM, 22.5, CHARSET),
             render_font(DSEG, 57, '0123456789: !', ref='8'), render_font(DSEG, 16, '0123456789- ', ref='8')]   # 4: small LCD digits (compass)
    open(os.path.join(OUT, 'fonts.bin'), 'wb').write(pack_fonts([g for g, _ in fonts]))

    ic = {}
    for n in ('sun_up', 'sun_down', 'globe', 'umbrella', 'tide_hi', 'tide_lo', 'walk', 'sleep', 'heart', 'bt'):
        ic[n] = Image.open(os.path.join(RES, 'icons', n + '.png')).convert('RGBA')
    for k in ('sun', 'night', 'partly', 'partly_night', 'cloudy', 'rain', 'heavy_rain', 'sleet', 'snow', 'heavy_snow', 'unknown'):
        ic['wx_' + k] = wx_icon(k)
    for lv in range(4):
        ic['wind%d' % lv] = wind_icon(lv)
    ic['sunmark'] = sun_marker()
    plate, pc, pr = compass_plate(PLATE_S, PLATE_S // 2 + 2)   # covers the map block and the row under it (87 px)
    ic['plate'] = plate
    plate_s, pcs, prs = compass_plate(79, 41)   # when the time box sits right under the map block
    ic['plate_small'] = plate_s
    names = list(ic)
    open(os.path.join(OUT, 'icons.bin'), 'wb').write(pack_icons([ic[n] for n in names]))
    preview = Image.new('RGBA', (sum(ic[n].width + 3 for n in names if not n.startswith('plate')), 16), (40, 40, 40, 255)); x = 0
    for n in names:
        if n.startswith('plate'): continue
        preview.alpha_composite(ic[n], (x, 1)); x += ic[n].width + 3
    os.makedirs(os.path.join(ROOT, 'build'), exist_ok=True)
    preview.resize((preview.width * 6, preview.height * 6), Image.NEAREST).save(os.path.join(ROOT, 'build', 'icons_preview.png'))

    eq, _ = build_map('eq', rings, clim, elev)
    rb, _ = build_map('rb', rings, clim, elev)
    open(os.path.join(OUT, 'map_eq.bin'), 'wb').write(eq)
    open(os.path.join(OUT, 'map_rb.bin'), 'wb').write(rb)
    open(os.path.join(OUT, 'colours.bin'), 'wb').write(colour_table_all())
    for k, v in cities().items():
        open(os.path.join(OUT, 'cities_%s.bin' % k), 'wb').write(v)

    lt, X, Y = robinson_tables()
    yN = float(np.interp(RLATN, lt, Y)); yS = -float(np.interp(-RLATS, lt, Y))
    h = []
    h.append('// Generated by tools/gen_assets.py. Do not edit.')
    h.append('#pragma once')
    for i, n in enumerate(names):
        h.append('#define IC_%s %d' % (n.upper(), i))
    h.append('#define NUM_ICONS %d' % len(names))
    h.append('#define MAP_X %d\n#define MAP_Y %d\n#define MAP_W %d\n#define MAP_H %d' % (MAP_X, MAP_Y, MAP_W, MAP_H))
    h.append('#define MAP_LATN %d\n#define MAP_LATS %d' % (LATN, LATS))
    h.append('#define ROB_LATN %d\n#define ROB_LATS %d' % (RLATN, RLATS))
    h.append('#define MAP_CUT_E6 %d  // effective left-edge longitude, micro-degrees' % round(CUT_EFF * 1e6))
    h.append('#define GRAD_SCALE %d' % GSCALE)
    h.append('#define ROW_H %d\n#define BOX_H %d\n#define TL_ROWS %d' % (ROW_H, BOX_H, TL_ROWS))
    h.append('#define BOX_TIME_Y %d\n#define BOX_LINE_Y %d\n#define BOX_DATE_Y %d' % (BOX_TIME_Y, BOX_LINE_Y, BOX_DATE_Y))
    h.append('#define PLATE_CX %d\n#define PLATE_R %d\n#define PLATE_SIZE %d' % (pc, pr, plate.size[1]))
    h.append('#define PLATE_SMALL_CX %d\n#define PLATE_SMALL_R %d\n#define PLATE_SMALL_SIZE %d' % (pcs, prs, plate_s.size[1]))
    h.append('#define TIME_CAP_H %d' % (57))
    # Robinson row tables (Q16 half-width factor and latitude in micro-degrees per row)
    ys = np.arange(MAP_H) + 0.5
    yv = yN - ys / MAP_H * (yN - yS); latr = np.sign(yv) * np.interp(np.abs(yv), Y, lt); xf = np.interp(np.abs(latr), lt, X)
    h.append('static const int32_t ROB_LAT_E4[MAP_H] = {%s};' % ','.join(str(int(round(v * 1e4))) for v in latr))
    h.append('static const int32_t ROB_XF_Q16[MAP_H] = {%s};' % ','.join(str(int(round(v * 65536))) for v in xf))
    # glyph metrics needed for layout
    for fi, (g, cap) in enumerate(fonts):
        h.append('// font %d: cap_top=%d' % (fi, cap))
    open(os.path.join(ROOT, 'src', 'c', 'gen_layout.h'), 'w').write('\n'.join(h) + '\n')
    h.append('#define COLOUR_TABLE %d' % TABLE)
    open(os.path.join(ROOT, 'src', 'c', 'gen_layout.h'), 'w').write('\n'.join(h) + '\n')
    for n in ('fonts.bin', 'icons.bin', 'map_eq.bin', 'map_rb.bin', 'colours.bin', 'cities_eq.bin', 'cities_rb.bin'):
        print(n, os.path.getsize(os.path.join(OUT, n)))


if __name__ == '__main__':
    main()
