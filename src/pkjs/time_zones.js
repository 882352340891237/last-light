// Cities for the second time and the world clocks: their offset from UTC and when their clocks change.
//
// The watch gets the offset now, the next change and the offset after it, so it switches on time even when the phone is
// out of reach that day. The rules are as of 2026: update them here when a country changes its own.

// [label, id, standard offset in minutes, rule, short name for the watch, latitude, longitude]
var ZONES = [
  ['UTC', 'UTC', 0, '', 'UTC', 51.48, 0.0],
  ['Honolulu', 'HNL', -600, '', 'Honolulu', 21.31, -157.86],
  ['Anchorage', 'ANC', -540, 'US', 'Anchorage', 61.22, -149.9],
  ['Los Angeles', 'LAX', -480, 'US', 'Los Angeles', 34.05, -118.24],
  ['Denver', 'DEN', -420, 'US', 'Denver', 39.74, -104.99],
  ['Phoenix', 'PHX', -420, '', 'Phoenix', 33.45, -112.07],
  ['Chicago', 'CHI', -360, 'US', 'Chicago', 41.88, -87.63],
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
  ['Tonga, Samoa', 'TBU', 780, '', 'Tonga', -21.14, -175.2],
  // the rest of the original Casio world-time cities (the AE-1200's 48 plus UTC)
  ['Pago Pago', 'PPG', -660, '', 'Pago Pago', -14.28, -170.7],
  ['Vancouver', 'YVR', -420, '', 'Vancouver', 49.28, -123.12],   // British Columbia stays on daylight time all year from Nov 2026
  ['Edmonton', 'YEA', -360, '', 'Edmonton', 53.55, -113.49],   // Alberta too
  ['Santiago', 'SCL', -240, 'CL', 'Santiago', -33.45, -70.67],
  ['Halifax (Casio YHZ)', 'YHZ', -240, 'US', 'Halifax', 44.65, -63.57],
  ["St. John's", 'YYT', -210, 'US', "St John's", 47.56, -52.71],
  ['Rio de Janeiro', 'RIO', -180, '', 'Rio', -22.91, -43.17],
  ['Fernando de Noronha', 'FEN', -120, '', 'Noronha', -3.85, -32.42],
  ['Praia', 'RAI', -60, '', 'Praia', 14.93, -23.51],
  ['Lisbon', 'LIS', 0, 'EU', 'Lisbon', 38.72, -9.14],
  ['Madrid', 'MAD', 60, 'EU', 'Madrid', 40.42, -3.7],
  ['Rome', 'ROM', 60, 'EU', 'Rome', 41.9, 12.5],
  ['Berlin', 'BER', 60, 'EU', 'Berlin', 52.52, 13.4],
  ['Stockholm', 'STO', 60, 'EU', 'Stockholm', 59.33, 18.07],
  ['Cairo', 'CAI', 120, 'EG', 'Cairo', 30.04, 31.24],
  ['Jerusalem', 'JRS', 120, 'IL', 'Jerusalem', 31.77, 35.21],
  ['Moscow', 'MOW', 180, '', 'Moscow', 55.76, 37.62],
  ['Jeddah', 'JED', 180, '', 'Jeddah', 21.49, 39.19],
  ['Tehran', 'THR', 210, '', 'Tehran', 35.69, 51.39],
  ['Kabul', 'KBL', 270, '', 'Kabul', 34.56, 69.21],
  ['Karachi', 'KHI', 300, '', 'Karachi', 24.86, 67.01],
  ['Kathmandu', 'KTM', 345, '', 'Kathmandu', 27.72, 85.32],
  ['Dhaka', 'DAC', 360, '', 'Dhaka', 23.81, 90.41],
  ['Yangon', 'RGN', 390, '', 'Yangon', 16.87, 96.2],
  ['Hong Kong', 'HKG', 480, '', 'Hong Kong', 22.32, 114.17],
  ['Beijing', 'BJS', 480, '', 'Beijing', 39.9, 116.41],
  ['Taipei', 'TPE', 480, '', 'Taipei', 25.03, 121.57],
  ['Seoul', 'SEL', 540, '', 'Seoul', 37.57, 126.98],
  ['Guam', 'GUM', 600, '', 'Guam', 13.44, 144.79],
  ['Noumea', 'NOU', 660, '', 'Noumea', -22.27, 166.46],
  ['Wellington', 'WLG', 720, 'NZ', 'Wellington', -41.29, 174.78]
];
// The Casio list in its own order, west to east, using the ids above.
var CASIO = ['PPG', 'HNL', 'ANC', 'YVR', 'LAX', 'YEA', 'DEN', 'MEX', 'CHI', 'NYC', 'SCL', 'YHZ', 'YYT', 'RIO', 'FEN', 'RAI', 'UTC',
  'LIS', 'LON', 'MAD', 'PAR', 'ROM', 'BER', 'STO', 'ATH', 'CAI', 'JRS', 'MOW', 'JED', 'THR', 'DXB', 'KBL', 'KHI', 'DEL',
  'KTM', 'DAC', 'RGN', 'BKK', 'SIN', 'HKG', 'BJS', 'TPE', 'SEL', 'TYO', 'ADL', 'GUM', 'SYD', 'NOU', 'WLG'];

var HOUR = 3600 * 1000, DAY = 24 * HOUR, MINUTE = 60 * 1000;

// ---- When clocks change
// Months count from 0 and weekdays from Sunday = 0. The results are the start of that day in UTC, in ms.

function firstWeekday(year, month, weekday, fromDay) {   // the first one on or after a day of the month
  var from = Date.UTC(year, month, fromDay);
  return from + (weekday - new Date(from).getUTCDay() + 7) % 7 * DAY;
}

function lastWeekday(year, month, weekday) {
  var monthEnd = Date.UTC(year, month + 1, 0);
  return monthEnd - (new Date(monthEnd).getUTCDay() - weekday + 7) % 7 * DAY;
}

var MARCH = 2, APRIL = 3, SEPTEMBER = 8, OCTOBER = 9, NOVEMBER = 10;
var SUNDAY = 0, THURSDAY = 4, FRIDAY = 5;

// Each gives [start, end] of summer time in a year. standard is the zone's offset in minutes for the rest of the year;
// a time "in summer time" is an hour more ahead than that.
var RULES = {
  // the last Sundays of March and October, 01:00 UTC everywhere
  EU: function (year) { return [lastWeekday(year, MARCH, SUNDAY) + HOUR, lastWeekday(year, OCTOBER, SUNDAY) + HOUR]; },
  // US and Canada: 02:00 local on the second Sunday of March and the first of November
  US: function (year, standard) {
    return [firstWeekday(year, MARCH, SUNDAY, 8) + 2 * HOUR - standard * MINUTE,
      firstWeekday(year, NOVEMBER, SUNDAY, 1) + 2 * HOUR - (standard + 60) * MINUTE];
  },
  // South-east Australia: 02:00 on the first Sunday of October, 03:00 on the first of April
  AU: function (year, standard) {
    return [firstWeekday(year, OCTOBER, SUNDAY, 1) + 2 * HOUR - standard * MINUTE,
      firstWeekday(year, APRIL, SUNDAY, 1) + 3 * HOUR - (standard + 60) * MINUTE];
  },
  // New Zealand: 02:00 on the last Sunday of September, 03:00 on the first of April. Chatham changes at the same moment.
  NZ: function (year) {
    return [lastWeekday(year, SEPTEMBER, SUNDAY) + 2 * HOUR - 720 * MINUTE,
      firstWeekday(year, APRIL, SUNDAY, 1) + 3 * HOUR - 780 * MINUTE];
  },
  // Chile: the Sundays from the 2nd to the 8th of September, 04:00 UTC, and of April, 03:00 UTC
  CL: function (year) {
    return [firstWeekday(year, SEPTEMBER, SUNDAY, 2) + 4 * HOUR, firstWeekday(year, APRIL, SUNDAY, 2) + 3 * HOUR];
  },
  // Egypt (since 2023): from the start of the last Friday of April to the end of the last Thursday of October
  EG: function (year) { return [lastWeekday(year, APRIL, FRIDAY) - 2 * HOUR, lastWeekday(year, OCTOBER, THURSDAY) + 24 * HOUR - 3 * HOUR]; },
  // Israel: 02:00 local on the Friday before the last Sunday of March and on the last Sunday of October
  IL: function (year) { return [lastWeekday(year, MARCH, SUNDAY) - 2 * DAY, lastWeekday(year, OCTOBER, SUNDAY) + 2 * HOUR - 3 * HOUR]; }
};

// ---- Looking up

function row(id) {
  for (var i = 0; i < ZONES.length; i++) if (ZONES[i][1] === id) return ZONES[i];
  return null;
}

// {off: minutes ahead of UTC now, next: when that changes (UTC seconds, 0 for never), off2: the offset after that}.
// An id that isn't in the table counts as UTC.
function zoneInfo(id, nowMs) {
  var found = row(id) || ZONES[0], standard = found[2], rule = RULES[found[3]];
  if (!rule) return { off: standard, next: 0, off2: standard };
  var year = new Date(nowMs).getUTCFullYear(), changes = [];
  [year - 1, year, year + 1].forEach(function (each) {   // south of the equator, summer runs over the new year
    var summer = rule(each, standard);
    changes.push({ at: summer[0], offset: standard + 60 }, { at: summer[1], offset: standard });
  });
  changes.sort(function (a, b) { return a.at - b.at; });
  var next = 0;
  while (changes[next].at <= nowMs) next++;
  return { off: changes[next - 1].offset, next: Math.floor(changes[next].at / 1000), off2: changes[next].offset };
}

function zone(id) {
  var found = row(id);
  return found && { id: id, name: found[4], lat: found[5], lon: found[6] };
}

module.exports = {
  zoneInfo: zoneInfo,
  zone: zone,
  casio: CASIO,
  options: ZONES.map(function (each) { return { label: each[0], value: each[1] }; })
};
