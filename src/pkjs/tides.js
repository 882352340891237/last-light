// The tides: which source to ask, a copy on the phone, and what the watch gets.
var store = require('./store');
var coast = require('./coast');
var geo = require('./geo');
var model = require('./tide_model');
var services = require('./tide_services');
var watch = require('./watch');
var log = store.log;

var KEY = 'tides';   // {lat, lon: where you were, fetched: when, list: tides, sea: [lat, lon] they are for, src}
var MOVE_KM = 10;   // tides belong to somewhere else after this
var REFETCH_MS = 24 * 3600 * 1000;
var MOST_TIDES = 28;   // MAX_TIDES in phone_data.h
var STALE_ELSEWHERE = 1, STALE_NO_SEA = 2;

function cached() {
  var cache = store.read(KEY);
  var isGood = cache && Array.isArray(cache.list) && isFinite(cache.lat) && isFinite(cache.lon) && isFinite(cache.fetched);
  return isGood ? cache : null;
}

// Which way the water is from here, and how far. To the closest shore, or without coastline data to the place the tides
// are for. It follows you between downloads.
function wayToWater(cache, latitude, longitude) {
  var ARROW_FROM_KM = 1;
  var way = { TIDE_BRG: -1, TIDE_KM10: -1 }, shore = coast.closestShore(latitude, longitude);
  var water = shore ? [shore.lat, shore.lon] : cache.sea;
  if (water) {
    var km = geo.distanceKm(latitude, longitude, water[0], water[1]);
    way.TIDE_KM10 = Math.round(km * 10);
    if (km >= ARROW_FROM_KM) way.TIDE_BRG = geo.bearing(latitude, longitude, water[0], water[1]);
  }
  return way;
}

function sendTides(cache, latitude, longitude) {
  if (!cache.list.length) {
    watch.send({ TIDE_STALE: STALE_NO_SEA });
    return;
  }
  var now = Date.now() / 1000, first = 0;   // from the last one before now, for the start of the curve
  cache.list.forEach(function (tide, i) { if (tide.t <= now) first = i; });
  var message = { TIDE_TIMES: [], TIDE_KINDS: 0, TIDE_CM: [] };
  cache.list.slice(first, first + MOST_TIDES).forEach(function (tide, i) {
    message.TIDE_TIMES = message.TIDE_TIMES.concat(watch.int32Bytes(tide.t));
    message.TIDE_CM = message.TIDE_CM.concat(watch.int16Bytes(watch.toInt16(tide.level, 100)));
    if (tide.hi) message.TIDE_KINDS |= 1 << i;
  });
  var way = wayToWater(cache, latitude, longitude);
  message.TIDE_BRG = way.TIDE_BRG;
  message.TIDE_KM10 = way.TIDE_KM10;
  watch.send(message);
}

// An official service if one covers this place, and the ocean model if none does or it doesn't answer.
function fetchTides(latitude, longitude, failed) {
  function keep(source) {
    return function (list, sea) {
      var cache = { lat: latitude, lon: longitude, fetched: Date.now(), list: list, sea: sea, src: source };
      store.write(KEY, cache);
      log('tides: ' + list.length + ' turning points from ' + source);
      sendTides(cache, latitude, longitude);
    };
  }
  function useModel() { model.fetch(latitude, longitude, keep('Open-Meteo'), failed); }
  // By the rounded place, because which station is asked for also says something about where you are.
  var station = null, DAY_MS = 24 * 3600 * 1000, cell = geo.snapToGrid(latitude, longitude);
  try { station = services.choose(cell[0], cell[1]); } catch (error) { log('tide station lookup ' + error); }
  if (!station) {
    useModel();
    return;
  }
  var from = new Date(Date.now() - DAY_MS), to = new Date(Date.now() + 8 * DAY_MS);
  services.fetch(station, from, to, keep(station.service + ':' + station.id), function (reason) {
    log('tides: ' + station.service + ' failed (' + reason + '), using Open-Meteo');
    useModel();
  });
}

function update(latitude, longitude) {
  var cache = cached();
  var hasMoved = !cache || geo.distanceKm(cache.lat, cache.lon, latitude, longitude) > MOVE_KM;
  var isOld = !cache || Date.now() - cache.fetched > REFETCH_MS || !cache.src;   // no src: from before the official services
  if (!hasMoved && !isOld) {
    sendTides(cache, latitude, longitude);
    return;
  }
  fetchTides(latitude, longitude, function () {
    if (cache && !hasMoved) sendTides(cache, latitude, longitude);
    else if (cache) watch.send({ TIDE_STALE: STALE_ELSEWHERE });
  });
}

module.exports = {
  update: update,
  sea: function () { var cache = store.read(KEY); return (cache && cache.sea) || null; },
  isInland: function () { var cache = store.read(KEY); return !!(cache && cache.list && !cache.list.length); }
};
