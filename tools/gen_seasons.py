#!/usr/bin/env python3
"""Add the seasons to the baked maps (resources/data/map_eq.bin and map_rb.bin).

gen_assets.py bakes monthly snow for land pixels: a list of (pixel, how many of its 4x4 sub-samples
have snow in each month). This adds, the same way:
  sea ice   ERA5 sea ice cover (Copernicus Climate Change Service), for sea pixels, so the polar seas
            freeze and thaw (in the seasons list below, to keep the file small). A 0.25 degree cell counts as frozen in a month when it
            is at least half covered in at least half of 2015-2024, the same rule as the snow.
  glaciers  Natural Earth glaciated areas (public domain): a land pixel with at least GLAC of its area
            under glacier keeps its snow all year, so ranges that look white from space all year stay white
            (the Alps, Karakoram, Himalaya, Caucasus, Rockies, Alaska, Iceland, Patagonia, Norway).
            At this size that makes them a little bigger than they are.
and a new list after the snow: u16 n; n x (u16 pixel, u16 months), months = bit m set when pixel is in its
"off season" in month m (m 0 = January): for a sea pixel that is sea ice, for land:
  dry land  grass, farmland and savanna in its dry or cold season, drawn brown;
  autumn    forest pixels while their leaves turn, drawn orange-brown.
from NOAA's climate data record of VIIRS NDVI (greenness from satellite, 2019-2021, every third day,
monthly maximum to see past clouds).

Inputs (one folder): sic_<year>_<month>.npy (ERA5 sea ice, 721 x 1440), type_of_high_vegetation_2020_01.npy (ERA5), nd_<yyyymmdd>.npy (NDVI, 720 x 1440,
0.25 degree cells from 90N), glacier_hi.npy (Natural Earth glaciers rasterised on a 0.05 degree grid).
Run it on the maps gen_assets.py made (git checkout them first if an earlier run changed them):
  python3 -I tools/gen_seasons.py <folder>
"""
import os, re, struct, sys
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gen_assets as G

F_LAND, F_INSIDE = 1, 16
GLAC, GLAC_ONE = 0.25, 0.05   # glacier share that keeps a pixel white all year; a range's iciest pixel needs only GLAC_ONE
FOREST, ARID = 1, 2  # atlas classes in flags bits 5-7


def ice_climatology(folder):
    by_month = {m: [] for m in range(1, 13)}
    for f in os.listdir(folder):
        mt = re.match(r'sic_(\d{4})_(\d\d)\.npy$', f)
        if mt: by_month[int(mt.group(2))].append(np.nan_to_num(np.load(os.path.join(folder, f)).astype(np.float32)) >= 0.5)
    return [np.mean(by_month[m], axis=0) >= 0.5 for m in range(1, 13)]


def ndvi_year_mean(folder):
    """Mean NDVI over every day file, 720 x 1440: how green a place is through the whole year."""
    s = n = None
    for f in sorted(os.listdir(folder)):
        if not re.match(r'nd_\d{8}\.npy$', f): continue
        a = np.load(os.path.join(folder, f)).astype(np.float32); ok = np.isfinite(a)
        s = np.where(ok, a, 0) if s is None else s + np.where(ok, a, 0)
        n = ok.astype(np.int32) if n is None else n + ok
    return np.where(n > 0, s / np.maximum(n, 1), np.nan).astype(np.float32)


def ndvi_climatology(folder):
    """Mean over the years of each month's maximum NDVI, 12 x 720 x 1440 (NaN where never seen)."""
    acc = {}
    for f in sorted(os.listdir(folder)):
        mt = re.match(r'nd_(\d{4})(\d\d)\d\d\.npy$', f)
        if not mt: continue
        k = (int(mt.group(1)), int(mt.group(2)))
        a = np.load(os.path.join(folder, f)).astype(np.float32)
        acc[k] = a if k not in acc else np.fmax(acc[k], a)
    out = np.full((12, 720, 1440), np.nan, np.float32)
    for m in range(1, 13):
        ys = [acc[k] for k in acc if k[1] == m]
        if ys:
            with np.errstate(all='ignore'): out[m - 1] = np.nanmean(ys, axis=0)
    return out


def off_season(nd, cls, decid):
    """12 x N bools: dry months for open land, turning months for deciduous forest. nd: 12 x N mean NDVI per pixel."""
    with np.errstate(all='ignore'):
        mx, mn = np.nanmax(nd, 0), np.nanmin(nd, 0)
        dry = (nd < np.maximum(0.32, 0.6 * mx)[None]) & ((mx - nd) > 0.15) & (mx >= 0.4)[None]
        # land that is never green (dry scrub: inner Australia, the Kalahari, the US West): brown all year,
        # as the satellite pictures show it, but not the cold tundra, which is only grey in winter
        dry |= ((YM < 0.28) & (mx < 0.5) & (np.abs(LAT) < 50))[None] & np.isfinite(nd)
        prev, nxt = np.roll(nd, 1, 0), np.roll(nd, -1, 0)
        # the leaves turn while the greenness is part way down from summer's peak and still falling
        drop = (mx[None] - nd) / (mx - mn)[None]
        turning = (drop >= 0.2) & (drop <= 0.65) & (nxt < nd) & (nd < prev) & (mx - mn > 0.2)[None]
    turning &= AUTUMN   # September to November in the north, March to May in the south
    forest = cls == FOREST
    return np.where(forest[None], turning & decid[None], dry & (cls != ARID)[None])


def add_seasons(path, kind, ice, ndvi, glac):
    global TYPE_H, COVER_H, LSM
    b = open(path, 'rb').read()
    w, h, n = struct.unpack('<HHH', b[:6])
    npix = w * h
    flags = np.frombuffer(b, np.uint8, npix, 6)
    land = (flags & F_LAND) != 0
    cls = flags >> 5
    base = 6 + 3 * npix
    snow = {}
    for k in range(n):
        e = b[base + 14 * k: base + 14 * (k + 1)]
        idx = e[0] | (e[1] << 8)
        if land[idx]: snow[idx] = bytes(e[2:])   # the land snow from gen_assets.py; sea entries are redone
    p = G.Proj(kind)
    lat4, lon4, ins4 = G.sub_samples(p, 4)
    # sea ice
    ii, jj = G.grid_idx(lat4, lon4)
    sea = ((flags & F_INSIDE) != 0) & ~land
    frac = np.zeros((12, npix), np.uint8)
    for m in range(12):
        frac[m] = (ice[m][ii, jj] & ins4).reshape(h, 4, w, 4).sum(axis=(1, 3)).ravel()
    frozen = (frac.astype(int) * 100 >= 35 * 16) & sea[None]   # the watch's snow rule: 35% of the sub-samples
    # coasts: the snow share counts the sea sub-samples too, so scale it to the land part (ERA5 land-sea mask)
    nland = ((LSM[ii, jj] >= 0.5) & ins4).reshape(h, 4, w, 4).sum(axis=(1, 3)).ravel()
    for idx, e in list(snow.items()):
        k = int(nland[idx])
        if 0 < k < 16: snow[idx] = bytes(min(16, (v * 16 + k // 2) // k) for v in e)
    # small islands and coasts with no snow value of their own take their snowy neighbours' (ERA5's 0.25 degree
    # cells miss them), so the Arctic isn't speckled green
    sf = np.zeros((12, npix), np.float32)
    for idx, e in snow.items(): sf[:, idx] = list(e)
    sf3 = sf.reshape(12, h, w); has = np.zeros(npix, bool); has[list(snow)] = True
    land2 = land.reshape(h, w); acc = np.zeros((12, h, w)); cnt = np.zeros((h, w))
    for dy in (-1, 0, 1):
        for dx in (-1, 0, 1):
            if dy == 0 and dx == 0: continue
            src = np.roll(np.roll(sf3, dy, 1), dx, 2); ok = np.roll(np.roll(land2, dy, 0), dx, 1)
            if dy == 1: ok[0] = False
            if dy == -1: ok[-1] = False
            acc += src * ok[None]; cnt += ok
    fill = (acc / np.maximum(cnt, 1)[None]).reshape(12, npix)
    for idx in np.nonzero(land & ~has & (cnt.ravel() >= 2) & (fill.max(0) >= 6))[0]:
        snow[int(idx)] = bytes(int(round(v)) for v in fill[:, idx])
    # lone islands in the polar seas: as snowy as the sea ice around them
    ice3 = (frac.astype(np.float32) * sea[None]).reshape(12, h, w); sea2 = sea.reshape(h, w)
    acc = np.zeros((12, h, w)); cnt = np.zeros((h, w))
    for dy in (-1, 0, 1):
        for dx in (-1, 0, 1):
            src = np.roll(np.roll(ice3, dy, 1), dx, 2); ok = np.roll(np.roll(sea2, dy, 0), dx, 1)
            acc += src * ok[None]; cnt += ok
    isle = (acc / np.maximum(cnt, 1)[None]).reshape(12, npix)
    for idx in np.nonzero(land & (cnt.ravel() >= 1) & (isle.max(0) >= 6))[0]:
        old = np.frombuffer(snow.get(int(idx), bytes(12)), np.uint8)
        snow[int(idx)] = bytes(int(max(o, round(v))) for o, v in zip(old, isle[:, idx]))
    # glaciers: white all year
    gf = glac.ravel()
    nglac = 0
    g2 = glac.copy(); pad = np.pad(glac, 3); peak = np.zeros_like(glac)
    for dy in range(7):
        for dx in range(7): peak = np.maximum(peak, pad[dy:dy + h, dx:dx + w])
    keep = ((glac >= GLAC) | ((glac >= GLAC_ONE) & (glac >= peak))).ravel()   # every range keeps at least its iciest pixel
    for idx in np.nonzero(land & keep)[0]:
        snow[int(idx)] = bytes([16] * 12); nglac += 1
    # land seasons from NDVI, averaged over each pixel's sub-samples
    ni = np.clip(((90 - lat4) / 0.25).astype(int), 0, 719); nj = (((lon4 + 180) % 360) / 0.25).astype(int) % 1440
    nd = np.empty((12, npix), np.float32)
    for m in range(12):
        v = np.where(ins4, ndvi[m][ni, nj], np.nan).reshape(h, 4, w, 4)
        with np.errstate(all='ignore'): nd[m] = np.nanmean(v, axis=(1, 3)).ravel()
    # deciduous forest (ERA5 high vegetation types 3 deciduous needleleaf, 5 deciduous broadleaf, 18 mixed, 19 interrupted), away from the tropics
    # a sub-sample counts when its cell is mostly trees (ERA5 high vegetation cover) of a leaf-dropping kind
    leafy = np.isin(np.round(TYPE_H[ii, jj]), (3, 5, 18)) & (COVER_H[ii, jj] >= 0.5) & ins4
    decid = leafy.reshape(h, 4, w, 4).mean(axis=(1, 3)).ravel() >= 0.5
    decid &= np.abs(p.lat.ravel()) > 25
    north = p.lat.ravel() > 0
    global AUTUMN, LAT, YM
    LAT = p.lat.ravel()
    v = np.where(ins4, NDVI_YEAR[ni, nj], np.nan).reshape(h, 4, w, 4)
    with np.errstate(all='ignore'): YM = np.nanmean(v, axis=(1, 3)).ravel()
    AUTUMN = np.array([[(m in (8, 9, 10)) if nth else (m in (2, 3, 4)) for nth in north] for m in range(12)])
    off = (off_season(nd, cls, decid) & land[None]) | frozen
    months = (off * (1 << np.arange(12))[:, None]).sum(0).astype(np.uint16)
    season = [(int(i), int(months[i])) for i in np.nonzero(months)[0]]
    out = bytearray(struct.pack('<HHH', w, h, len(snow))) + b[6:base]
    for idx in sorted(snow): out += struct.pack('<H', idx) + snow[idx]
    out += struct.pack('<H', len(season))
    for idx, mm in season: out += struct.pack('<HH', idx, mm)
    open(path, 'wb').write(bytes(out))
    nf = sum(1 for i, _ in season if cls[i] == FOREST)
    print(os.path.basename(path), 'snow+ice entries', n, '->', len(snow), '| glacier pixels', nglac, '| season pixels', len(season), '(forest', nf, ') | bytes', len(out))


if __name__ == '__main__':
    d = sys.argv[1]
    TYPE_H = np.load(os.path.join(d, 'type_of_high_vegetation_2020_01.npy')).astype(np.float32)
    COVER_H = np.load(os.path.join(d, 'high_vegetation_cover_2020_01.npy')).astype(np.float32)
    LSM = np.load(os.path.join(d, 'land_sea_mask_2020_01.npy')).astype(np.float32)
    global NDVI_YEAR
    NDVI_YEAR = ndvi_year_mean(d)
    ice = ice_climatology(d); ndvi = ndvi_climatology(d); hi = np.load(os.path.join(d, 'glacier_hi.npy'))
    for kind in ('eq', 'rb'):
        p = G.Proj(kind); lat, lon, ins = G.sub_samples(p, 16)
        gi = np.clip(((90 - lat) / 180 * hi.shape[0]).astype(int), 0, hi.shape[0] - 1); gj = (((lon + 180) % 360) / 360 * hi.shape[1]).astype(int) % hi.shape[1]
        glac = (hi[gi, gj] & ins).reshape(G.MAP_H, 16, G.MAP_W, 16).mean(axis=(1, 3))
        add_seasons(os.path.join(G.OUT, 'map_%s.bin' % kind), kind, ice, ndvi, glac)
