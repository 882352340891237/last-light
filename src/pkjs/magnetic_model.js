// The World Magnetic Model 2025 (NOAA NCEI and BGS, public domain): how far a compass is off true north at sea level. It
// runs from 2025 to 2030. The names n, m, g, h, P, X, Y and Z are the ones in the model's technical report.

// [n, m, g, h, change of g, change of h] in nT, and nT a year
var coefficients = [[1, 0, -29351.8, 0.0, 12.0, 0.0],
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
var epoch = 2025;   // the year that the coefficients are for
var DEGREE = 12;
var VALID_YEARS = 5;

// Replaces the built-in coefficients with the text of a newer WMM.COF, as NOAA publishes it. Returns whether that was a
// complete model; if not, nothing changes.
function setModel(text) {
  var LAST_LINE = 9999;
  if (typeof text !== 'string') return false;
  var lines = text.split(/\r?\n/), newEpoch = parseFloat(lines[0]), rows = [];
  if (!(newEpoch >= 2025 && newEpoch < 2100)) return false;
  for (var i = 1; i < lines.length; i++) {
    var row = lines[i].trim().split(/\s+/).map(Number), n = row[0], m = row[1];
    if (n >= LAST_LINE) break;
    if (row.length < 6 || row.some(isNaN) || n < 1 || n > DEGREE || m < 0 || m > n) return false;
    rows.push(row.slice(0, 6));
  }
  if (rows.length !== DEGREE * (DEGREE + 3) / 2) return false;
  coefficients = rows;
  epoch = newEpoch;
  return true;
}

function zeros() {   // a square of them: [n][m]
  var table = [];
  for (var n = 0; n <= DEGREE; n++) {
    table.push([]);
    for (var m = 0; m <= DEGREE; m++) table[n].push(0);
  }
  return table;
}

// Schmidt semi-normalised associated Legendre functions of the latitude, and their derivatives.
function legendre(sine, cosine) {
  var P = zeros(), dP = zeros();
  P[0][0] = 1;
  for (var n = 1; n <= DEGREE; n++) {
    for (var m = 0; m < n; m++) {
      var root = Math.sqrt(n * n - m * m), one = (2 * n - 1) / root;
      var two = n >= 2 && m < n - 1 ? Math.sqrt((n - 1) * (n - 1) - m * m) / root : 0;
      P[n][m] = one * sine * P[n - 1][m] - (two ? two * P[n - 2][m] : 0);
      dP[n][m] = one * (sine * dP[n - 1][m] - cosine * P[n - 1][m]) - (two ? two * dP[n - 2][m] : 0);
    }
    var diagonal = n === 1 ? 1 : Math.sqrt((2 * n - 1) / (2 * n));
    P[n][n] = diagonal * cosine * P[n - 1][n - 1];
    dP[n][n] = diagonal * (cosine * dP[n - 1][n - 1] + sine * P[n - 1][n - 1]);
  }
  return { P: P, dP: dP };
}

// Degrees that magnetic north is east of true north. year has decimals.
function declination(latitude, longitude, year) {
  // Past its five years a model keeps its last values. It's then off by well under a degree for a few years, where
  // carrying the yearly change on would drift away.
  var age = Math.max(0, Math.min(VALID_YEARS, year - epoch));
  var phi = latitude * Math.PI / 180, lambda = longitude * Math.PI / 180;
  // from latitude on the ellipsoid (WGS 84) to latitude seen from the centre of the Earth
  var EQUATOR_KM = 6378.137, FLATTENING = 1 / 298.257223563, MODEL_RADIUS_KM = 6371.2;
  var eccentricity2 = FLATTENING * (2 - FLATTENING);
  var curve = EQUATOR_KM / Math.sqrt(1 - eccentricity2 * Math.sin(phi) * Math.sin(phi));
  var outward = curve * Math.cos(phi), upward = curve * (1 - eccentricity2) * Math.sin(phi);
  var radius = Math.sqrt(outward * outward + upward * upward), centralPhi = Math.asin(upward / radius);
  var cosine = Math.cos(centralPhi), functions = legendre(Math.sin(centralPhi), cosine);
  var X = 0, Y = 0, Z = 0;   // the field to the north, the east and down
  coefficients.forEach(function (row) {
    var n = row[0], m = row[1], g = row[2] + age * row[4], h = row[3] + age * row[5];
    var scale = Math.pow(MODEL_RADIUS_KM / radius, n + 2), cosM = Math.cos(m * lambda), sinM = Math.sin(m * lambda);
    var sum = scale * (g * cosM + h * sinM);
    X += sum * functions.dP[n][m];
    Y += scale * m * (g * sinM - h * cosM) * functions.P[n][m] / (cosine || 1e-9);
    Z -= (n + 1) * sum * functions.P[n][m];
  });
  var tilt = centralPhi - phi, north = X * Math.cos(tilt) - Z * Math.sin(tilt);   // back to the ellipsoid
  return Math.atan2(Y, north) * 180 / Math.PI;
}

module.exports = { declination: declination, setModel: setModel, modelEpoch: function () { return epoch; } };
