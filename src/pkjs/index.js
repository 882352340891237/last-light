var tz = require('./tz');
// Phone side: location, weather (from the Pebble app's weather plugin) and tides (Open-Meteo Marine).
var Clay = require('@rebble/clay');
var clayConfig = require('./config');
var clay = new Clay(clayConfig, null, { autoHandleEvents: false });

var TIDE_KEY = 'tides';            // cached {lat, lon, fetched, list: [{t, hi, level}]}
var MOVE_KM = 20;
var REFETCH_MS = 24 * 3600 * 1000;
var COND = { sun: 0, partly_cloudy: 1, cloudy: 2, light_rain: 3, heavy_rain: 4, light_snow: 5, heavy_snow: 6, rain_and_snow: 7 };

var weather = null;     // last weather message, resent as a heartbeat while the plugin is live
var weatherAt = 0;      // when the plugin last delivered data (ms)
var weatherSub = null;
var lastRefresh = 0, refreshing = false;

function log(m) { console.log('[terminator] ' + m); }

function migrateSettings() {   // version 1 had a row order and a two-week calendar switch
  var s = settings();
  if (s.ROW_ORDER === undefined || s.ROW2 !== undefined) return;
  var ord = [[2, 3, 4], [2, 4, 3], [3, 2, 4], [3, 4, 2], [4, 2, 3], [4, 3, 2]][parseInt(s.ROW_ORDER, 10) || 0] || [2, 3, 4];
  var cal = parseInt(s.CALENDAR, 10) || 0;
  if (cal === 1) ord = [ord[0], 5, 6];
  if (cal === 2) ord = [ord[0], 6, 7];
  s.ROW1 = '1'; s.ROW2 = String(ord[0]); s.ROW3 = String(ord[1]); s.ROW4 = String(ord[2]);
  var u = parseInt(s.UTC_OFFSET, 10) || 0;
  if (u === 0) s.SECOND_TZ = 'UTC';
  delete s.ROW_ORDER; delete s.CALENDAR; delete s.UTC_OFFSET;
  localStorage.setItem('clay-settings', JSON.stringify(s));
}

function settings() {
  try { return JSON.parse(localStorage.getItem('clay-settings')) || {}; } catch (e) { return {}; }
}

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
function distKm(a, b, c, d) {
  var r = Math.PI / 180, x = (((d - b + 540) % 360) - 180) * r * Math.cos((a + c) / 2 * r), y = (c - a) * r;
  return Math.sqrt(x * x + y * y) * 6371;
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
  var list = cache.list.filter(function (e) { return e.t > now - 3600; }).slice(0, 28);
  var bytes = [], kinds = 0;
  list.forEach(function (e, i) {
    for (var k = 0; k < 4; k++) bytes.push((e.t >>> (8 * k)) & 255);
    if (e.hi) kinds |= (1 << i);
  });
  send({ TIDE_TIMES: bytes, TIDE_KINDS: kinds | 0 });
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

function fetchTides(lat, lon, onDone) {
  var pts = tideCandidates(lat, lon);
  var url = 'https://marine-api.open-meteo.com/v1/marine?latitude=' + pts.map(function (p) { return (Math.round(p[0] * 20) / 20).toFixed(2); }).join(',') +
    '&longitude=' + pts.map(function (p) { return (Math.round(p[1] * 20) / 20).toFixed(2); }).join(',') +
    '&minutely_15=sea_level_height_msl&hourly=sea_level_height_msl&forecast_days=8&timeformat=unixtime&timezone=GMT&cell_selection=sea';
  var xhr = new XMLHttpRequest();
  xhr.onload = function () {
    try {
      if (xhr.status !== 200) { onDone(false); return; }
      var all = JSON.parse(xhr.responseText);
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
      var cache = { lat: lat, lon: lon, fetched: Date.now(), list: best.list };
      localStorage.setItem(TIDE_KEY, JSON.stringify(cache));
      log('tides: ' + best.list.length + ' turning points');
      sendTides(cache);
      onDone(true);
    } catch (e) { log('tide parse ' + e); onDone(false); }
  };
  xhr.onerror = function () { onDone(false); };
  xhr.open('GET', url);
  xhr.send();
}

function updateTides(lat, lon) {
  var cache = null;
  try { cache = JSON.parse(localStorage.getItem(TIDE_KEY)); } catch (e) {}
  if (cache && (!Array.isArray(cache.list) || !isFinite(cache.lat) || !isFinite(cache.lon) || !isFinite(cache.fetched))) cache = null;
  var moved = !cache || distKm(cache.lat, cache.lon, lat, lon) > MOVE_KM;
  var old = !cache || Date.now() - cache.fetched > REFETCH_MS;
  if (!moved && !old) { sendTides(cache); return; }
  fetchTides(lat, lon, function (ok) {
    if (ok) return;
    if (cache && !moved) sendTides(cache);              // keep the cached week
    else if (cache && moved) send({ TIDE_STALE: 1 });   // they belong to somewhere else now
  });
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
      'wind_direction', 'condition_code'],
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
    send({ LAT: Math.round(lat * 1e4), LON: Math.round(lon * 1e4) }, function () {
      updateTides(lat, lon);
      refreshing = false;
    });
  });
}

// Phone battery for the top-left rows. Uses the web Battery Status API, which the Android app offers;
// on iPhone it is missing, and the watch shows "--".
var phoneBat = null;
function sendPhoneBattery(force) {
  var v = -1;
  if (phoneBat) v = Math.max(0, Math.min(100, Math.round(phoneBat.level * 100))) + (phoneBat.charging ? 128 : 0);
  if (!force && v === sendPhoneBattery.last) return;
  sendPhoneBattery.last = v;
  send({ PHONE_BAT: v });
}
function watchPhoneBattery() {
  var s = settings();
  if (String(s.TL1) !== '1' && String(s.TL2) !== '2') return;   // only when a row shows it
  if (phoneBat) { sendPhoneBattery(true); return; }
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

function sendSettings() {
  var s = settings(), msg = {};
  ['COMPASS', 'COMPASS_SECS', 'MAP_STYLE', 'MAP_PROJ', 'MAP_BORDER', 'MAP_ROUND', 'RELIEF', 'SNOW', 'TWILIGHT_LINE',
    'ROW1', 'ROW2', 'ROW3', 'ROW4', 'SWIPE', 'POS_MAP', 'POS_TIME', 'TL1', 'TL2', 'TIDE_GRAPH', 'FEELS', 'CLOCK24', 'VIBE_BT', 'STEP_GOAL', 'SLEEP_GOAL'].forEach(function (k) {
    if (s[k] === undefined || s[k] === '') return;
    var v = s[k];
    if (typeof v === 'boolean') v = v ? 1 : 0;
    msg[k] = k === 'SLEEP_GOAL' ? Math.round((parseFloat(v) || 8) * 60) : (parseInt(v, 10) || 0);   // sleep: hours in, minutes out
  });
  var z = tz.zoneInfo(typeof s.SECOND_TZ === 'string' ? s.SECOND_TZ : 'UTC', Date.now());
  msg.SECOND_OFF = z.off; msg.SECOND_OFF2 = z.off2; msg.SECOND_NEXT = z.next;
  send(msg);
  watchPhoneBattery();
}

Pebble.addEventListener('ready', function () {
  log('ready');
  try { migrateSettings(); } catch (e) { log('settings migration skipped'); }
  watchPhoneBattery();
  subscribeWeather();
  refreshAll();
  // heartbeat: only while the plugin has delivered within 2 hours, so the watch can grey out old weather
  setInterval(function () {
    if (weather && Date.now() - weatherAt < 2 * 3600 * 1000) { weather.WX_TIME = Math.floor(Date.now() / 1000); send(weather); }
  }, 30 * 60 * 1000);
  setInterval(function () { refreshAll(false); }, 60 * 60 * 1000);
  setInterval(sendSettings, 24 * 60 * 60 * 1000);   // keeps the second time zone's next daylight-saving change ahead
});

Pebble.addEventListener('appmessage', function (e) {
  if (e.payload && e.payload.HELLO !== undefined) {
    sendSettings();
    if (weather) send(weather);
    refreshAll(false);
  }
});

Pebble.addEventListener('showConfiguration', function () {
  Pebble.openURL(clay.generateUrl());
});

Pebble.addEventListener('webviewclosed', function (e) {
  if (!e || !e.response) return;
  try { clay.getSettings(e.response); } catch (err) { log('settings not saved: ' + err); return; }   // also stores clay-settings
  sendSettings();
  refreshAll(true);
  log('settings saved');
});
