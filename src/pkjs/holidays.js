// Public holidays for where the watch is. The place (country, and region where holidays differ) comes from
// holplaces.js, a 0.05 degree grid made from Natural Earth borders, so the location isn't sent anywhere for
// this. The holidays come from holidays/holidays.json in the public repo (made by tools/gen_holidays.js from
// date-holidays). Everyone downloads the same whole file, about once a month, so the request says nothing
// about where you are. The watch gets only the next few dates, and keeps them while the phone is away.
var getText = require('./web').getText;
var send = require('./watch').send;
var places = require('./holplaces');
var URL = 'https://raw.githubusercontent.com/882352340891237/last-light/main/holidays/holidays.json';
var MAX = 20;
var REACH = 10;   // cells (half a degree) to look around a coast or a spot the grid leaves blank

// The code indexes of the rows from `top` to `bottom`, decoded from the run-length cells. The whole grid
// would be 26 million cells, so only the few rows around the watch are kept.
function rowsAround(top, bottom, width) {
  var raw = atob(places.cells), out = new Uint16Array((bottom - top + 1) * width);
  var from = top * width, to = (bottom + 1) * width, cell = 0, i = 0;
  function varint() { var n = 0, shift = 0, b; do { b = raw.charCodeAt(i++); n += (b & 127) * Math.pow(2, shift); shift += 7; } while (b & 128); return n; }
  while (cell < to && i < raw.length) {
    var run = varint(), code = varint(), a = Math.max(cell, from), b = Math.min(cell + run, to);
    for (var k = a; k < b; k++) out[k - from] = code;
    cell += run;
  }
  return out;
}
// "GB-SCT", "CL", or "" far out at sea: the cell the watch is in, or else the nearest land within half a degree
function placeOf(lat, lon) {
  var per = places.cellsPerDegree, width = 360 * per, height = 180 * per;
  var row = Math.min(height - 1, Math.max(0, Math.floor((90 - lat) * per))), col = Math.floor((lon + 180) * per);
  var top = Math.max(0, row - REACH), bottom = Math.min(height - 1, row + REACH);
  var cells = rowsAround(top, bottom, width), east = Math.cos(lat * Math.PI / 180), best = 0, bestDist = Infinity;
  function at(r, c) { return cells[(r - top) * width + ((c % width) + width) % width]; }
  if (at(row, col)) return places.codes[at(row, col)];
  for (var r = top; r <= bottom; r++) for (var c = col - REACH; c <= col + REACH; c++) {
    var dr = r - row, dc = (c - col) * east, dist = dr * dr + dc * dc, v = at(r, c);
    if (v && dist < bestDist && dist <= REACH * REACH) { best = v; bestDist = dist; }
  }
  return places.codes[best];
}
function valid(d) { return d && d.v === 1 && d.c && typeof d.c === 'object' && d.c.GB && Array.isArray(d.c.GB.n); }
function cached() {
  try { var d = JSON.parse(localStorage.getItem('hol-list')); return valid(d) ? d : null; } catch (e) { return null; }
}
// The list: the saved copy, fetched again when a month old (or missing, or about to run out of years)
function withList(cb) {
  var have = cached(), age = Date.now() - (+localStorage.getItem('hol-time') || 0);
  if (have && age < 30 * 86400000 && have.y1 > new Date().getFullYear()) { cb(have); return; }
  getText(URL, function (txt) {
    var d = null;
    try { d = JSON.parse(txt); } catch (e) {}
    if (valid(d)) {
      try { localStorage.setItem('hol-list', txt); localStorage.setItem('hol-time', String(Date.now())); } catch (e) {}
      cb(d);
    } else cb(have);
  }, function () { cb(have); });
}
// The days for a place, sorted: [[yyyymmdd, NAME], ...]
function daysFor(d, place) {
  var parts = place.split('-'), cc = parts[0], c = d.c[cc];
  if (!c) return null;
  // "CC-RR-PART": the part of the region if the list has it, else the region, else the country
  var r = c.r && (c.r[parts.slice(1).join('-')] || c.r[parts[1]]), del = {}, list = [];
  if (r && r.del) r.del.forEach(function (k) { del[k] = 1; });
  c.n.concat(r && r.add ? r.add : []).forEach(function (s) {
    var k = s.slice(0, 8);
    if (!del[k]) list.push([+k, s.slice(9)]);
  });
  list.sort(function (a, b) { return a[0] - b[0]; });
  return list;
}
// No holidays at all, not even the four built-in ones: an empty list that covers every date
function none() { return [1, 0, 0, 0, 255, 255, 255, 255, 0]; }
function ymd(t) { return t.getFullYear() * 10000 + (t.getMonth() + 1) * 100 + t.getDate(); }
// The HOLS message: from, until, n, then n x (year-2000, month, day, 8 letters). from 0 means no list,
// so the watch keeps its four built-in holidays.
function message(list, d) {
  var now = new Date(), from = ymd(new Date(now.getFullYear(), now.getMonth() - 1, 1));   // the whole of last month on
  var b = [], until = d ? d.y1 * 10000 + 1231 : 0, n = 0, body = [];
  if (list) {
    var ahead = list.filter(function (e) { return e[0] >= from; });
    if (ahead.length > MAX) until = ahead[MAX][0] - 1;   // complete only up to the day before the first one left out
    ahead.slice(0, MAX).forEach(function (e) {
      var name = (e[1] + '        ').slice(0, 8);
      body.push(Math.floor(e[0] / 10000) - 2000, Math.floor(e[0] / 100) % 100, e[0] % 100);
      for (var k = 0; k < 8; k++) body.push(name.charCodeAt(k) & 127);
      n++;
    });
  } else from = 0;
  [from, until].forEach(function (v) { b.push(v & 255, (v >> 8) & 255, (v >> 16) & 255, (v >>> 24) & 255); });
  b.push(n);
  return b.concat(body);
}
// Works out the place and sends the watch its holidays when they've changed.
// mode: '0' for where you are, '1' the country typed in (hand), '2' none at all
function update(lat, lon, mode, hand) {
  var place = String(mode) === '1' && /^[A-Za-z]{2}(-[A-Za-z0-9]{1,3})?$/.test(String(hand || '').trim())
    ? String(hand).trim().toUpperCase() : placeOf(lat, lon);
  withList(function (d) {
    var list = d ? daysFor(d, place) : null;
    var msg = String(mode) === '2' ? none() : list ? message(list, d) : message(null, null);
    var key = ymd(new Date()) + JSON.stringify(msg);   // at least once a day, in case the watch lost it
    if (localStorage.getItem('hol-sent') === key) return;
    send({ HOLS: msg }, function (ok) { if (ok) localStorage.setItem('hol-sent', key); });
  });
}
module.exports = { update: update, placeOf: placeOf, daysFor: daysFor, message: message };
