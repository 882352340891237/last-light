// Second time zone: standard offset plus a daylight-saving rule for each city.
// The phone works out the offset now, the next change and the offset after it, and sends all three,
// so the watch switches on time even if the phone is out of reach that day.
// Rules as of 2026. Update this table if a country changes its rules.

// [label, id, standard offset in minutes, rule]
var ZONES = [
  ['UTC', 'UTC', 0, ''],
  ['Honolulu', 'HNL', -600, ''],
  ['Anchorage', 'ANC', -540, 'US'],
  ['Los Angeles, Vancouver', 'LAX', -480, 'US'],
  ['Denver', 'DEN', -420, 'US'],
  ['Phoenix', 'PHX', -420, ''],
  ['Chicago, Mexico City', 'CHI', -360, 'US'],
  ['Mexico City', 'MEX', -360, ''],
  ['New York, Toronto', 'NYC', -300, 'US'],
  ['Halifax', 'HFX', -240, 'US'],
  ['Sao Paulo, Buenos Aires', 'SAO', -180, ''],
  ['London, Dublin, Lisbon', 'LON', 0, 'EU'],
  ['Paris, Berlin, Rome, Madrid', 'PAR', 60, 'EU'],
  ['Johannesburg', 'JNB', 120, ''],
  ['Athens, Helsinki, Kyiv', 'ATH', 120, 'EU'],
  ['Istanbul, Moscow', 'IST', 180, ''],
  ['Dubai', 'DXB', 240, ''],
  ['Delhi, Mumbai', 'DEL', 330, ''],
  ['Bangkok, Jakarta', 'BKK', 420, ''],
  ['Singapore, Perth, Beijing', 'SIN', 480, ''],
  ['Tokyo, Seoul', 'TYO', 540, ''],
  ['Brisbane', 'BNE', 600, ''],
  ['Adelaide', 'ADL', 570, 'AU'],
  ['Sydney, Melbourne, Hobart', 'SYD', 600, 'AU'],
  ['Auckland, Wellington', 'AKL', 720, 'NZ'],
  ['Chatham Islands', 'CHT', 765, 'NZ'],
  ['Fiji', 'FJI', 720, ''],
  ['Tonga, Samoa', 'TBU', 780, '']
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

module.exports = {
  zoneInfo: zoneInfo,
  options: ZONES.map(function (z) { return { label: z[0], value: z[1] }; })
};
