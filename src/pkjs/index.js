// Phone side (runs inside the Pebble app on the phone): location, weather (from the Pebble app's
// weather plugin), tides (Open-Meteo Marine), optional cloud cover (Open-Meteo forecast), magnetic
// declination (wmm.js), world clock offsets and the Casio world-time cities (tz.js) and the settings
// page. Everything is sent to the watch with AppMessage through a small queue (one message in flight at
// a time). Location is snapped to a fixed ~1 km grid before any web request; see snapToGrid.
var tz = require('./tz');
var wmm = require('./wmm');
var stations = require('./tide_stations');
var presets = require('./presets');
var IS_APP = require('./app_mode');   // true in the companion app build
var Clay = require('@rebble/clay');
var clayConfig = require('./config');
if (IS_APP) (function appDefaults(items) {   // in the app, tapping the time opens the app grid unless you pick otherwise
  items.forEach(function (it) {
    if (it.messageKey === 'G_TAPTIME') it.defaultValue = '9';
    if (it.items) appDefaults(it.items);
  });
})(clayConfig);
var clay = new Clay(clayConfig, require('./page'), { autoHandleEvents: false });   // page.js: the page's own look, preview and pickers
var clayLists = packLists(clay.config);

var TIDE_KEY = 'tides';            // cached {lat, lon, fetched, list: [{t, hi, level}]}
var MOVE_KM = 10;                  // fetch new tides after moving this far
var REFETCH_MS = 24 * 3600 * 1000;
var COND = { sun: 0, partly_cloudy: 1, cloudy: 2, light_rain: 3, heavy_rain: 4, light_snow: 5, heavy_snow: 6, rain_and_snow: 7 };

var weather = null;     // last weather message, resent as a heartbeat while the plugin is live
var weatherAt = 0;      // when the plugin last delivered data (ms)
var weatherSub = null;
var lastRefresh = 0, refreshing = false;

// Many selects share the same long option list. Sending each list once keeps the page (a data: address)
// small: a select's options become a number, and page.js puts the list back. Works on Clay's own copy
// of the config, because Clay copies it when it starts and never looks at clayConfig again.
function packLists(config) {
  var lists = [];
  config.forEach(function (sec) {
    (sec.items || []).forEach(function (i) {
      if (!i.options) return;
      var at = lists.indexOf(i.options);
      if (at < 0) at = lists.push(i.options) - 1;
      i.options = at;
    });
  });
  return lists;
}

function log(m) { console.log('[last-light] ' + m); }

function migrateSettings() {   // version 1 had a row order and a two-week calendar switch
  var s = settings();
  var oldInstall = !!s.DEFAULTS_V4;   // set by every version since 0.4.0, so this phone ran an older one
  // 0.6.8: the defaults changed, but someone updating keeps the look they had. Any setting they never
  // touched still holds the old default on the watch, so pin it on the settings page too; otherwise a
  // first Save would quietly switch their layout. (Applies once, only to installs from before 0.6.)
  if (oldInstall && !s.DEFAULTS_V8 && !s.DEFAULTS_V6) {
    var was = { MAP_ROUND: false, ROW1: '3', ROW2: '2', ROW3: '1', STEP_GOAL: 10000, FLICK1: '3', APP_START: '0',
                G_UP: '8', G_LEFT: '5', G_RIGHT: '2', WROW2: '21', WROW3: '22', BIG_STATUS: false };   // icons: everyone gets 3D (0.8.7), so the update shows
    Object.keys(was).forEach(function (k) { if (s[k] === undefined || k === 'BIG_STATUS') s[k] = was[k]; });
    if (s.BIG_MAP === true || s.BIG_MAP === false) s.BIG_MAP = s.BIG_MAP ? '1' : '0';   // was an on/off switch
    s.DEFAULTS_V6 = true;   // its once-only changes (app opens on the compass, new world rows) are new-install defaults now
  }
  if (!s.DEFAULTS_V8) { s.DEFAULTS_V8 = true; saveSettings(s); }
  // 21 Dec 2026: the atlas look and the twilight line became the defaults; apply them once to existing setups
  if (!s.DEFAULTS_V4) {
    s.MAP_STYLE = '2'; s.TWILIGHT_LINE = '1'; s.DEFAULTS_V4 = true;
    saveSettings(s);
  }
  // the top-left lines had different choices on each line: now both offer the same four
  if (s.TLA === undefined && (s.TL1 !== undefined || s.TL2 !== undefined)) {
    s.TLA = String(s.TL1) === '1' ? '2' : '0';
    s.TLB = String(s.TL2) === '1' ? '0' : String(s.TL2) === '2' ? '2' : '1';
    delete s.TL1; delete s.TL2;
    saveSettings(s);
  }
  // the twilight line was an on/off switch: off now means 'only on the no-colour map'
  if (s.TWILIGHT_LINE === true || s.TWILIGHT_LINE === false) {
    s.TWILIGHT_LINE = s.TWILIGHT_LINE ? '1' : '2';
    saveSettings(s);
  }
  // up to version 3 a flick could only show the compass: keep that as the first flick
  if (s.FLICK1 === undefined && s.COMPASS !== undefined) {
    var on = s.COMPASS === true || s.COMPASS === 1 || s.COMPASS === '1';
    if (on) s.FLICK1 = '2';
    delete s.COMPASS;
    saveSettings(s);
  }
  // the first version 2 test build had a swipe toggle and a compass select (1 flick, 2 swipe, 3 both)
  if (s.SWIPE !== undefined || typeof s.COMPASS === 'string') {
    var c = parseInt(s.COMPASS, 10) || 0;
    if (typeof s.COMPASS === 'string') s.COMPASS = (c & 1) === 1;
    if (c & 2) s.G_RIGHT = '2';
    if (s.SWIPE === true) s.G_UP = '1';
    delete s.SWIPE;
    saveSettings(s);
  }
  // 22 Dec 2026 (0.6.4): the old corner and ocean picks become the first map pop-ups
  if (s.MAP_ITEM1 === undefined) {
    var old = ['OCEAN1', 'OCEAN2', 'OCEAN3', 'CORNER3', 'CORNER4', 'CORNER1', 'CORNER2'].map(function (k) { return s[k]; }).filter(function (v) { return v && v !== '0'; });
    for (var mi = 0; mi < 8; mi++) s['MAP_ITEM' + (mi + 1)] = mi < old.length ? old[mi] : '0';
    saveSettings(s);
  }
  // 22 Dec 2026: the app opens on the compass by default
  if (!s.DEFAULTS_V6) {
    if (s.APP_START === undefined || s.APP_START === '0') s.APP_START = '2';
    if ((s.WROW2 === undefined || s.WROW2 === '21') && (s.WROW3 === undefined || s.WROW3 === '22')) { s.WROW2 = '23'; s.WROW3 = '21'; }   // world screen: new daylight-saving row
    if (s.BIG_MAP === true || s.BIG_MAP === false) s.BIG_MAP = s.BIG_MAP ? '1' : '0';   // was an on/off switch
    s.DEFAULTS_V6 = true;
    saveSettings(s);
  }
  if (s.ROW_ORDER === undefined || s.ROW2 !== undefined) return;
  var ord = [[2, 3, 4], [2, 4, 3], [3, 2, 4], [3, 4, 2], [4, 2, 3], [4, 3, 2]][parseInt(s.ROW_ORDER, 10) || 0] || [2, 3, 4];
  var cal = parseInt(s.CALENDAR, 10) || 0;
  if (cal === 1) ord = [ord[0], 5, 6];
  if (cal === 2) ord = [ord[0], 6, 7];
  s.ROW1 = '1'; s.ROW2 = String(ord[0]); s.ROW3 = String(ord[1]); s.ROW4 = String(ord[2]);
  var u = parseInt(s.UTC_OFFSET, 10) || 0;
  if (u === 0) s.SECOND_TZ = 'UTC';
  delete s.ROW_ORDER; delete s.CALENDAR; delete s.UTC_OFFSET;
  saveSettings(s);
}

// The settings live where Clay keeps them, so the settings page and this script share one copy.
function settings() {
  try { return JSON.parse(localStorage.getItem('clay-settings')) || {}; } catch (e) { return {}; }
}
function saveSettings(s) { localStorage.setItem('clay-settings', JSON.stringify(s)); }

// The watch takes one message at a time: queue them, send the next after each ack, and retry a
// refused message a few times before giving up.
var queue = [], sending = false;
function send(msg, done) {
  queue.push({ msg: msg, done: done, tries: 0 });
  pump();
}
function pump() {
  if (sending || !queue.length) return;
  sending = true;
  var job = queue[0];
  Pebble.sendAppMessage(job.msg, function () {
    queue.shift(); sending = false;
    if (job.done) job.done(true);
    pump();
  }, function () {
    sending = false;
    if (++job.tries < 4) { setTimeout(pump, 500 * job.tries); return; }
    queue.shift();
    log('message dropped after retries');
    if (job.done) job.done(false);
    pump();
  });
}

// ---------------------------------------------------------------- location
function bearingDeg(a, b, c, d) {
  var r = Math.PI / 180, dl = (d - b) * r;
  var y = Math.sin(dl) * Math.cos(c * r), x = Math.cos(a * r) * Math.sin(c * r) - Math.sin(a * r) * Math.cos(c * r) * Math.cos(dl);
  return Math.round((Math.atan2(y, x) / r + 360) % 360) % 360;
}

function distKm(a, b, c, d) {
  var r = Math.PI / 180, x = (((d - b + 540) % 360) - 180) * r * Math.cos((a + c) / 2 * r), y = (c - a) * r;
  return Math.sqrt(x * x + y * y) * 6371;
}

// ---------------------------------------------------------------- elevation (phone GPS altitude, never sent anywhere but the watch)
var ELEV_KEY = 'elev', ELEV_STEP = 15;   // metres: climbs smaller than this are GPS noise
function noteAltitude(c) {
  if (!c || c.altitude === null || c.altitude === undefined || !isFinite(c.altitude)) return;
  if (c.altitudeAccuracy && c.altitudeAccuracy > 50) return;
  var a = c.altitude, d = new Date(), day = d.getFullYear() * 400 + d.getMonth() * 32 + d.getDate(), st = null;
  try { st = JSON.parse(localStorage.getItem(ELEV_KEY)); } catch (e) {}
  if (!st || st.day !== day || !isFinite(st.ref)) st = { day: day, ref: a, gain: 0 };
  // hysteresis: count a climb once you are ELEV_STEP above the last low point; a drop of ELEV_STEP resets the low point
  if (a >= st.ref + ELEV_STEP) { st.gain += a - st.ref; st.ref = a; }
  else if (a <= st.ref - ELEV_STEP) st.ref = a;
  st.now = a; st.at = Date.now();
  localStorage.setItem(ELEV_KEY, JSON.stringify(st));
  send({ ELEV: Math.round(a), ELEV_GAIN: Math.round(st.gain) });
}

function sampleAltitude() {
  var s = settings();
  if (String(s.LOC_MODE) === '1') return;
  navigator.geolocation.getCurrentPosition(function (p) { noteAltitude(p.coords); }, function () {},
    { timeout: 15000, maximumAge: 5 * 60 * 1000 });
}

function withLocation(cb) {
  var s = settings();
  if (String(s.LOC_MODE) === '1' && s.LOC_LAT !== undefined && s.LOC_LAT !== '' && s.LOC_LON !== '') {
    var la = parseFloat(s.LOC_LAT), lo = parseFloat(s.LOC_LON);
    if (isFinite(la) && isFinite(lo) && Math.abs(la) <= 90 && Math.abs(lo) <= 180) { cb(la, lo); return; }
    log('manual location out of range, using the phone');
  }
  navigator.geolocation.getCurrentPosition(function (p) {
    localStorage.setItem('lastpos', JSON.stringify([p.coords.latitude, p.coords.longitude]));
    noteAltitude(p.coords);
    cb(p.coords.latitude, p.coords.longitude);
  }, function () {
    var last = null;
    try { last = JSON.parse(localStorage.getItem('lastpos')); } catch (e) {}
    if (last) cb(last[0], last[1]); else { log('no location'); refreshing = false; }
  }, { timeout: 15000, maximumAge: 10 * 60 * 1000 });
}

// ---------------------------------------------------------------- tides
// High and low waters from Open-Meteo's sea level (15-minute where available, else hourly),
// each refined with a parabola through the samples either side of the turning point.
function extremes(times, levels) {
  var out = [];
  for (var i = 1; i < levels.length - 1; i++) {
    var a = levels[i - 1], b = levels[i], c = levels[i + 1];
    if (a === null || b === null || c === null) continue;
    var hi = b > a && b >= c, lo = b < a && b <= c;
    if (!hi && !lo) continue;
    var den = a - 2 * b + c, step = times[i + 1] - times[i], off = 0;
    if (den !== 0) off = 0.5 * (a - c) / den;
    if (off > 0.5) off = 0.5; if (off < -0.5) off = -0.5;
    var t = Math.round(times[i] + off * step);
    if (out.length && out[out.length - 1].hi === hi) {
      // a flat top split in two: keep the more extreme one
      var prev = out[out.length - 1];
      if ((hi && b > prev.level) || (!hi && b < prev.level)) out[out.length - 1] = { t: t, hi: hi, level: b };
      continue;
    }
    out.push({ t: t, hi: hi, level: b });
  }
  // Near slack water, rounding can make a tiny high/low pair minutes apart. Remove the smallest
  // such pair until every neighbouring high and low differ by 5 cm and are 2 hours apart.
  for (;;) {
    var worst = -1, size = Infinity;
    for (var j = 0; j + 1 < out.length; j++) {
      var dz = Math.abs(out[j + 1].level - out[j].level), dt = out[j + 1].t - out[j].t;
      if ((dz < 0.05 || dt < 7200) && dz < size) { size = dz; worst = j; }
    }
    if (worst < 0) break;
    out.splice(worst, 2);
  }
  return out;
}

function sendTides(cache) {
  if (!cache.list.length) { send({ TIDE_STALE: 2 }); return; }   // inland: no tides to show
  var now = Date.now() / 1000;
  var first = 0;   // keep the last high or low before now, so the tide curve can start there
  cache.list.forEach(function (e, i) { if (e.t <= now) first = i; });
  var list = cache.list.slice(first, first + 28);
  var bytes = [], kinds = 0;
  list.forEach(function (e, i) {
    for (var k = 0; k < 4; k++) bytes.push((e.t >>> (8 * k)) & 255);
    if (e.hi) kinds |= (1 << i);
  });
  var cm = [];
  list.forEach(function (e) {
    var v = isFinite(e.level) ? Math.max(-32000, Math.min(32000, Math.round(e.level * 100))) : -32768;
    cm.push(v & 255, (v >> 8) & 255);
  });
  // the arrow points from where you are now to the water the tides belong to, so it follows you
  // between downloads (checked hourly); within 1 km of that point there's no arrow
  var brg = -1, km10 = -1;
  if (cache.sea && isFinite(lastLat)) km10 = Math.round(distKm(lastLat, lastLon, cache.sea[0], cache.sea[1]) * 10);
  if (cache.sea && isFinite(lastLat) && distKm(lastLat, lastLon, cache.sea[0], cache.sea[1]) >= 1)
    brg = bearingDeg(lastLat, lastLon, cache.sea[0], cache.sea[1]);
  else if (!cache.sea && isFinite(cache.brg)) brg = cache.brg;
  send({ TIDE_TIMES: bytes, TIDE_KINDS: kinds | 0, TIDE_CM: cm, TIDE_BRG: brg, TIDE_KM10: km10 });
}

// Privacy: anything sent off the phone uses the centre of a fixed grid cell about 1 km across
// (0.01 degrees of latitude; the longitude step widens towards the poles so cells stay about 1 km wide).
// The grid never moves and there is no random jitter, so asking again and again from the same spot always
// gives the same cell and reveals nothing more; random noise could be averaged away over many requests.
function snapToGrid(lat, lon) {
  var dLat = 0.01;
  var row = Math.floor(lat / dLat);
  var cLat = (row + 0.5) * dLat;
  var dLon = dLat / Math.max(0.05, Math.cos(cLat * Math.PI / 180));
  dLon = 360 / Math.max(1, Math.round(360 / dLon));             // a whole number of cells around the globe
  var col = Math.floor((((lon + 180) % 360) + 360) % 360 / dLon);
  var cLon = (col + 0.5) * dLon - 180;
  return [cLat, cLon];
}

// Open-Meteo returns nulls for a land cell, so if the phone is a little inland, look for the nearest
// sea cell on two rings around it (about 15 and 30 km) in one request. Farther inland: no tides.
function tideCandidates(lat, lon) {
  var pts = [[lat, lon]], kx = 1 / Math.max(0.2, Math.cos(lat * Math.PI / 180));
  [0.14, 0.28].forEach(function (r) {
    for (var k = 0; k < 8; k++) {
      var a = k * Math.PI / 4;
      pts.push([Math.max(-89.9, Math.min(89.9, lat + r * Math.cos(a))), ((lon + r * kx * Math.sin(a) + 540) % 360) - 180]);
    }
  });
  return pts;
}

function fetchTidesModel(lat, lon, onDone) {
  var pts = tideCandidates(lat, lon);
  pts = pts.map(function (p) { return snapToGrid(p[0], p[1]); });
  var url = 'https://marine-api.open-meteo.com/v1/marine?latitude=' + pts.map(function (p) { return p[0].toFixed(3); }).join(',') +
    '&longitude=' + pts.map(function (p) { return p[1].toFixed(3); }).join(',') +
    '&minutely_15=sea_level_height_msl&hourly=sea_level_height_msl&past_days=1&forecast_days=8&timeformat=unixtime&timezone=GMT&cell_selection=sea';
  getText(url, function (txt) {
    var all = JSON.parse(txt);
    if (!Array.isArray(all)) all = [all];
    var best = null;
    all.forEach(function (d, i) {
      var m = d.minutely_15, h = d.hourly, list = [];
      if (m && m.sea_level_height_msl && m.sea_level_height_msl.filter(function (v) { return v !== null; }).length > 96)
        list = extremes(m.time, m.sea_level_height_msl);
      if (list.length < 4 && h && h.sea_level_height_msl) list = extremes(h.time, h.sea_level_height_msl);
      if (list.length < 2) return;
      var km = distKm(lat, lon, d.latitude, d.longitude);
      if (i === 0) km = 0;                      // the phone's own cell always wins
      if (!best || km < best.km) best = { km: km, list: list, d: d };
    });
    if (!best) {
      log('no sea within about 30 km');
      best = { list: [], d: {} };
    }
    var brg = -1;   // which way the water is, from you to the sea point the tides come from
    if (isFinite(best.d.latitude) && isFinite(best.d.longitude) && distKm(lat, lon, best.d.latitude, best.d.longitude) >= 1)
      brg = bearingDeg(lat, lon, best.d.latitude, best.d.longitude);
    var sea = isFinite(best.d.latitude) && isFinite(best.d.longitude) ? [best.d.latitude, best.d.longitude] : null;
    var cache = { lat: lat, lon: lon, fetched: Date.now(), list: best.list, brg: brg, sea: sea, src: 'Open-Meteo' };
    localStorage.setItem(TIDE_KEY, JSON.stringify(cache));
    log('tides: ' + best.list.length + ' turning points (Open-Meteo)');
    sendTides(cache);
    onDone(true);
  }, function (why) { log('Open-Meteo tides: ' + why); onDone(false); });
}

// ---------------------------------------------------------------- official tide predictions
// Where a country's official service covers you, its predictions are used instead of the Open-Meteo
// ocean model: they include harbour and estuary effects the model misses. All are free and need no key.
//   NZ: LINZ daily tide tables (CC BY 4.0)          US: NOAA CO-OPS (public domain)
//   Canada: Fisheries and Oceans CHS (OGL-Canada)  Ireland: Marine Institute (CC BY 4.0)
//   Norway: Kartverket (CC BY 4.0), for any point on its coast
// Station services are only asked for a station's own id, never your position. Norway needs a position,
// so it gets the same ~1 km grid point as Open-Meteo. Anywhere else, or if a service fails: Open-Meteo.
var STATION_KM = 25;   // use an official station only if it's this close

function nearestOf(flat, lat, lon) {   // flat list of [id, lat*1000, lon*1000] triples
  var best = null;
  for (var i = 0; i < flat.length; i += 3) {
    var la = flat[i + 1] / 1000, lo = flat[i + 2] / 1000;
    if (Math.abs(la - lat) > 0.5) continue;
    var km = distKm(lat, lon, la, lo);
    if (!best || km < best.km) best = { id: flat[i], lat: la, lon: lo, km: km };
  }
  return best;
}
function nearestRows(rows, lat, lon) {   // [[name, lat*1000, lon*1000], ...]
  var flat = [];
  rows.forEach(function (r) { flat.push(r[0], r[1], r[2]); });
  return nearestOf(flat, lat, lon);
}

function getText(url, ok, fail) {
  var xhr = new XMLHttpRequest();
  xhr.onload = function () {
    if (xhr.status !== 200) { fail('HTTP ' + xhr.status); return; }
    try { ok(xhr.responseText); } catch (e) { fail('bad reply: ' + e); }   // e.g. an error page instead of JSON
  };
  xhr.onerror = function () { fail('network'); };
  xhr.timeout = 30000;
  xhr.ontimeout = function () { fail('timeout'); };
  xhr.open('GET', url);
  xhr.send();
}

// a list of {t (UTC seconds), level (m)} in time order: mark highs and lows by their neighbours
function markExtremes(list) {
  list.sort(function (a, b) { return a.t - b.t; });
  list.forEach(function (e, i) {
    var p = list[i - 1], n = list[i + 1];
    var ref = p && n ? (p.level + n.level) / 2 : p ? p.level : n ? n.level : e.level;
    if (e.hi === undefined) e.hi = e.level > ref;
  });
  return list;
}
function ymd(d) { return d.toISOString().slice(0, 10); }

var OFFICIAL = {
  noaa: function (st, from, to, ok, fail) {
    var url = 'https://api.tidesandcurrents.noaa.gov/api/prod/datagetter?product=predictions&application=LastLight' +
      '&begin_date=' + ymd(from).replace(/-/g, '') + '&range=' + Math.round((to - from) / 3600000) +
      '&datum=MLLW&station=' + encodeURIComponent(st.id) + '&time_zone=gmt&units=metric&interval=hilo&format=json';
    getText(url, function (txt) {
      var d = JSON.parse(txt);
      if (!d.predictions || !d.predictions.length) { fail('no predictions'); return; }
      ok(d.predictions.map(function (p) {
        return { t: Date.parse(p.t.replace(' ', 'T') + ':00Z') / 1000, level: parseFloat(p.v), hi: p.type === 'H' };
      }));
    }, fail);
  },
  chs: function (st, from, to, ok, fail) {
    var url = 'https://api-iwls.dfo-mpo.gc.ca/api/v1/stations/' + encodeURIComponent(st.id) + '/data?time-series-code=wlp-hilo' +
      '&from=' + from.toISOString().slice(0, 19) + 'Z&to=' + to.toISOString().slice(0, 19) + 'Z';
    getText(url, function (txt) {
      var d = JSON.parse(txt);
      if (!Array.isArray(d) || d.length < 2) { fail('no predictions'); return; }
      ok(markExtremes(d.map(function (p) { return { t: Date.parse(p.eventDate) / 1000, level: p.value }; })));
    }, fail);
  },
  ie: function (st, from, to, ok, fail) {
    var url = 'https://erddap.marine.ie/erddap/tabledap/IMI_TidePrediction_HighLow.json?time,tide_time_category,Water_Level_ODMalin' +
      '&stationID=' + encodeURIComponent('"' + st.id + '"') + '&time' + encodeURIComponent('>=' + from.toISOString().slice(0, 19) + 'Z') +
      '&time' + encodeURIComponent('<=' + to.toISOString().slice(0, 19) + 'Z');
    getText(url, function (txt) {
      var rows = JSON.parse(txt).table.rows;
      if (!rows || rows.length < 2) { fail('no predictions'); return; }
      ok(rows.map(function (r) { return { t: Date.parse(r[0]) / 1000, level: r[2], hi: r[1] === 'HIGH' }; }));
    }, fail);
  },
  no: function (st, from, to, ok, fail) {
    var f = function (d) { return d.toISOString().slice(0, 16); };
    var url = 'https://vannstand.kartverket.no/tideapi.php?tide_request=locationdata&lat=' + st.lat.toFixed(3) + '&lon=' + st.lon.toFixed(3) +
      '&fromtime=' + f(from) + '&totime=' + f(to) + '&datatype=tab&refcode=cd&lang=en&interval=60&dst=0&tzone=0';
    getText(url, function (txt) {
      var list = [], re = /<waterlevel\s+value="([-\d.]+)"\s+time="([^"]+)"\s+flag="(high|low)"/g, m;
      while ((m = re.exec(txt))) list.push({ t: Date.parse(m[2]) / 1000, level: parseFloat(m[1]) / 100, hi: m[3] === 'high' });
      var loc = /<location[^>]*latitude="([-\d.]+)"[^>]*longitude="([-\d.]+)"/.exec(txt);
      if (loc) { st.lat = parseFloat(loc[1]); st.lon = parseFloat(loc[2]); }
      if (list.length < 2) { fail('no predictions'); return; }
      ok(list);
    }, fail);
  },
  linz: function (st, from, to, ok, fail) {
    // yearly CSV in NZ local time (Chatham Islands: Chatham time); fetch this year, and next year near the end
    var years = [from.getUTCFullYear()];
    if (to.getUTCFullYear() !== years[0]) years.push(to.getUTCFullYear());
    var zone = st.lon < 0 && st.lat < -40 ? 'CHT' : 'AKL', list = [], left = years.length, bad = false;
    years.forEach(function (y) {
      getText('https://static.charts.linz.govt.nz/tide-tables/maj-ports/csv/' + encodeURIComponent(st.id + ' ' + y + '.csv'), function (txt) {
        txt.replace(/^\uFEFF/, '').split(/\r?\n/).forEach(function (line) {
          var f = line.split(',');
          if (f.length < 6 || !/^\d+$/.test(f[0]) || !/^\d{4}$/.test(f[3])) return;
          for (var k = 4; k + 1 < f.length; k += 2) {
            var hm = /^(\d\d):(\d\d)$/.exec(f[k]);
            if (!hm || f[k + 1] === '') continue;
            var local = Date.UTC(+f[3], +f[2] - 1, +f[0], +hm[1], +hm[2]);
            var off = tz.zoneInfo(zone, local - 13 * 3600000).off;   // offset in force at about that time
            off = tz.zoneInfo(zone, local - off * 60000).off;
            var t = (local - off * 60000) / 1000;
            if (t >= from / 1000 && t <= to / 1000) list.push({ t: t, level: parseFloat(f[k + 1]) });
          }
        });
        if (--left === 0) { if (list.length < 2) fail('no predictions'); else ok(markExtremes(list)); }
      }, function (e) { if (!bad) { bad = true; fail(e); } });
    });
  }
};

// Which official service covers this spot, if any: the nearest station within STATION_KM of the ones
// that could apply here, or Norway's coast service inside its area.
function officialFor(lat, lon) {
  var c = [];
  if (lat < -28 && lat > -53 && (lon > 165 || lon < -175)) { var a = nearestRows(stations.linz, lat, lon); if (a) c.push(['linz', a]); }
  if (lat < -70 && lon > 160 && lon < 172) { var sb = nearestRows(stations.linz, lat, lon); if (sb) c.push(['linz', sb]); }   // Scott Base
  if (lon < -50 || lon > 130) { var n = nearestOf(stations.noaa, lat, lon); if (n) c.push(['noaa', n]); }
  if (lat > 40 && lon < -50 && lon > -145) { var ca = nearestOf(stations.chs, lat, lon); if (ca) c.push(['chs', ca]); }
  if (lat > 51 && lat < 55.6 && lon > -11 && lon < -5.3) { var ie = nearestRows(stations.ie, lat, lon); if (ie) c.push(['ie', ie]); }
  c = c.filter(function (x) { return x[1].km <= STATION_KM; }).sort(function (x, y) { return x[1].km - y[1].km; });
  if (c.length) return c[0];
  if (lat > 57.8 && lat < 71.5 && lon > 4 && lon < 31.5) {   // mainland Norway's coast (the service says if a point is off it)
    var g = snapToGrid(lat, lon);
    return ['no', { id: 'no', lat: g[0], lon: g[1], km: 0 }];
  }
  return null;
}

function fetchTides(lat, lon, onDone) {
  var pick = null;
  try { pick = officialFor(lat, lon); } catch (e) { log('tide station lookup ' + e); }
  if (!pick) { fetchTidesModel(lat, lon, onDone); return; }
  var from = new Date(Date.now() - 24 * 3600000), to = new Date(Date.now() + 8 * 24 * 3600000);
  var st = pick[1];
  try {
    OFFICIAL[pick[0]](st, from, to, function (list) {
      list = list.filter(function (e) { return isFinite(e.t) && isFinite(e.level); });
      var cache = { lat: lat, lon: lon, fetched: Date.now(), list: list, sea: [st.lat, st.lon], src: pick[0] + ':' + st.id };
      localStorage.setItem(TIDE_KEY, JSON.stringify(cache));
      log('tides: ' + list.length + ' turning points from ' + cache.src);
      sendTides(cache);
      onDone(true);
    }, function (why) {
      log('tides: ' + pick[0] + ' failed (' + why + '), using Open-Meteo');
      fetchTidesModel(lat, lon, onDone);
    });
  } catch (e) { log('tides: ' + pick[0] + ' ' + e); fetchTidesModel(lat, lon, onDone); }
}

var lastLat = NaN, lastLon = NaN;   // latest phone location, for the hourly water-arrow bearing

function updateTides(lat, lon) {
  lastLat = lat; lastLon = lon;
  var cache = null;
  try { cache = JSON.parse(localStorage.getItem(TIDE_KEY)); } catch (e) {}
  if (cache && (!Array.isArray(cache.list) || !isFinite(cache.lat) || !isFinite(cache.lon) || !isFinite(cache.fetched))) cache = null;
  var moved = !cache || distKm(cache.lat, cache.lon, lat, lon) > MOVE_KM;
  var old = !cache || Date.now() - cache.fetched > REFETCH_MS || !cache.src;   // caches from before the official sources refetch
  if (!moved && !old) { sendTides(cache); return; }
  fetchTides(lat, lon, function (ok) {
    if (ok) return;
    if (cache && !moved) sendTides(cache);              // keep the cached week
    else if (cache && moved) send({ TIDE_STALE: 1 });   // they belong to somewhere else now
  });
}

// ---------------------------------------------------------------- extras (Open-Meteo, hourly)
// Sea temperature and wave height (at the tides' sea point, or the nearest sea cell), pressure with its
// 3-hour change, humidity and dew point, when rain starts or stops in the next six hours (15-minute data),
// and the US air quality index. All asked for the same ~1 km grid cell as the tides; nothing else is sent.
var EXTRA_KEY = 'extras';
var EXTRA_MS = 50 * 60 * 1000;
function i16(v, k) { return isFinite(v) && v !== null ? Math.max(-32000, Math.min(32000, Math.round(v * k))) : -32768; }
function rainTimes(m) {   // [start, end] in unix seconds from 15-minute precipitation; 0 = not in the window
  if (!m || !m.time || !m.precipitation) return [0, 0];
  var now = Date.now() / 1000, start = 0, end = 0;
  for (var i = 0; i < m.time.length; i++) {
    var t = m.time[i], p = m.precipitation[i];
    if (t + 900 <= now || p === null) continue;
    var wet = p >= 0.1;
    if (!start && wet) start = Math.max(t, Math.round(now));
    else if (start && !wet) { end = t; break; }
  }
  return [start, end];
}
function sendExtras(x) {
  send({ SEA_T10: i16(x.sea, 10), WAVE_CM: i16(x.wave, 100), PRESS10: i16(x.press, 10), PTREND10: i16(x.ptrend, 10),
         HUM: isFinite(x.hum) && x.hum !== null ? Math.round(x.hum) : -1, DEW10: i16(x.dew, 10),
         AQI: isFinite(x.aqi) && x.aqi !== null ? Math.round(x.aqi) : -1, RAIN_AT: x.rain ? x.rain[0] : 0, RAIN_END: x.rain ? x.rain[1] : 0 });
}
function updateExtras(lat, lon) {
  var x = null;
  try { x = JSON.parse(localStorage.getItem(EXTRA_KEY)); } catch (e) {}
  if (x && x.lat !== undefined && distKm(x.lat, x.lon, lat, lon) <= 2 && Date.now() - x.fetched < EXTRA_MS) { sendExtras(x); return; }
  var p = snapToGrid(lat, lon), sea = p;
  var tc = null;
  try { tc = JSON.parse(localStorage.getItem(TIDE_KEY)); } catch (e) {}
  if (tc && tc.sea && distKm(lat, lon, tc.sea[0], tc.sea[1]) < 40) sea = snapToGrid(tc.sea[0], tc.sea[1]);
  var out = { lat: lat, lon: lon, fetched: Date.now() };
  var left = 3;
  function done() { if (--left) return; localStorage.setItem(EXTRA_KEY, JSON.stringify(out)); sendExtras(out); }
  getText('https://api.open-meteo.com/v1/forecast?latitude=' + p[0].toFixed(3) + '&longitude=' + p[1].toFixed(3) +
    '&current=pressure_msl,relative_humidity_2m,dew_point_2m&hourly=pressure_msl&past_hours=3&forecast_hours=1' +
    '&minutely_15=precipitation&forecast_minutely_15=24&timeformat=unixtime&timezone=GMT', function (txt) {
    var d = JSON.parse(txt), c = d.current || {};
    out.press = c.pressure_msl; out.hum = c.relative_humidity_2m; out.dew = c.dew_point_2m;
    var h = d.hourly && d.hourly.pressure_msl;
    if (h && h.length && h[0] !== null && isFinite(c.pressure_msl)) out.ptrend = c.pressure_msl - h[0];
    out.rain = rainTimes(d.minutely_15);
    done();
  }, function (why) { log('extras: ' + why); if (x) { out.press = x.press; out.hum = x.hum; out.dew = x.dew; out.ptrend = x.ptrend; } done(); });
  if (tc && tc.list && !tc.list.length) { done(); }   // inland: no sea to ask about
  else getText('https://marine-api.open-meteo.com/v1/marine?latitude=' + sea[0].toFixed(3) + '&longitude=' + sea[1].toFixed(3) +
    '&current=sea_surface_temperature,wave_height&cell_selection=sea', function (txt) {
    var c = JSON.parse(txt).current || {};
    out.sea = c.sea_surface_temperature; out.wave = c.wave_height;
    done();
  }, function (why) { log('sea: ' + why); if (x) { out.sea = x.sea; out.wave = x.wave; } done(); });
  getText('https://air-quality-api.open-meteo.com/v1/air-quality?latitude=' + p[0].toFixed(3) + '&longitude=' + p[1].toFixed(3) +
    '&current=us_aqi', function (txt) {
    out.aqi = (JSON.parse(txt).current || {}).us_aqi;
    done();
  }, function (why) { log('air quality: ' + why); if (x) out.aqi = x.aqi; done(); });
}

// ---------------------------------------------------------------- weather (Pebble app plugin)
function num(p) { return p && p.numericValue ? p.numericValue : null; }

function toC(v) { return v && v.unit === '°F' ? (v.value - 32) * 5 / 9 : v ? v.value : null; }

function toKmh(v) {
  if (!v) return null;
  var f = { 'm/s': 3.6, 'km/h': 1, 'mph': 1.609344, 'knots': 1.852 }[v.unit] || 1;
  return v.value * f;
}

function todayFromSeries(prop) {
  var s = prop && prop.series;
  if (!s || !s.numericValue || !s.numericValue.values) return null;
  var i = s.start !== undefined && s.stepSec ? Math.floor((Date.now() / 1000 - s.start) / s.stepSec) : 0;
  var v = s.numericValue.values[i];
  return v === undefined ? null : v;
}

function onWeather(env) {
  var here = env && env.instances && env.instances[0];
  if (!here || !here.properties) return;
  var p = here.properties, msg = { WX_TIME: Math.floor(Date.now() / 1000) };
  var t = toC(num(p.temperature)); if (t !== null) msg.WX_TEMP = Math.round(t * 10);
  var f = toC(num(p.feels_like)); if (f !== null) msg.WX_FEELS = Math.round(f * 10);
  var uv = num(p.uv_index); msg.WX_UV = uv ? Math.round(uv.value) : -1;
  var w = toKmh(num(p.wind_speed)); msg.WX_WIND = w !== null ? Math.round(w) : -1;
  var wd = num(p.wind_direction); msg.WX_WDIR = wd ? Math.round(wd.value) % 360 : -1;
  var rain = todayFromSeries(p.daily_precipitation);
  if (rain === null) { var pr = num(p.precipitation); rain = pr ? pr.value : null; }
  msg.WX_RAIN = rain !== null ? Math.round(rain) : -1;
  var code = p.condition_code && (p.condition_code.longText || p.condition_code.shortText);
  code = code && code.text;
  msg.WX_COND = COND[code] !== undefined ? COND[code] : 8;
  var hi = toC(num(p.high)), lo = toC(num(p.low));
  if (hi !== null) msg.WX_HI = Math.round(hi * 10);
  if (lo !== null) msg.WX_LO = Math.round(lo * 10);
  var hum = num(p.humidity); if (hum) msg.WX_HUM = Math.round(hum.value);
  // hourly: 48 temperatures (deg C) and chances of rain from the series start (local midnight)
  try {
    var ht = p.hourly_temperature && p.hourly_temperature.series, hr = p.hourly_precipitation && p.hourly_precipitation.series;
    if (ht && ht.numericValue && Array.isArray(ht.numericValue.values) && isFinite(ht.start)) {
      var unit = ht.numericValue.unit, temps = [], rains = [];
      for (var i = 0; i < 48; i++) {
        var v = ht.numericValue.values[i];
        if (v === null || v === undefined || !isFinite(v)) temps.push(128);
        else { var cdeg = unit === '°F' ? (v - 32) * 5 / 9 : v; temps.push(Math.max(-127, Math.min(127, Math.round(cdeg))) & 255); }
        var rv = hr && hr.numericValue && hr.numericValue.values && hr.numericValue.values[i];
        rains.push(rv === null || rv === undefined || !isFinite(rv) ? 255 : Math.max(0, Math.min(100, Math.round(rv))));
      }
      var st = ht.start | 0;
      msg.WX_HOURLY = [st & 255, (st >>> 8) & 255, (st >>> 16) & 255, (st >>> 24) & 255].concat(temps, rains);
    }
  } catch (e) { log('hourly weather: ' + e); }
  weather = msg;
  weatherAt = Date.now();
  send(msg);
}

function subscribeWeather() {
  if (weatherSub) return;
  if (typeof Pebble.subscribeToSource !== 'function') { log('this Pebble app has no weather plugin'); return; }
  try {
  weatherSub = Pebble.subscribeToSource({
    category: 'weather',
    item: 'location',
    properties: ['temperature', 'feels_like', 'uv_index', 'precipitation', 'daily_precipitation', 'wind_speed',
      'wind_direction', 'condition_code', 'high', 'low', 'humidity', 'hourly_temperature', 'hourly_precipitation'],
    onData: onWeather,
    onError: function (e) { log('weather: ' + (e && e.code)); }
  });
  } catch (e) { log('weather subscribe failed: ' + e); }
}

// ---------------------------------------------------------------- lifecycle
// One refresh at a time, and not more than once a minute unless settings changed.
function refreshAll(force) {
  if (refreshing || (!force && Date.now() - lastRefresh < 60 * 1000)) return;
  refreshing = true; lastRefresh = Date.now();
  setTimeout(function () { refreshing = false; }, 60 * 1000);   // safety net if location never answers
  withLocation(function (lat, lon) {
    var now = new Date(), yr = now.getUTCFullYear() + (now - Date.UTC(now.getUTCFullYear(), 0, 1)) / (365.25 * 86400000);
    var decl = 0;
    try { decl = Math.round(wmm.declination(lat, lon, yr) * 10); } catch (e) {}
    send({ LAT: Math.round(lat * 1e4), LON: Math.round(lon * 1e4), DECL: decl }, function () {
      updateClouds();
      updateTides(lat, lon);
      updateExtras(lat, lon);
      refreshing = false;
    });
  });
}

// Phone battery for the top-left rows. Uses the web Battery Status API, which the Android app offers;
// on iPhone it is missing, and the watch shows "--".
var phoneBat = null;
// Phone battery time left in minutes, -1 unknown: the phone's own estimate (Android), otherwise from
// how fast the level has dropped since it was last unplugged
var DRAIN_KEY = 'drain';
function phoneTimeLeft() {
  if (!phoneBat) return -1;
  var lv = phoneBat.level, now = Date.now(), d = null;
  if (phoneBat.charging) { localStorage.removeItem(DRAIN_KEY); return -1; }
  if (isFinite(phoneBat.dischargingTime) && phoneBat.dischargingTime > 0) return Math.round(phoneBat.dischargingTime / 60);
  try { d = JSON.parse(localStorage.getItem(DRAIN_KEY)); } catch (e) {}
  if (!d || !isFinite(d.lv) || lv > d.lv + 0.02) { d = { lv: lv, t: now }; localStorage.setItem(DRAIN_KEY, JSON.stringify(d)); }
  var used = d.lv - lv, hrs = (now - d.t) / 3600000;
  if (used < 0.03 || hrs < 0.5) return -1;               // not enough drop yet to judge
  return Math.min(30000, Math.round(lv / (used / hrs) * 60));
}

function sendPhoneBattery(force) {
  var v = -1;
  if (phoneBat) v = Math.max(0, Math.min(100, Math.round(phoneBat.level * 100))) + (phoneBat.charging ? 128 : 0);
  var left = phoneTimeLeft();
  if (!force && v === sendPhoneBattery.last && left === sendPhoneBattery.left) return;
  sendPhoneBattery.last = v; sendPhoneBattery.left = left;
  send({ PHONE_BAT: v, PHONE_LEFT: left });
}
// Whether anything picked in settings can show the phone's battery: the top-left lines, an item (3 level,
// 4 time left) in a custom row or map pop-up, or the battery row's third place.
function showsPhoneBattery(s) {
  if (!(parseInt(s.TLA, 10) < 2 && parseInt(s.TLB, 10) < 2)) return true;
  if (s.STATUS_X === undefined || String(s.STATUS_X) === '0') return true;   // 'the other battery'
  return Object.keys(s).some(function (k) {
    return /^(CR[1-4][1-4]|MAP_ITEM[1-8])$/.test(k) && (String(s[k]) === '3' || String(s[k]) === '4');
  });
}
var phoneSub = null;
function watchPhoneBattery() {
  if (!showsPhoneBattery(settings())) return;
  if (phoneBat) { sendPhoneBattery(true); return; }
  // The Pebble app's phone plugin works on iPhone and Android (iPhone in 5% steps)
  if (!phoneSub && typeof Pebble.subscribeToSource === 'function') {
    try {
      phoneSub = Pebble.subscribeToSource({
        category: 'phone', item: 'phone_state',
        onData: function (env) {
          var p = env && env.instances && env.instances[0] && env.instances[0].properties;
          if (!p) return;
          var lv = num(p.battery_level);
          if (!lv) return;
          var chg = false;
          Object.keys(p).forEach(function (k) { if (/charg/i.test(k) && p[k] && p[k].boolean && p[k].boolean.value) chg = true; });
          phoneBat = { level: lv.value / 100, charging: chg };
          sendPhoneBattery(false);
        },
        onError: function (e) { log('phone state: ' + (e && e.code)); phoneSub = null; useBatteryApi(); }
      });
      return;
    } catch (e) { phoneSub = null; }
  }
  useBatteryApi();
}
function useBatteryApi() {
  try {
    if (!navigator.getBattery) { sendPhoneBattery(true); return; }
    navigator.getBattery().then(function (b) {
      phoneBat = b;
      b.addEventListener('levelchange', function () { sendPhoneBattery(false); });
      b.addEventListener('chargingchange', function () { sendPhoneBattery(false); });
      sendPhoneBattery(true);
    }, function () { sendPhoneBattery(true); });
  } catch (e) { sendPhoneBattery(true); }
}

// A city as the watch stores it (WorldCity in main.c), 28 bytes, little-endian: code[4], name[12],
// latitude and longitude x100, offset now and after the next daylight-saving change (int16), when that is (int32).
function cityBytes(id) {
  var z = tz.zone(id), info = tz.zoneInfo(id, Date.now()), bytes = [], next = info.next | 0;
  for (var c = 0; c < 4; c++) bytes.push(c < 3 && c < id.length ? id.charCodeAt(c) & 127 : 0);
  for (var k = 0; k < 12; k++) bytes.push(k < z.name.length && k < 11 ? z.name.charCodeAt(k) & 127 : 0);
  [z.lat * 100, z.lon * 100, info.off, info.off2].forEach(function (v) {
    v = Math.round(v);
    bytes.push(v & 255, (v >> 8) & 255);
  });
  return bytes.concat([next & 255, (next >>> 8) & 255, (next >>> 16) & 255, (next >>> 24) & 255]);
}

// World clocks: up to six cities, each with its offset now, its next daylight-saving change and the offset after.
function sendWorld(s) {
  var ids = [s.WORLD1, s.WORLD2, s.WORLD3, s.WORLD4, s.WORLD5, s.WORLD6];
  var defs = ['LON', 'NYC', 'LAX', 'TYO', 'SYD', 'DXB'];
  var bytes = [];
  for (var i = 0; i < 6; i++) {
    var id = ids[i] === undefined ? defs[i] : ids[i];
    if (id && tz.zone(id)) bytes = bytes.concat(cityBytes(id));
  }
  send({ WORLD: bytes.length ? bytes : [0] });
  sendCasio();
}

// The original Casio world-time cities, for the world screen and its map dots: two messages of up to 25.
function sendCasio() {
  var ids = tz.casio;
  for (var start = 0; start < ids.length; start += 25) {
    var bytes = [start, ids.length];
    for (var i = start; i < ids.length && i < start + 25; i++) {
      bytes = bytes.concat(cityBytes(ids[i]));
    }
    send({ CASIO: bytes });
  }
}

// Cloud cover: a world grid of 36 x 14 points (10 degrees apart), current cloud % from Open-Meteo,
// every 6 hours while the setting is on. It asks for the whole world, never for your location.
var CLOUD_KEY = 'clouds', CLOUD_MS = 6 * 3600 * 1000;
var cloudsAsked = false;   // a request is on its way: starting up asks twice (settings, then location)
function updateClouds() {
  if (cloudsAsked) return;
  var s = settings();
  if (!(s.CLOUDS === true || s.CLOUDS === 1 || s.CLOUDS === '1')) return;
  var cache = null;
  try { cache = JSON.parse(localStorage.getItem(CLOUD_KEY)); } catch (e) {}
  if (cache && Array.isArray(cache.grid) && cache.grid.length === 504 && Date.now() - cache.at < CLOUD_MS) {
    send({ CLOUD_GRID: cache.grid });
    return;
  }
  var la = [], lo = [];
  for (var r = 0; r < 14; r++) for (var c = 0; c < 36; c++) { la.push(75 - 10 * r); lo.push(-175 + 10 * c); }
  var url = 'https://api.open-meteo.com/v1/forecast?latitude=' + la.join(',') + '&longitude=' + lo.join(',') +
    '&current=cloud_cover&cell_selection=nearest';
  cloudsAsked = true;
  getText(url, function (txt) {
    cloudsAsked = false;
    var d = JSON.parse(txt);
    if (!Array.isArray(d) || d.length !== 504) { log('clouds: unexpected reply'); return; }
    var grid = d.map(function (p) {
      var v = p && p.current && p.current.cloud_cover;
      return isFinite(v) ? Math.max(0, Math.min(255, Math.round(v * 2.55))) : 0;
    });
    localStorage.setItem(CLOUD_KEY, JSON.stringify({ at: Date.now(), grid: grid }));
    send({ CLOUD_GRID: grid });
  }, function (why) { cloudsAsked = false; log('clouds: ' + why); });
}

function sendSettings() {
  var s = settings(), msg = {};
  // The old "Join neighbouring pop-ups" switch became Box size: Joined (0.6.8).
  if (s.POP_JOIN === true || s.POP_JOIN === 1 || s.POP_JOIN === '1') { if (s.POP_BOX === undefined || s.POP_BOX === '') s.POP_BOX = '2'; }
  ['COMPASS', 'COMPASS_SECS', 'MAP_STYLE', 'MAP_PROJ', 'MAP_BORDER', 'MAP_ROUND', 'RELIEF', 'SNOW', 'TWILIGHT_LINE',
    'ROW1', 'ROW2', 'ROW3', 'ROW4', 'POS_MAP', 'POS_TIME', 'TLA', 'TLB', 'TIDE_GRAPH', 'NIGHT', 'CLOUDS', 'CLOUD_STYLE', 'BIG_MAP', 'WROW1', 'WROW2', 'WROW3',
    'G_TAPMAP', 'G_TAPTIME', 'G_UP', 'G_DOWN', 'G_LEFT', 'G_RIGHT', 'TAP_ROWS', 'VIEW_SECS', 'VIEW_LIGHT', 'FLICK1', 'FEELS', 'CLOCK24', 'UNITS', 'SUN_MID', 'HOUR_BUZZ', 'STATUS_X', 'APP_START', 'APP_QUIT', 'CROSS', 'VIBE_BT', 'STEP_GOAL', 'SLEEP_GOAL', 'DATE_L', 'DATE_R', 'BIG_STATUS', 'POP_ORDER', 'POP_STYLE', 'POP_BOX', 'POP_CORNER', 'ICON_STYLE', 'BOX_COL', 'BOX_SUN', 'BOX_INK', 'WZONE', 'GREY_LBL', 'TIDE_HTS', 'HEALTH_CHART', 'WIND_UNIT', 'PRESS_UNIT', 'DAY_FMT', 'BUZZ_LEN', 'BUZZ_SPEED', 'CHIME_TUNE', 'CHIME_VOL', 'FACE_COL', 'FACE_INK'].forEach(function (k) {
    if (s[k] === undefined || s[k] === '') return;
    var v = s[k];
    if (typeof v === 'boolean') v = v ? 1 : 0;
    msg[k] = k === 'SLEEP_GOAL' ? Math.round((parseFloat(v) || 8) * 60) : (parseInt(v, 10) || 0);   // sleep: hours in, minutes out
  });
  var cr = [], dflt = [1, 5, 7, 6, 9, 10, 11, 12, 13, 17, 14, 0, 18, 8, 16, 0];   // custom rows: 16 bytes, row by row
  for (var r = 1; r <= 4; r++) for (var k = 1; k <= 4; k++) {
    var v = s['CR' + r + k];
    cr.push(v === undefined || v === '' ? dflt[cr.length] : (parseInt(v, 10) || 0));
  }
  msg.CUSTOM = cr;
  var cd = /^(\d{4})-(\d{2})-(\d{2})$/.exec(typeof s.CD_DATE === 'string' ? s.CD_DATE : '');   // countdown: yyyymmdd, 0 none
  msg.CD_DATE = cd ? parseInt(cd[1] + cd[2] + cd[3], 10) : 0;
  msg.CD_NAME = (typeof s.CD_NAME === 'string' && s.CD_NAME.trim() ? s.CD_NAME.trim() : 'DAYS').toUpperCase().replace(/[^ -~]/g, '').slice(0, 7);
  msg.CORNERS = [1, 2, 3, 4].map(function (i) { return parseInt(s['CORNER' + i], 10) || 0; });
  msg.OCEAN = [1, 2, 3].map(function (i) { return parseInt(s['OCEAN' + i], 10) || 0; });
  msg.MAP_ITEMS = [1, 2, 3, 4, 5, 6, 7, 8].map(function (i) { return parseInt(s['MAP_ITEM' + i], 10) || 0; });
  var z = tz.zoneInfo(typeof s.SECOND_TZ === 'string' ? s.SECOND_TZ : 'UTC', Date.now());
  msg.SECOND_OFF = z.off; msg.SECOND_OFF2 = z.off2; msg.SECOND_NEXT = z.next;
  // Two messages: all of it in one came close to the watch's 1024-byte inbox and could be refused.
  var keys = Object.keys(msg), half = Math.ceil(keys.length / 2), a = {}, b = {};
  keys.forEach(function (k, i) { (i < half ? a : b)[k] = msg[k]; });
  send(a);
  send(b);
  sendWorld(s);
  watchPhoneBattery();
  updateClouds();
}

// ---------------------------------------------------------------- magnetic model updates
// The World Magnetic Model is replaced every five years (WMM2025 runs to 2030). The newest official
// coefficient file is kept in this project's repository as data/WMM.COF; the phone checks it about once
// a month and uses it if it's newer than the built-in model. No key, and nothing about you is sent.
var WMM_URL = 'https://raw.githubusercontent.com/882352340891237/last-light/main/data/WMM.COF';
var WMM_KEY = 'wmm';   // cached {at, text}
function loadMagneticModel() {
  var c = null;
  try { c = JSON.parse(localStorage.getItem(WMM_KEY)); } catch (e) {}
  if (c && c.text) wmm.setModel(c.text);   // a cached newer model, if any
  if (c && Date.now() - c.at < 30 * 24 * 3600 * 1000) return;
  var xhr = new XMLHttpRequest();
  xhr.onload = function () {
    var text = xhr.status === 200 ? xhr.responseText : '';
    var epoch = parseFloat(text);
    var keep = epoch > wmm.modelEpoch() && wmm.setModel(text) ? text : (c && c.text) || '';
    localStorage.setItem(WMM_KEY, JSON.stringify({ at: Date.now(), text: keep }));
  };
  xhr.onerror = function () {};
  xhr.open('GET', WMM_URL);
  xhr.send();
}

// App grid (companion app only): the Pebble app's Watch State plugin lists the apps in your locker
// (watch/app, needs ReadApps) and opens one (launch_app, needs LaunchApps).
var WATCH_STATE = '00000000-0000-0000-0001-000000000007';
function lockerApps() { try { return JSON.parse(localStorage.getItem('ll-apps')) || []; } catch (e) { return []; } }
// With nothing picked, the grid takes the first nine watch apps in the order the Pebble app lists them
// (meant to match the watch's app menu; untested on a real phone, see the logged order).
function defaultGrid(apps) {
  return apps.filter(function (a) { return a.type === 'watchapp' && !/^Last Light/.test(a.name); }).slice(0, 9);
}
// Last Light's own screens can sit on the grid too, mixed with other apps: their pick is 'll:<action number>'.
var LL_SCREENS = [[3, 'World time'], [4, 'Sun and moon'], [12, 'Sky'], [16, 'Sky map'], [5, 'Weather'], [7, 'Tides'], [6, 'Health'],
  [8, 'Calendar'], [1, 'Weeks'], [2, 'Compass'], [10, 'Big compass'], [14, 'Stopwatch', 'Stop watch'], [15, 'Timer'], [13, 'Feel time']];
function gridApps() {   // the nine picked on the settings page, or the default nine
  var s = settings(), apps = lockerApps(), byId = {}, out = [];
  apps.forEach(function (a) { byId[a.id] = a; });
  // v[2]: a shorter name that wraps well on a tile
  LL_SCREENS.forEach(function (v) { byId['ll:' + v[0]] = { id: 'll:' + v[0], name: v[2] || v[1], view: v[0] }; });
  for (var i = 1; i <= 9; i++) { var id = s['APP' + i]; out.push(id && byId[id] ? byId[id] : null); }
  if (!out.some(function (a) { return a; })) out = defaultGrid(apps);
  return out;
}
function sendGrid() {
  if (!IS_APP) return;
  var names = gridApps().map(function (a) {   // a Last Light screen goes as '#<action><name>', which the watch opens itself
    if (!a) return '';
    return a.view ? '#' + a.view + a.name.slice(0, 12) : a.name.replace(/[|#]/g, '/').slice(0, 15);
  });
  while (names.length < 9) names.push('');
  send({ LAUNCH_NAMES: names.join('|') });
}
function watchLocker() {
  if (!IS_APP || !Pebble.subscribeToSource) return;
  try {
    Pebble.subscribeToSource({
      category: 'watch', item: 'app',
      onData: function (env) {
        var list = (env.instances || []).map(function (i) {
          var p = i.properties || {};
          return { id: i.instanceId, name: (p.name && p.name.shortText && p.name.shortText.text) || '?', type: (p.type && p.type.shortText && p.type.shortText.text) || '' };
        });
        localStorage.setItem('ll-apps', JSON.stringify(list));
        log('app list order: ' + list.map(function (a) { return a.name + ' (' + a.type + ')'; }).join(', '));
        sendGrid();
      },
      onError: function (err) { log('app list: ' + (err && err.code)); }
    });
  } catch (e) { log('app list: ' + e); }
}
function launchGrid(i) {
  var a = gridApps()[i];
  if (!a || a.view || !Pebble.invokeAction) return;
  Pebble.invokeAction({ plugin: WATCH_STATE, action: 'launch_app', args: { uuid: a.id, instanceId: a.id } })
    .then(function (r) { log('launch ' + a.name + (r && r.ok ? ' ok' : ' failed: ' + (r && r.code))); },
          function (e) { log('launch failed: ' + e); });
}

// The preset schedule: switch when the rule that matches changes (time of day, at work or home, near the coast).
function checkSchedule() {
  try {
    var here = isFinite(lastLat) ? [lastLat, lastLon] : null, seaKm = NaN, cache = null;
    try { cache = JSON.parse(localStorage.getItem(TIDE_KEY)); } catch (e) {}
    if (here && cache && cache.sea) seaKm = distKm(here[0], here[1], cache.sea[0], cache.sea[1]);
    var out = presets.tick(settings(), new Date(), here, seaKm, distKm);
    if (out) { saveSettings(out); log('schedule: preset ' + out.PRESET_ACTIVE); sendSettings(); }
  } catch (e) { log('schedule: ' + e); }
}

Pebble.addEventListener('ready', function () {
  log('ready');
  try { loadMagneticModel(); } catch (e) { log('magnetic model check skipped'); }
  try { migrateSettings(); } catch (e) { log('settings migration skipped'); }
  subscribeWeather();
  sendSettings();   // the watch's HELLO can arrive before this script is ready, so send everything once here too
  refreshAll();
  // heartbeat: only while the plugin has delivered within 2 hours, so the watch can grey out old weather
  setInterval(function () {
    if (weather && Date.now() - weatherAt < 2 * 3600 * 1000) { weather.WX_TIME = Math.floor(Date.now() / 1000); send(weather); }
  }, 30 * 60 * 1000);
  setInterval(function () { refreshAll(false); if (phoneBat) sendPhoneBattery(false); }, 60 * 60 * 1000);   // phone time left drifts
  setInterval(sampleAltitude, 10 * 60 * 1000);   // often enough to count a day's climbing
  setInterval(sendSettings, 24 * 60 * 60 * 1000);   // keeps the second time zone's next daylight-saving change ahead
  setInterval(checkSchedule, 60 * 1000);
  checkSchedule();
  watchLocker();
});

Pebble.addEventListener('appmessage', function (e) {
  if (e.payload && e.payload.LAUNCH_GO !== undefined) { launchGrid(e.payload.LAUNCH_GO); return; }
  if (e.payload && e.payload.HELLO !== undefined) {
    sendSettings();
    sendGrid();
    if (weather) send(weather);
    refreshAll(false);
  }
});

Pebble.addEventListener('showConfiguration', function () {
  var s = settings();
  var apps = lockerApps().slice().sort(function (a, b) { return a.name.localeCompare(b.name); });
  var appList = clay.config.APP_OPTIONS;   // Clay's own copies of the lists: the selects on the page share them
  appList.length = 0;
  appList.push({ label: 'Empty', value: '' });
  LL_SCREENS.forEach(function (v) { appList.push({ label: 'Last Light: ' + v[1], value: 'll:' + v[0] }); });
  apps.forEach(function (a) { appList.push({ label: a.name + (a.type === 'watchface' ? ' (face)' : ''), value: a.id }); });
  // Nothing picked for the app grid yet: fill the page with the nine it shows by default, so they can be changed.
  var picked = false;
  for (var g = 1; g <= 9; g++) if (s['APP' + g]) picked = true;
  if (!picked && IS_APP) {
    defaultGrid(lockerApps()).forEach(function (a, k) { s['APP' + (k + 1)] = a.id; });
    saveSettings(s);
  }
  clay.config.PRESETS.forEach(function (o, i) {
    var nm = s['PRESET_NAME' + (i + 1)];
    o.label = (i + 1) + ': ' + (typeof nm === 'string' && nm.trim() ? nm.trim().slice(0, 20) : presets.names[i]);
  });
  clay.meta.userData = { lists: clayLists, watch: require('./preview'), pics: require('./pics'),
    offs: tz.options.map(function (o) { return tz.zoneInfo(o.value, 1797900720000).off; }),   // at the preview's sample moment
    snaps: presets.load().snaps, starts: presets.starts, names: presets.names, isApp: IS_APP };
  if (IS_APP) send({ CFG_OPEN: 1 });   // keeps the watch app open: its auto-quit would close this page too
  Pebble.openURL(clay.generateUrl());
});

Pebble.addEventListener('webviewclosed', function (e) {
  if (IS_APP) send({ CFG_OPEN: 0 });
  if (!e || !e.response) return;
  try { clay.getSettings(e.response); } catch (err) { log('settings not saved: ' + err); return; }   // also stores clay-settings
  if (settings().RESET) {   // back to the defaults: keep only the markers that stop old migrations re-running
    saveSettings({ DEFAULTS_V4: true, DEFAULTS_V6: true });
    presets.reset();
    send({ RESET: 1 });
    log('settings reset to defaults');
  }
  try {   // presets: keep this one, save places, switch if another was picked
    var here = isFinite(lastLat) ? [lastLat, lastLon] : null;
    saveSettings(presets.afterSave(settings(), here));
  } catch (err) { log('presets: ' + err); }
  sendSettings();
  checkSchedule();   // a schedule just turned on (or changed) applies straight away, not at the next minute's check
  sendGrid();
  refreshAll(true);
  log('settings saved');
});
