// Tests for the phone side (src/pkjs/index.js) with a made-up phone. Run after `pebble build`: node tests/phone.js
var assert = require('assert'), fs = require('fs'), path = require('path');
var SRC = path.join(__dirname, '../src/pkjs/');

// Loads index.js with a scripted phone: what is stored, where it is, and what each web address answers.
function phone(opt) {
  var store = opt.store || {}, events = {}, p = { store: store, sent: [], urls: [], events: events, weather: null, timers: [] };
  function fire(name, e) { (events[name] || []).forEach(function (f) { f(e || {}); }); }
  var Pebble = {
    addEventListener: function (n, f) { (events[n] = events[n] || []).push(f); },
    sendAppMessage: function (m, ok) { p.sent.push(m); ok(); },
    subscribeToSource: opt.noPlugin ? undefined : function (q) { if (q.category === 'weather') p.weather = q.onData; return 1; },
    openURL: function () {}
  };
  var storage = {
    getItem: function (k) { return k in store ? store[k] : null; },
    setItem: function (k, v) { store[k] = String(v); }, removeItem: function (k) { delete store[k]; }
  };
  var nav = { geolocation: { getCurrentPosition: function (ok, fail) {
    if (opt.at) ok({ coords: { latitude: opt.at[0], longitude: opt.at[1], altitude: null } }); else fail({ code: 1 });
  } } };
  function XHR() {}
  XHR.prototype.open = function (m, u) { this.url = u; p.urls.push(u); };
  XHR.prototype.send = function () { this.onerror(); };   // no internet
  function Clay(config) { this.config = JSON.parse(JSON.stringify(config)); }
  function req(name) { return name === '@rebble/clay' ? Clay : require(name.charAt(0) === '.' ? path.join(SRC, name) : name); }
  new Function('require', 'module', 'Pebble', 'localStorage', 'navigator', 'XMLHttpRequest', 'setInterval', 'setTimeout', 'console',
    fs.readFileSync(SRC + 'index.js', 'utf8'))(req, {}, Pebble, storage, nav, XHR, function () {}, function (f, ms) { p.timers.push([f, ms]); }, { log: function () {} });
  global.localStorage = storage;   // presets.js reads the global one
  p.fire = fire;
  p.last = function (key) { var v; p.sent.forEach(function (m) { if (m[key] !== undefined) v = m[key]; }); return v; };
  fire('ready');
  return p;
}
function typed(lat, lon) {   // where the watch is told it is, with this typed on the settings page
  var p = phone({ at: [10, 20], store: { 'clay-settings': JSON.stringify({ LOC_MODE: '1', LOC_LAT: lat, LOC_LON: lon }) } });
  return [p.last('LAT') / 1e4, p.last('LON') / 1e4];
}

var tests = {
  'typed coordinates': function () {
    assert.deepStrictEqual(typed('-51.69', '-57.85'), [-51.69, -57.85]);
    assert.deepStrictEqual(typed('51,48', '-0,01'), [51.48, -0.01]);          // decimal comma
    assert.deepStrictEqual(typed('51.48 N', '0.01 W'), [51.48, -0.01]);
    assert.deepStrictEqual(typed('51.69\u00b0 S', '57.85\u00b0w'), [-51.69, -57.85]);
    assert.deepStrictEqual(typed('\u221251.69', '57'), [-51.69, 57]);         // a real minus sign
    [['', ''], ['51 28 40', '0'], ['91', '0'], ['12', '181'], ['here', '1']].forEach(function (v) {
      assert.deepStrictEqual(typed(v[0], v[1]), [10, 20], v.join('/'));       // can't be read: the phone's own location
    });
  },
  'hourly temperatures keep whole degrees F': function () {
    var p = phone({ at: [10, 20] }), f = [];
    for (var i = 0; i < 48; i++) f.push(i * 3 - 20);                          // -20 to 121 F
    p.weather({ instances: [{ properties: { hourly_temperature: { series: { start: 1797897600, stepSec: 3600, numericValue: { unit: '\u00b0F', values: f } } } } }] });
    var b = p.last('WX_HOURLY');
    f.forEach(function (want, i) { var c2 = b[4 + i] << 24 >> 24; assert.strictEqual(Math.round((c2 * 9 + 320) / 10), want); });
  },
  'first start with no location, internet or plugin': function () {
    var p = phone({ noPlugin: true });
    assert.strictEqual(p.last('LAT'), undefined);
    assert.ok(p.last('CUSTOM') && p.last('WORLD').length === 6 * 28);
    assert.strictEqual(p.last('PHONE_BAT'), -1);
  },
  'location allowed a minute after the first start': function () {
    var opt = { noPlugin: true }, p = phone(opt), again = p.timers.filter(function (t) { return t[1] === 60000; });
    opt.at = [51.48, -0.01];
    again.forEach(function (t) { t[0](); });
    assert.strictEqual(p.last('LAT'), 514800);
  },
  'a scheduled preset without a newer setting gets its default': function () {
    var page = { PRESET_ACTIVE: '1', SCHED_ON: true, R1_WHEN: '1', R1_PRESET: '2', BOX_COL: '4', ROW1: '3' };
    var p = phone({ store: { 'clay-settings': JSON.stringify(page), 'll-presets': JSON.stringify({ active: 1, snaps: { 2: { ROW1: '5' } } }) } });
    assert.strictEqual(p.last('ROW1'), 5);
    assert.strictEqual(p.last('BOX_COL'), 0);
  },
  'preset schedule goes back when a rule ends': function () {
    var mem = {}, presets = require(SRC + 'presets'), page = { ROW1: '1', PRESET_ACTIVE: '1', SCHED_ON: true, R1_WHEN: '2', R1_PRESET: '2', R1_FROM: '08:30', R1_TO: '17:00' };
    global.localStorage = { getItem: function (k) { return mem[k] || null; }, setItem: function (k, v) { mem[k] = v; } };
    function at(h, by) { var out = presets.tick(page, new Date(2027, 0, 6, h), null, NaN, null); if (out) page = out; assert.strictEqual(page.PRESET_ACTIVE, by, h + ':00'); }
    at(7, '1'); at(9, '2'); at(16, '2'); at(17, '1'); at(20, '1');
    assert.strictEqual(page.ROW1, '1');
    at(9, '2');
    page.PRESET_ACTIVE = '3'; page = presets.afterSave(page, null);           // picked by hand during the rule: stays
    at(12, '3'); at(18, '3');
    at(9, '2'); page.SCHED_ON = false; at(18, '2');                           // schedule turned off: nothing moves
  }
};
Object.keys(tests).forEach(function (n) { tests[n](); console.log('ok  ' + n); });
