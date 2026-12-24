// Public holidays for where the watch is. The place (country, and region where holidays differ) comes from
// holgrid.js, a half-degree grid made from Natural Earth borders, so the location isn't sent anywhere for
// this. The holidays come from holidays/holidays.json in the public repo (made by tools/gen_holidays.js from
// date-holidays). Everyone downloads the same whole file, about once a month, so the request says nothing
// about where you are. The watch gets only the next few dates, and keeps them while the phone is away.
var grid = require('./holgrid');
var URL = 'https://raw.githubusercontent.com/882352340891237/last-light/main/holidays/holidays.json';
var MAX = 20;

var cells = null;   // decoded grid: one code index per cell
function decode() {
  var raw = atob(grid.rows), out = new Uint16Array(grid.w * grid.h), p = 0, i = 0;
  function varint() { var n = 0, sh = 0, b; do { b = raw.charCodeAt(i++); n |= (b & 127) << sh; sh += 7; } while (b & 128); return n; }
  while (p < out.length && i < raw.length) { var run = varint(), v = varint(); for (var k = 0; k < run; k++) out[p++] = v; }
  return out;
}
// "GB-SCT", "CL" or "" for the sea; a coast cell missed by the grid looks up to 2 cells around it
function placeOf(lat, lon) {
  if (!cells) cells = decode();
  var r0 = Math.floor((90 - lat) * 2), c0 = Math.floor((lon + 180) * 2);
  for (var d = 0; d <= 2; d++) {
    for (var dr = -d; dr <= d; dr++) for (var dc = -d; dc <= d; dc++) {
      if (Math.max(Math.abs(dr), Math.abs(dc)) !== d) continue;
      var r = r0 + dr, c = ((c0 + dc) % grid.w + grid.w) % grid.w;
      if (r < 0 || r >= grid.h) continue;
      var v = cells[r * grid.w + c];
      if (v) return grid.codes[v];
    }
  }
  return '';
}
function valid(d) { return d && d.v === 1 && d.c && typeof d.c === 'object' && d.c.GB && Array.isArray(d.c.GB.n); }
function cached() {
  try { var d = JSON.parse(localStorage.getItem('hol-list')); return valid(d) ? d : null; } catch (e) { return null; }
}
// The list: the saved copy, fetched again when a month old (or missing, or about to run out of years)
function withList(getText, cb) {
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
  var cc = place.split('-')[0], reg = place.split('-')[1], c = d.c[cc];
  if (!c) return null;
  var r = reg && c.r && c.r[reg], del = {}, list = [];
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
function update(lat, lon, getText, send, mode, hand) {
  var place = String(mode) === '1' && /^[A-Za-z]{2}(-[A-Za-z0-9]{1,3})?$/.test(String(hand || '').trim())
    ? String(hand).trim().toUpperCase() : placeOf(lat, lon);
  withList(getText, function (d) {
    var list = d ? daysFor(d, place) : null;
    var msg = String(mode) === '2' ? none() : list ? message(list, d) : message(null, null);
    var key = ymd(new Date()) + JSON.stringify(msg);   // at least once a day, in case the watch lost it
    if (localStorage.getItem('hol-sent') === key) return;
    send({ HOLS: msg }, function (ok) { if (ok) localStorage.setItem('hol-sent', key); });
  });
}
module.exports = { update: update, placeOf: placeOf, daysFor: daysFor, message: message };
