// What the weather plugin doesn't have, each hour from Open-Meteo: sea temperature and waves (at the water that the tides
// are for), air pressure and how it changed in 3 hours, humidity and dew point, when rain starts or stops in the next six
// hours, and air quality. The requests hold the 1 km cell from geo.snapToGrid() and nothing else about you.
var store = require('./store');
var geo = require('./geo');
var tides = require('./tides');
var watch = require('./watch');
var getText = require('./web').getText;

var KEY = 'extras';   // {lat, lon, parts: {air, sea, aqi}}, each with at: when it was fetched
var FRESH_MS = 50 * 60 * 1000;
var KEEP_MS = 2 * 3600 * 1000;   // when its address doesn't answer
var SAME_PLACE_KM = 2;
var SEA_REACH_KM = 40;
var RAIN_UNKNOWN = [-1, 0];

function isKnown(value) { return value !== null && isFinite(value); }

// [start, end] in seconds from the rain in each quarter of an hour. 0 is for not in the next six hours.
function rainTimes(forecast) {
  if (!forecast || !forecast.time || !forecast.precipitation) return RAIN_UNKNOWN;
  var LEAST_MM = 0.1, QUARTER = 900, now = Date.now() / 1000, start = 0;
  for (var i = 0; i < forecast.time.length; i++) {
    var time = forecast.time[i], millimetres = forecast.precipitation[i];
    if (time + QUARTER <= now || millimetres === null) continue;
    var isWet = millimetres >= LEAST_MM;
    if (!start && isWet) start = Math.max(time, Math.round(now));
    else if (start && !isWet) return [start, time];
  }
  return [start, 0];
}

function readAir(answer) {
  var current = answer.current || {}, pressures = answer.hourly && answer.hourly.pressure_msl;
  var air = { press: current.pressure_msl, hum: current.relative_humidity_2m, dew: current.dew_point_2m,
    rain: rainTimes(answer.minutely_15) };
  if (pressures && pressures.length && isKnown(pressures[0]) && isKnown(air.press)) air.ptrend = air.press - pressures[0];
  return air;
}

function readSea(answer) {
  var current = answer.current || {};
  return { temp: current.sea_surface_temperature, wave: current.wave_height };
}

function readAirQuality(answer) { return { us: (answer.current || {}).us_aqi }; }

function sendParts(parts) {
  var air = parts.air || {}, sea = parts.sea || {}, airQuality = parts.aqi || {}, rain = air.rain || RAIN_UNKNOWN;
  watch.send({
    SEA_T10: watch.toInt16(sea.temp, 10),
    WAVE_CM: watch.toInt16(sea.wave, 100),
    PRESS10: watch.toInt16(air.press, 10),
    PTREND10: watch.toInt16(air.ptrend, 10),
    HUM: isKnown(air.hum) ? Math.round(air.hum) : -1,
    DEW10: watch.toInt16(air.dew, 10),
    AQI: isKnown(airQuality.us) ? Math.round(airQuality.us) : -1,
    RAIN_AT: rain[0],
    RAIN_END: rain[1]
  });
}

function requests(latitude, longitude) {
  var here = geo.snapToGrid(latitude, longitude), sea = tides.sea(), seaCell = here;
  if (sea && geo.distanceKm(latitude, longitude, sea[0], sea[1]) < SEA_REACH_KM) seaCell = geo.snapToGrid(sea[0], sea[1]);
  var list = [
    { name: 'air', read: readAir, url: 'https://api.open-meteo.com/v1/forecast?' + geo.query([here]) +
      '&current=pressure_msl,relative_humidity_2m,dew_point_2m&hourly=pressure_msl&past_hours=3&forecast_hours=1' +
      '&minutely_15=precipitation&forecast_minutely_15=24&timeformat=unixtime&timezone=GMT' },
    { name: 'sea', read: readSea, url: 'https://marine-api.open-meteo.com/v1/marine?' + geo.query([seaCell]) +
      '&current=sea_surface_temperature,wave_height&cell_selection=sea' },
    { name: 'aqi', read: readAirQuality, url: 'https://air-quality-api.open-meteo.com/v1/air-quality?' + geo.query([here]) +
      '&current=us_aqi' }
  ];
  return tides.isInland() ? list.filter(function (request) { return request.name !== 'sea'; }) : list;
}

function update(latitude, longitude) {
  var old = store.read(KEY), now = Date.now(), parts = {}, waiting = 1, hasAnswer = false;
  var isSamePlace = old && old.parts && geo.distanceKm(old.lat, old.lon, latitude, longitude) <= SAME_PLACE_KM;
  function finishOne() {
    if (--waiting) return;
    // With no connection at all, the watch keeps what it has and greys it out by itself when that gets old.
    if (!hasAnswer && isSamePlace && !Object.keys(parts).length) return;
    store.write(KEY, { lat: latitude, lon: longitude, parts: parts });
    sendParts(parts);
  }
  requests(latitude, longitude).forEach(function (request) {
    var before = isSamePlace ? old.parts[request.name] : null;
    if (before && now - before.at < FRESH_MS) {
      parts[request.name] = before;
      return;
    }
    waiting++;
    getText(request.url, function (text) {
      var part = request.read(JSON.parse(text));
      part.at = Date.now();
      parts[request.name] = part;
      hasAnswer = true;
      finishOne();
    }, function (reason) {
      store.log('extras, ' + request.name + ': ' + reason);
      if (before && now - before.at < KEEP_MS) parts[request.name] = before;
      finishOne();
    });
  });
  finishOne();   // for the 1 that waiting starts with, so that nothing is sent before every request is on its way
}

module.exports = { update: update };
