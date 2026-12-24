// Public holidays where you are.
//
// The country, and the region where holidays differ, comes from a grid in the app (holplaces.js), so your place isn't
// sent anywhere for it. The holidays come from holidays/holidays.json in the public repository. Everyone downloads that
// same file about once a month, so the request says nothing about you either.
var store = require('./store');
var places = require('./holplaces');
var getText = require('./web').getText;
var watch = require('./watch');

var URL = 'https://raw.githubusercontent.com/882352340891237/last-light/main/holidays/holidays.json';
var LIST_KEY = 'hol-list', TIME_KEY = 'hol-time';   // the file's text, and when it came
var SENT_KEY = 'hol-sent';   // the day and what the watch got then
var DAY_MS = 24 * 3600 * 1000;
var KEEP_MS = 30 * DAY_MS;
var MOST_HOLIDAYS = 20;   // MAX_HOLIDAYS in holidays.c
var LETTERS = 8;   // of a name
var FROM_TYPED = '1', NONE = '2';   // HOL_MODE

// ---- Where: a code like "GB-SCT" or "CL"

// The cells of some rows of the grid, which is stored as lengths and codes. All of it would be 26 million cells, so only
// the rows that are needed are kept.
function gridRows(top, bottom, width) {
  var bytes = atob(places.cells), at = 0, cell = 0, from = top * width, to = (bottom + 1) * width;
  var cells = new Uint16Array(to - from);
  function next() {   // a number in LEB128: 7 bits in each byte, the lowest first
    var number = 0, scale = 1, byte;
    do {
      byte = bytes.charCodeAt(at++);
      number += (byte & 127) * scale;
      scale *= 128;
    } while (byte & 128);
    return number;
  }
  while (cell < to && at < bytes.length) {
    var length = next(), code = next();
    for (var i = Math.max(cell, from); i < Math.min(cell + length, to); i++) cells[i - from] = code;
    cell += length;
  }
  return cells;
}

// '' far out at sea. Near a coast the grid can leave a place blank, and then the closest land counts.
function placeOf(latitude, longitude) {
  var REACH = 10;   // cells: half a degree
  var perDegree = places.cellsPerDegree, width = 360 * perDegree, height = 180 * perDegree;
  var row = Math.min(height - 1, Math.max(0, Math.floor((90 - latitude) * perDegree)));
  var column = Math.floor((longitude + 180) * perDegree);
  var top = Math.max(0, row - REACH), bottom = Math.min(height - 1, row + REACH);
  var cells = gridRows(top, bottom, width), narrowing = Math.cos(latitude * Math.PI / 180);
  function codeAt(y, x) { return cells[(y - top) * width + (x % width + width) % width]; }
  var best = codeAt(row, column), bestDistance = Infinity;
  if (best) return places.codes[best];
  for (var y = top; y <= bottom; y++) {
    for (var x = column - REACH; x <= column + REACH; x++) {
      var down = y - row, across = (x - column) * narrowing, distance = down * down + across * across, code = codeAt(y, x);
      if (!code || distance >= bestDistance || distance > REACH * REACH) continue;
      best = code;
      bestDistance = distance;
    }
  }
  return places.codes[best];
}

function typedPlace(text) {
  var place = String(text || '').trim().toUpperCase();
  return /^[A-Z]{2}(-[A-Z0-9]{1,3})?$/.test(place) ? place : null;
}

// ---- The list: {v: 1, y1: its last year, c: {country: {n: holidays, r: {region: {add, del}}}}}, each holiday as
// "yyyymmdd NAME". tools/gen_holidays.js makes it.

function isList(list) {
  return !!(list && list.v === 1 && list.c && typeof list.c === 'object' && list.c.GB && Array.isArray(list.c.GB.n));
}

function withList(done) {   // the newest there is, or null
  var saved = store.read(LIST_KEY), age = Date.now() - (+localStorage.getItem(TIME_KEY) || 0);
  if (!isList(saved)) saved = null;
  // In the list's last year a new one is due, so that's looked for each day.
  if (saved && age < (saved.y1 > new Date().getFullYear() ? KEEP_MS : DAY_MS)) {
    done(saved);
    return;
  }
  getText(URL, function (text) {
    var list = null;
    try { list = JSON.parse(text); } catch (error) { store.log('holidays: ' + error); }
    if (!isList(list)) {
      done(saved);
      return;
    }
    try {
      localStorage.setItem(LIST_KEY, text);
      localStorage.setItem(TIME_KEY, String(Date.now()));
    } catch (error) { store.log('holidays: ' + error); }   // full: it's fetched again next time
    done(list);
  }, function () { done(saved); });
}

function holidaysIn(list, place) {   // [{date: yyyymmdd, name}] in order, or null for a country that isn't in the list
  var parts = place.split('-'), country = list.c[parts[0]], removed = {};
  if (!country) return null;
  // "CC-RR-PART" is a part of a region with its own holidays. Without an entry, the region's or the country's apply.
  var regions = country.r || {}, region = regions[parts.slice(1).join('-')] || regions[parts[1]] || {};
  (region.del || []).forEach(function (date) { removed[date] = true; });
  return country.n.concat(region.add || []).filter(function (entry) { return !removed[entry.slice(0, 8)]; })
    .map(function (entry) { return { date: +entry.slice(0, 8), name: entry.slice(9) }; })
    .sort(function (a, b) { return a.date - b.date; });
}

// ---- What the watch gets: the first and last date that the list covers, how many, then each as year - 2000, month, day
// and 8 letters. A first date of 0 means no list, and the watch then marks its four built-in days.

function dateNumber(date) { return date.getFullYear() * 10000 + (date.getMonth() + 1) * 100 + date.getDate(); }

function header(from, until, count) { return watch.int32Bytes(from).concat(watch.int32Bytes(until), count); }

function toMessage(holidays, lastYear) {
  var now = new Date(), from = dateNumber(new Date(now.getFullYear(), now.getMonth() - 1, 1));   // last month still shows
  var ahead = holidays.filter(function (holiday) { return holiday.date >= from; });
  // With more than fit, the list is complete up to the day before the first one that's left out.
  var until = ahead.length > MOST_HOLIDAYS ? ahead[MOST_HOLIDAYS].date - 1 : lastYear * 10000 + 1231;
  ahead = ahead.slice(0, MOST_HOLIDAYS);
  return ahead.reduce(function (bytes, holiday) {
    bytes.push(Math.floor(holiday.date / 10000) - 2000, Math.floor(holiday.date / 100) % 100, holiday.date % 100);
    for (var i = 0; i < LETTERS; i++) bytes.push(i < holiday.name.length ? holiday.name.charCodeAt(i) & 127 : 32);
    return bytes;
  }, header(from, until, ahead.length));
}

var NO_LIST = header(0, 0, 0);
var NO_HOLIDAYS = header(1, 0xffffffff, 0);   // a list that covers every date and has none

function update(latitude, longitude, mode, typed) {
  var place = (String(mode) === FROM_TYPED && typedPlace(typed)) || placeOf(latitude, longitude);
  withList(function (list) {
    var holidays = list && holidaysIn(list, place);
    var message = String(mode) === NONE ? NO_HOLIDAYS : holidays ? toMessage(holidays, list.y1) : NO_LIST;
    var sent = dateNumber(new Date()) + JSON.stringify(message);   // with the day: the watch may have lost it since
    if (localStorage.getItem(SENT_KEY) === sent) return;
    watch.send({ HOLS: message }, function (hasArrived) { if (hasArrived) localStorage.setItem(SENT_KEY, sent); });
  });
}

module.exports = { update: update };
