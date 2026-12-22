// Prints, as JSON, the IANA time zone of every pixel of the small map (flat and Robinson, a 3x3 vote
// inside each pixel) and of each city in a list. Run by tools/gen_tzmap.py, which passes the map
// geometry and the cities on stdin. Needs: npm install @photostructure/tz-lookup
const tz = require('@photostructure/tz-lookup');
const inp = JSON.parse(require('fs').readFileSync(0, 'utf8'));
const W = inp.W, H = inp.H, cut = inp.cut, LATN = inp.latn, LATS = inp.lats, RLAT = inp.rob_lat, RXF = inp.rob_xf;
function wrap(l) { while (l >= 180) l -= 360; while (l < -180) l += 360; return l; }
function pix(proj, x, y) {   // lat, lon for a point inside the pixel (x, y fractional), or null outside Robinson
  if (!proj) return [LATN - y * (LATN - LATS) / H, wrap(cut + x * 360 / W)];
  const yi = Math.min(H - 1, Math.max(0, Math.floor(y)));
  const u = 2 * x / W - 1, f = u / RXF[yi];
  if (Math.abs(f) > 1) return null;
  return [RLAT[yi], wrap(cut + (f + 1) * 180)];
}
const out = { flat: [], rob: [], cities: inp.cities.map(c => tz(c[0], c[1])) };
for (const proj of [0, 1]) {
  const a = proj ? out.rob : out.flat;
  for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) {
    const votes = {};
    for (const dy of [0.17, 0.5, 0.83]) for (const dx of [0.17, 0.5, 0.83]) {
      const p = pix(proj, x + dx, y + dy);
      if (!p) continue;
      const z = tz(Math.max(-89.9, Math.min(89.9, p[0])), p[1]);
      votes[z] = (votes[z] || 0) + 1;
    }
    let best = '', n = 0;
    for (const z in votes) if (votes[z] > n) { best = z; n = votes[z]; }
    a.push(best);
  }
}
process.stdout.write(JSON.stringify(out));
