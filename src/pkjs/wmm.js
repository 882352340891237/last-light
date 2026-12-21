// World Magnetic Model 2025 (NOAA NCEI / BGS, public domain), valid 2025-2030.
// Magnetic declination at sea level, so the compass can point to true north.
// [n, m, g, h, dg, dh] in nT and nT/year, epoch 2025.0.
var COF = [[1, 0, -29351.8, 0.0, 12.0, 0.0],
  [1, 1, -1410.8, 4545.4, 9.7, -21.5],
  [2, 0, -2556.6, 0.0, -11.6, 0.0],
  [2, 1, 2951.1, -3133.6, -5.2, -27.7],
  [2, 2, 1649.3, -815.1, -8.0, -12.1],
  [3, 0, 1361.0, 0.0, -1.3, 0.0],
  [3, 1, -2404.1, -56.6, -4.2, 4.0],
  [3, 2, 1243.8, 237.5, 0.4, -0.3],
  [3, 3, 453.6, -549.5, -15.6, -4.1],
  [4, 0, 895.0, 0.0, -1.6, 0.0],
  [4, 1, 799.5, 278.6, -2.4, -1.1],
  [4, 2, 55.7, -133.9, -6.0, 4.1],
  [4, 3, -281.1, 212.0, 5.6, 1.6],
  [4, 4, 12.1, -375.6, -7.0, -4.4],
  [5, 0, -233.2, 0.0, 0.6, 0.0],
  [5, 1, 368.9, 45.4, 1.4, -0.5],
  [5, 2, 187.2, 220.2, 0.0, 2.2],
  [5, 3, -138.7, -122.9, 0.6, 0.4],
  [5, 4, -142.0, 43.0, 2.2, 1.7],
  [5, 5, 20.9, 106.1, 0.9, 1.9],
  [6, 0, 64.4, 0.0, -0.2, 0.0],
  [6, 1, 63.8, -18.4, -0.4, 0.3],
  [6, 2, 76.9, 16.8, 0.9, -1.6],
  [6, 3, -115.7, 48.8, 1.2, -0.4],
  [6, 4, -40.9, -59.8, -0.9, 0.9],
  [6, 5, 14.9, 10.9, 0.3, 0.7],
  [6, 6, -60.7, 72.7, 0.9, 0.9],
  [7, 0, 79.5, 0.0, -0.0, 0.0],
  [7, 1, -77.0, -48.9, -0.1, 0.6],
  [7, 2, -8.8, -14.4, -0.1, 0.5],
  [7, 3, 59.3, -1.0, 0.5, -0.8],
  [7, 4, 15.8, 23.4, -0.1, 0.0],
  [7, 5, 2.5, -7.4, -0.8, -1.0],
  [7, 6, -11.1, -25.1, -0.8, 0.6],
  [7, 7, 14.2, -2.3, 0.8, -0.2],
  [8, 0, 23.2, 0.0, -0.1, 0.0],
  [8, 1, 10.8, 7.1, 0.2, -0.2],
  [8, 2, -17.5, -12.6, 0.0, 0.5],
  [8, 3, 2.0, 11.4, 0.5, -0.4],
  [8, 4, -21.7, -9.7, -0.1, 0.4],
  [8, 5, 16.9, 12.7, 0.3, -0.5],
  [8, 6, 15.0, 0.7, 0.2, -0.6],
  [8, 7, -16.8, -5.2, -0.0, 0.3],
  [8, 8, 0.9, 3.9, 0.2, 0.2],
  [9, 0, 4.6, 0.0, -0.0, 0.0],
  [9, 1, 7.8, -24.8, -0.1, -0.3],
  [9, 2, 3.0, 12.2, 0.1, 0.3],
  [9, 3, -0.2, 8.3, 0.3, -0.3],
  [9, 4, -2.5, -3.3, -0.3, 0.3],
  [9, 5, -13.1, -5.2, 0.0, 0.2],
  [9, 6, 2.4, 7.2, 0.3, -0.1],
  [9, 7, 8.6, -0.6, -0.1, -0.2],
  [9, 8, -8.7, 0.8, 0.1, 0.4],
  [9, 9, -12.9, 10.0, -0.1, 0.1],
  [10, 0, -1.3, 0.0, 0.1, 0.0],
  [10, 1, -6.4, 3.3, 0.0, 0.0],
  [10, 2, 0.2, 0.0, 0.1, -0.0],
  [10, 3, 2.0, 2.4, 0.1, -0.2],
  [10, 4, -1.0, 5.3, -0.0, 0.1],
  [10, 5, -0.6, -9.1, -0.3, -0.1],
  [10, 6, -0.9, 0.4, 0.0, 0.1],
  [10, 7, 1.5, -4.2, -0.1, 0.0],
  [10, 8, 0.9, -3.8, -0.1, -0.1],
  [10, 9, -2.7, 0.9, -0.0, 0.2],
  [10, 10, -3.9, -9.1, -0.0, -0.0],
  [11, 0, 2.9, 0.0, 0.0, 0.0],
  [11, 1, -1.5, 0.0, -0.0, -0.0],
  [11, 2, -2.5, 2.9, 0.0, 0.1],
  [11, 3, 2.4, -0.6, 0.0, -0.0],
  [11, 4, -0.6, 0.2, 0.0, 0.1],
  [11, 5, -0.1, 0.5, -0.1, -0.0],
  [11, 6, -0.6, -0.3, 0.0, -0.0],
  [11, 7, -0.1, -1.2, -0.0, 0.1],
  [11, 8, 1.1, -1.7, -0.1, -0.0],
  [11, 9, -1.0, -2.9, -0.1, 0.0],
  [11, 10, -0.2, -1.8, -0.1, 0.0],
  [11, 11, 2.6, -2.3, -0.1, 0.0],
  [12, 0, -2.0, 0.0, 0.0, 0.0],
  [12, 1, -0.2, -1.3, 0.0, -0.0],
  [12, 2, 0.3, 0.7, -0.0, 0.0],
  [12, 3, 1.2, 1.0, -0.0, -0.1],
  [12, 4, -1.3, -1.4, -0.0, 0.1],
  [12, 5, 0.6, -0.0, -0.0, -0.0],
  [12, 6, 0.6, 0.6, 0.1, -0.0],
  [12, 7, 0.5, -0.1, -0.0, -0.0],
  [12, 8, -0.1, 0.8, 0.0, 0.0],
  [12, 9, -0.4, 0.1, 0.0, -0.0],
  [12, 10, -0.2, -1.0, -0.1, -0.0],
  [12, 11, -1.3, 0.1, -0.0, 0.0],
  [12, 12, -0.7, 0.2, -0.1, -0.1]];
var MAXN = 12, EPOCH = 2025.0;

// A newer model can replace the built-in one without an app update: index.js fetches the official
// coefficient file (the WMM.COF text format NOAA publishes) about once a month from this project's
// repository and passes it here. Returns true if the text parsed as a complete model.
function setModel(text) {
  if (typeof text !== 'string') return false;
  var lines = text.split(/\r?\n/), epoch = parseFloat(lines[0]), rows = [];
  if (!(epoch >= 2025 && epoch < 2100)) return false;
  for (var i = 1; i < lines.length; i++) {
    var p = lines[i].trim().split(/\s+/).map(Number);
    if (p[0] >= 9999) break;
    if (p.length < 6 || p.some(isNaN) || p[0] < 1 || p[0] > MAXN || p[1] < 0 || p[1] > p[0]) return false;
    rows.push(p.slice(0, 6));
  }
  if (rows.length !== MAXN * (MAXN + 3) / 2) return false;   // 90 rows for degree 12
  COF = rows; EPOCH = epoch;
  return true;
}
function modelEpoch() { return EPOCH; }

function declination(latDeg, lonDeg, decimalYear) {
  // a model is valid for 5 years from its epoch; past that the secular change isn't extrapolated further,
  // so an expired model holds its last values (off by well under a degree for the first few years)
  var dt = Math.max(0, Math.min(5, decimalYear - EPOCH));
  var g = [], h = [];
  for (var n = 0; n <= MAXN; n++) { g.push([]); h.push([]); for (var m = 0; m <= MAXN; m++) { g[n].push(0); h[n].push(0); } }
  COF.forEach(function (c) { g[c[0]][c[1]] = c[2] + dt * c[4]; h[c[0]][c[1]] = c[3] + dt * c[5]; });
  // geodetic (WGS84, height 0) to geocentric
  var a = 6378.137, f = 1 / 298.257223563, e2 = f * (2 - f), re = 6371.2;
  var lat = latDeg * Math.PI / 180, lon = lonDeg * Math.PI / 180;
  var sl = Math.sin(lat), cl = Math.cos(lat);
  var Rc = a / Math.sqrt(1 - e2 * sl * sl);
  var p = Rc * cl, z = Rc * (1 - e2) * sl;
  var r = Math.sqrt(p * p + z * z), phc = Math.asin(z / r);
  var sp = Math.sin(phc), cp = Math.cos(phc);
  // Schmidt semi-normalised associated Legendre functions and derivatives
  var P = [], dP = [];
  for (n = 0; n <= MAXN; n++) { P.push([]); dP.push([]); for (m = 0; m <= MAXN; m++) { P[n].push(0); dP[n].push(0); } }
  P[0][0] = 1;
  for (n = 1; n <= MAXN; n++) {
    for (m = 0; m <= n; m++) {
      if (n === m) {
        var k = n === 1 ? 1 : Math.sqrt((2 * n - 1) / (2 * n));
        P[n][m] = k * cp * P[n - 1][m - 1];
        dP[n][m] = k * (cp * dP[n - 1][m - 1] + sp * P[n - 1][m - 1]);
        if (n === 1) { P[1][1] = cp; dP[1][1] = sp; }
      } else {
        var k1 = (2 * n - 1) / Math.sqrt(n * n - m * m), k2 = n - 1 > m ? Math.sqrt(((n - 1) * (n - 1) - m * m)) / Math.sqrt(n * n - m * m) : 0;
        P[n][m] = k1 * sp * P[n - 1][m] - (n - 1 > m || n - 2 >= m ? k2 * (n >= 2 ? P[n - 2][m] : 0) : 0);
        dP[n][m] = k1 * (sp * dP[n - 1][m] - cp * P[n - 1][m]) - (n >= 2 ? k2 * dP[n - 2][m] : 0);
      }
    }
  }
  var X = 0, Y = 0, Z = 0;
  for (n = 1; n <= MAXN; n++) {
    var ar = Math.pow(re / r, n + 2);
    for (m = 0; m <= n; m++) {
      var cm = Math.cos(m * lon), sm = Math.sin(m * lon);
      var gh = g[n][m] * cm + h[n][m] * sm;
      X += ar * gh * dP[n][m];
      Y += ar * m * (g[n][m] * sm - h[n][m] * cm) * P[n][m] / (cp || 1e-9);
      Z += -(n + 1) * ar * gh * P[n][m];
    }
  }
  // rotate geocentric to geodetic north
  var psi = phc - lat;
  var Xd = X * Math.cos(psi) - Z * Math.sin(psi);
  return Math.atan2(Y, Xd) * 180 / Math.PI;
}

module.exports = { declination: declination, setModel: setModel, modelEpoch: modelEpoch };
