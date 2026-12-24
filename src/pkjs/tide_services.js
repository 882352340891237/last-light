// Official tide predictions. They include what a river mouth or a harbour does to the tide, which the ocean model
// misses, so where a country's service covers you it goes first. All of these are free and need no key:
//   linz   New Zealand, Land Information NZ (CC BY 4.0)
//   noaa   the US and its islands, NOAA CO-OPS (public domain)
//   chs    Canada, Fisheries and Oceans (Open Government Licence)
//   ie     Ireland, Marine Institute (CC BY 4.0)
//   no     Norway, Kartverket (CC BY 4.0)
// Privacy: a service is only asked about one of its own stations. Norway's wants a place, and gets the same 1 km cell
// as Open-Meteo.
var coast = require('./coast');
var geo = require('./geo');
var getText = require('./web').getText;
var timeZones = require('./time_zones');

var LONGEST_KM = 25;   // to a station
var NO_PREDICTIONS = 'no predictions';

// ---- Choosing one

// Roughly where each service has stations.
var AREAS = [
  { service: 'linz', covers: function (latitude, longitude) {
    var isScottBase = latitude < -70 && longitude > 160 && longitude < 172;
    return isScottBase || (latitude < -28 && latitude > -53 && (longitude > 165 || longitude < -175));
  } },
  { service: 'noaa', covers: function (latitude, longitude) { return longitude < -50 || longitude > 130; } },
  { service: 'chs', covers: function (latitude, longitude) { return latitude > 40 && longitude < -50 && longitude > -145; } },
  { service: 'ie', covers: function (latitude, longitude) {
    return latitude > 51 && latitude < 55.6 && longitude > -11 && longitude < -5.3;
  } }
];

function isInNorway(latitude, longitude) {   // the service itself says when a place is off its coast
  return latitude > 57.8 && latitude < 71.5 && longitude > 4 && longitude < 31.5;
}

function closestInLine(latitude, longitude) {
  var best = null;
  AREAS.forEach(function (area) {
    var found = area.covers(latitude, longitude) ? coast.nearestStation(area.service, latitude, longitude) : null;
    if (found && found.km <= LONGEST_KM && (!best || found.km < best.km)) best = found;
  });
  return best;
}

// {service, id, latitude, longitude}, or null.
//
// Normally the station on the same water as your closest shore. One in a straight line only wins when it's clearly nearer
// than that shore: up a river past where the coastline data stops, or on a small island that it leaves out.
function choose(latitude, longitude) {
  var MARGIN_KM = 3;
  var shore = coast.closestShore(latitude, longitude);
  var byWater = coast.stationByWater(shore), inLine = closestInLine(latitude, longitude);
  if (inLine && (!shore || inLine.km < shore.km - (byWater ? MARGIN_KM : 0))) return inLine;
  if (byWater) return byWater;
  if (!isInNorway(latitude, longitude)) return null;
  var cell = geo.snapToGrid(latitude, longitude);
  return { service: 'no', id: 'no', latitude: cell[0], longitude: cell[1] };
}

// ---- Asking it
// Each calls done(turns) or failed(reason), with turns as in tide_model.js. from and to are Dates.

function isoSeconds(date) { return date.toISOString().slice(0, 19) + 'Z'; }
function isoMinutes(date) { return date.toISOString().slice(0, 16); }
function seconds(text) { return Date.parse(text) / 1000; }

// For services that only give times and levels: a high is higher than its neighbours.
function markHighs(turns) {
  turns.sort(function (a, b) { return a.t - b.t; });
  turns.forEach(function (turn, i) {
    var neighbours = [turns[i - 1], turns[i + 1]].filter(function (other) { return other; });
    var sum = neighbours.reduce(function (total, other) { return total + other.level; }, 0);
    turn.hi = neighbours.length > 0 && turn.level > sum / neighbours.length;
  });
  return turns;
}

function fetchNoaa(station, from, to, done, failed) {
  var url = 'https://api.tidesandcurrents.noaa.gov/api/prod/datagetter?product=predictions&application=LastLight' +
    '&begin_date=' + from.toISOString().slice(0, 10).replace(/-/g, '') + '&range=' + Math.round((to - from) / 3600000) +
    '&datum=MLLW&station=' + encodeURIComponent(station.id) + '&time_zone=gmt&units=metric&interval=hilo&format=json';
  getText(url, function (text) {
    var predictions = JSON.parse(text).predictions || [];
    done(predictions.map(function (tide) {
      return { t: seconds(tide.t.replace(' ', 'T') + ':00Z'), level: parseFloat(tide.v), hi: tide.type === 'H' };
    }));
  }, failed);
}

function fetchCanada(station, from, to, done, failed) {
  var url = 'https://api-iwls.dfo-mpo.gc.ca/api/v1/stations/' + encodeURIComponent(station.id) +
    '/data?time-series-code=wlp-hilo&from=' + isoSeconds(from) + '&to=' + isoSeconds(to);
  getText(url, function (text) {
    var predictions = JSON.parse(text);
    if (!Array.isArray(predictions)) predictions = [];
    done(markHighs(predictions.map(function (tide) { return { t: seconds(tide.eventDate), level: tide.value }; })));
  }, failed);
}

function fetchIreland(station, from, to, done, failed) {
  var url = 'https://erddap.marine.ie/erddap/tabledap/IMI_TidePrediction_HighLow.json?time,tide_time_category,Water_Level_ODMalin' +
    '&stationID=' + encodeURIComponent('"' + station.id + '"') + '&time' + encodeURIComponent('>=' + isoSeconds(from)) +
    '&time' + encodeURIComponent('<=' + isoSeconds(to));
  getText(url, function (text) {
    done((JSON.parse(text).table.rows || []).map(function (row) {
      return { t: seconds(row[0]), level: row[2], hi: row[1] === 'HIGH' };
    }));
  }, failed);
}

function fetchNorway(place, from, to, done, failed) {
  var url = 'https://vannstand.kartverket.no/tideapi.php?tide_request=locationdata&lat=' + place.latitude.toFixed(3) +
    '&lon=' + place.longitude.toFixed(3) + '&fromtime=' + isoMinutes(from) + '&totime=' + isoMinutes(to) +
    '&datatype=tab&refcode=cd&lang=en&interval=60&dst=0&tzone=0';
  getText(url, function (text) {   // XML
    var turns = [], pattern = /<waterlevel\s+value="([-\d.]+)"\s+time="([^"]+)"\s+flag="(high|low)"/g, match;
    while ((match = pattern.exec(text))) {
      turns.push({ t: seconds(match[2]), level: parseFloat(match[1]) / 100, hi: match[3] === 'high' });
    }
    var where = /<location[^>]*latitude="([-\d.]+)"[^>]*longitude="([-\d.]+)"/.exec(text);   // the water it's for
    if (where) {
      place.latitude = parseFloat(where[1]);
      place.longitude = parseFloat(where[2]);
    }
    done(turns);
  }, failed);
}

// LINZ has a file for each port and year. A line is day, weekday, month, year, then a time and a level for each tide,
// in the port's local time.
function parseLinz(text, zone) {
  var MINUTE_MS = 60 * 1000, SUMMER_OFFSET = 13 * 60, turns = [];
  function toUtcMs(localMs) {
    var offset = timeZones.zoneInfo(zone, localMs - SUMMER_OFFSET * MINUTE_MS).off;   // right to the hour, except on
    offset = timeZones.zoneInfo(zone, localMs - offset * MINUTE_MS).off;              // the night the clocks change
    return localMs - offset * MINUTE_MS;
  }
  text.replace(/^\uFEFF/, '').split(/\r?\n/).forEach(function (line) {
    var fields = line.split(',');
    if (fields.length < 6 || !/^\d+$/.test(fields[0]) || !/^\d{4}$/.test(fields[3])) return;   // a heading
    for (var i = 4; i + 1 < fields.length; i += 2) {
      var time = /^(\d\d):(\d\d)$/.exec(fields[i]);
      if (!time || fields[i + 1] === '') continue;
      var localMs = Date.UTC(+fields[3], +fields[2] - 1, +fields[0], +time[1], +time[2]);
      turns.push({ t: toUtcMs(localMs) / 1000, level: parseFloat(fields[i + 1]) });
    }
  });
  return turns;
}

function fetchLinz(station, from, to, done, failed) {
  var isChatham = station.longitude < 0 && station.latitude < -40, zone = isChatham ? 'CHT' : 'AKL';
  var years = [from.getUTCFullYear()], turns = [], waiting, problem = null;
  if (to.getUTCFullYear() !== years[0]) years.push(to.getUTCFullYear());
  waiting = years.length;
  function finishOne() {   // one year will do: the next one may not be out yet
    if (--waiting) return;
    if (problem && turns.length < 2) failed(problem);
    else done(markHighs(turns));
  }
  years.forEach(function (year) {
    var file = encodeURIComponent(station.id + ' ' + year + '.csv');
    getText('https://static.charts.linz.govt.nz/tide-tables/maj-ports/csv/' + file, function (text) {
      turns = turns.concat(parseLinz(text, zone).filter(function (turn) {
        return turn.t >= from / 1000 && turn.t <= to / 1000;
      }));
      finishOne();
    }, function (reason) {
      problem = reason;
      finishOne();
    });
  });
}

var FETCH = { noaa: fetchNoaa, chs: fetchCanada, ie: fetchIreland, no: fetchNorway, linz: fetchLinz };

// Calls done(turns, [latitude, longitude] of the station).
function fetchTides(station, from, to, done, failed) {
  FETCH[station.service](station, from, to, function (turns) {
    turns = turns.filter(function (turn) { return isFinite(turn.t) && isFinite(turn.level); });
    if (turns.length < 2) failed(NO_PREDICTIONS);
    else done(turns, [station.latitude, station.longitude]);
  }, failed);
}

module.exports = { choose: choose, fetch: fetchTides };
