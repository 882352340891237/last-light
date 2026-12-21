// Second time zone: standard offset plus a daylight-saving rule for each city.
// The phone works out the offset now, the next change and the offset after it, and sends all three,
// so the watch switches on time even if the phone is out of reach that day.
// Rules as of 2026. Update this table if a country changes its rules.

// [label, id, standard offset in minutes, rule, short name for the watch, latitude, longitude]
var ZONES = [
  ['UTC', 'UTC', 0, '', 'UTC', 51.48, 0.0],
  ['Honolulu', 'HNL', -600, '', 'Honolulu', 21.31, -157.86],
  ['Anchorage', 'ANC', -540, 'US', 'Anchorage', 61.22, -149.9],
  ['Los Angeles, Vancouver', 'LAX', -480, 'US', 'Los Angeles', 34.05, -118.24],
  ['Denver', 'DEN', -420, 'US', 'Denver', 39.74, -104.99],
  ['Phoenix', 'PHX', -420, '', 'Phoenix', 33.45, -112.07],
  ['Chicago, Mexico City', 'CHI', -360, 'US', 'Chicago', 41.88, -87.63],
  ['Mexico City', 'MEX', -360, '', 'Mexico City', 19.43, -99.13],
  ['New York, Toronto', 'NYC', -300, 'US', 'New York', 40.71, -74.01],
  ['Halifax', 'HFX', -240, 'US', 'Halifax', 44.65, -63.57],
  ['Sao Paulo, Buenos Aires', 'SAO', -180, '', 'Sao Paulo', -23.55, -46.63],
  ['London, Dublin, Lisbon', 'LON', 0, 'EU', 'London', 51.51, -0.13],
  ['Paris, Berlin, Rome, Madrid', 'PAR', 60, 'EU', 'Paris', 48.86, 2.35],
  ['Johannesburg', 'JNB', 120, '', 'Joburg', -26.2, 28.05],
  ['Athens, Helsinki, Kyiv', 'ATH', 120, 'EU', 'Athens', 37.98, 23.73],
  ['Istanbul, Moscow', 'IST', 180, '', 'Istanbul', 41.01, 28.98],
  ['Dubai', 'DXB', 240, '', 'Dubai', 25.2, 55.27],
  ['Delhi, Mumbai', 'DEL', 330, '', 'Delhi', 28.61, 77.21],
  ['Bangkok, Jakarta', 'BKK', 420, '', 'Bangkok', 13.76, 100.5],
  ['Singapore, Perth, Beijing', 'SIN', 480, '', 'Singapore', 1.35, 103.82],
  ['Tokyo, Seoul', 'TYO', 540, '', 'Tokyo', 35.68, 139.69],
  ['Brisbane', 'BNE', 600, '', 'Brisbane', -27.47, 153.03],
  ['Adelaide', 'ADL', 570, 'AU', 'Adelaide', -34.93, 138.6],
  ['Sydney, Melbourne, Hobart', 'SYD', 600, 'AU', 'Sydney', -33.87, 151.21],
  ['Auckland, Wellington', 'AKL', 720, 'NZ', 'Auckland', -36.85, 174.76],
  ['Chatham Islands', 'CHT', 765, 'NZ', 'Chatham', -43.95, -176.56],
  ['Fiji', 'FJI', 720, '', 'Fiji', -18.14, 178.44],
  ['Tonga, Samoa', 'TBU', 780, '', 'Tonga', -21.14, -175.2]
];

function nthSunday(y, m, n) {            // n = 1..4, or -1 for the last Sunday; result is a UTC date at 00:00
  if (n > 0) {
    var d = new Date(Date.UTC(y, m, 1));
    return Date.UTC(y, m, 1 + (7 - d.getUTCDay()) % 7 + 7 * (n - 1));
  }
  var e = new Date(Date.UTC(y, m + 1, 0));
  return Date.UTC(y, m + 1, 0 - e.getUTCDay());
}
var H = 3600 * 1000;
// Each rule gives [DST start, DST end] in UTC ms for a year, for a zone with standard offset std (minutes).
var RULES = {
  // EU: last Sunday of March and October, 01:00 UTC
  EU: function (y) { return [nthSunday(y, 2, -1) + H, nthSunday(y, 9, -1) + H]; },
  // US and Canada: second Sunday of March 02:00 local standard, first Sunday of November 02:00 local daylight
  US: function (y, std) { return [nthSunday(y, 2, 2) + 2 * H - std * 60000, nthSunday(y, 10, 1) + 2 * H - (std + 60) * 60000]; },
  // South-east Australia: first Sunday of October 02:00 standard, first Sunday of April 03:00 daylight
  AU: function (y, std) { return [nthSunday(y, 9, 1) + 2 * H - std * 60000, nthSunday(y, 3, 1) + 3 * H - (std + 60) * 60000]; },
  // New Zealand: last Sunday of September 02:00 standard, first Sunday of April 03:00 daylight (Chatham same instants)
  NZ: function (y) { return [nthSunday(y, 8, -1) + 2 * H - 720 * 60000, nthSunday(y, 3, 1) + 3 * H - 780 * 60000]; }
};

// Returns {off, next, off2}: offset now (minutes), UTC seconds of the next change (0 = none), offset after it.
function zoneInfo(id, nowMs) {
  var z = null;
  for (var i = 0; i < ZONES.length; i++) if (ZONES[i][1] === id) z = ZONES[i];
  if (!z) z = ZONES[0];
  var std = z[2], rule = RULES[z[3]];
  if (!rule) return { off: std, next: 0, off2: std };
  var y = new Date(nowMs).getUTCFullYear(), ev = [];
  for (var yy = y - 1; yy <= y + 1; yy++) {
    var r = rule(yy, std);
    ev.push([r[0], std + 60], [r[1], std]);
  }
  ev.sort(function (a, b) { return a[0] - b[0]; });
  var off = std, k;
  for (k = 0; k < ev.length && ev[k][0] <= nowMs; k++) off = ev[k][1];
  if (k >= ev.length) return { off: off, next: 0, off2: off };
  return { off: off, next: Math.floor(ev[k][0] / 1000), off2: ev[k][1] };
}

function zone(id) {
  for (var i = 0; i < ZONES.length; i++) if (ZONES[i][1] === id) return { id: id, name: ZONES[i][4], lat: ZONES[i][5], lon: ZONES[i][6] };
  return null;
}

module.exports = {
  zoneInfo: zoneInfo,
  zone: zone,
  options: ZONES.map(function (z) { return { label: z[0], value: z[1] }; })
};
