// Tests for the phone side (src/pkjs/index.js) with a made-up phone. Run after `pebble build`: node tests/phone.js
var assert = require('assert'), fs = require('fs'), path = require('path');
var SRC = path.join(__dirname, '../src/pkjs/');

// Loads index.js with a scripted phone: what is stored, where it is, and what each web address answers.
function phone(opt) {
  var store = opt.store || {}, events = {}, p = { pushed: [], store: store, sent: [], urls: [], events: events, weather: null, timers: [] };
  function fire(name, e) { (events[name] || []).forEach(function (f) { f(e || {}); }); }
  var Pebble = {
    addEventListener: function (n, f) { (events[n] = events[n] || []).push(f); },
    sendAppMessage: function (m, ok, fail) { if (p.watchAway) { fail(); return; } p.sent.push(m); ok(); },
    sendConfigMessage: function (m) { p.pushed.push(m); },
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
  Clay.prototype.getSettings = function (response) {   // stores the values, as the real one does
    var got = JSON.parse(response), flat = {};
    Object.keys(got).forEach(function (k) { flat[k] = got[k].value; });
    store['clay-settings'] = JSON.stringify(flat);
  };
  function req(name) { return name === '@rebble/clay' ? Clay : require(name.charAt(0) === '.' ? path.join(SRC, name) : name); }
  new Function('require', 'module', 'Pebble', 'localStorage', 'navigator', 'XMLHttpRequest', 'setInterval', 'setTimeout', 'console',
    fs.readFileSync(SRC + 'index.js', 'utf8'))(req, {}, Pebble, storage, nav, XHR, function () {}, function (f, ms) { p.timers.push([f, ms]); }, { log: function () {} });
  p.live = function (msg) { var reply; fire('configmessage', { data: msg, respond: function (r) { reply = r; } }); return reply; };   // what the open settings page says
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
  },
  'live settings: only what changed is sent, and a watch out of reach gets it later': function () {
    var p = phone({ store: { 'clay-settings': JSON.stringify({ PRESET_ACTIVE: '1', ROW1: '1', ROW2: '2' }) } }), n;
    function change(values) {
      var page = {};
      Object.keys(values).forEach(function (k) { page[k] = { value: values[k] }; });
      return p.live({ type: 'settings', response: JSON.stringify(page) });
    }
    assert.ok(p.live({ type: 'open' }).ok);
    n = p.sent.length;
    assert.ok(change({ PRESET_ACTIVE: '1', ROW1: '3', ROW2: '2' }).ok);
    assert.deepStrictEqual(p.sent.slice(n), [{ ROW1: 3 }]);
    assert.deepStrictEqual(p.pushed.pop(), { type: 'watch', ok: true });
    assert.strictEqual(JSON.parse(p.store['clay-settings']).ROW1, '3');
    p.watchAway = true;
    change({ PRESET_ACTIVE: '1', ROW1: '4', ROW2: '2' });
    for (var tries = 0; tries < 4; tries++) p.timers.pop()[0]();                // each try again after a refused message
    assert.deepStrictEqual(p.pushed.pop(), { type: 'watch', ok: false });
    p.watchAway = false; n = p.sent.length;
    p.live({ type: 'open' });                                                  // the page's next sign of life
    assert.deepStrictEqual(p.sent.slice(n), [{ ROW1: 4 }]);
    assert.ok(p.live({ type: 'settings', response: 'not json' }).error);
    assert.strictEqual(JSON.parse(p.store['clay-settings']).ROW1, '4');
  },
  'the schedule waits while the settings page is open': function () {
    var p = phone({ store: { 'clay-settings': JSON.stringify({ PRESET_ACTIVE: '1' }) } }), active = function () { return JSON.parse(p.store['clay-settings']).PRESET_ACTIVE; };
    p.live({ type: 'settings', response: JSON.stringify({ PRESET_ACTIVE: { value: '1' }, SCHED_ON: { value: true }, R1_WHEN: { value: '1' }, R1_PRESET: { value: '2' } }) });
    assert.strictEqual(active(), '1');
    p.live({ type: 'closed' });
    assert.strictEqual(active(), '2');
  },
  'backup codes': function () {
    var backup = require(SRC + 'backup'), codec = backup.makeCodec(backup.table), first = {}, setup, code, i;
    // The table gives old codes their meaning: if this fails, put the table back as it was.
    assert.strictEqual(require('crypto').createHash('sha256').update(JSON.stringify(backup.table)).digest('hex').slice(0, 16), '5b6dc6534634b7da');
    backup.table.forEach(function (pair) { first[pair[0]] = pair[1]; });
    first.ROW1 = '9'; first.CLOUDS = true; first.NEW_SETTING = '5';
    setup = { active: 2, shared: { PRESET_NAME1: 'Caf\u00e9 \u4e16' }, presets: { 1: first, 3: { ROW1: '2', NEW_SETTING: '5' } } };
    code = codec.encode(setup);
    [code, 'Mine:\n' + code.slice(0, 20) + '\n  ' + code.slice(20) + '\n'].forEach(function (text) {
      var back = codec.decode(text);
      assert.strictEqual(back.active, 2);
      assert.strictEqual(back.shared.PRESET_NAME1, 'Caf\u00e9 \u4e16');
      assert.strictEqual(back.presets[1].ROW1, '9');
      assert.strictEqual(+back.presets[1].CLOUDS, 1);
      assert.strictEqual(back.presets[1].NEW_SETTING, '5');
      assert.strictEqual(back.presets[3].ROW1, '2');
      assert.strictEqual(back.presets[2], undefined);
    });
    setup.plugins = { 200: 'Home: Temperature' };   // plugin readings are named, because ids differ between phones
    assert.strictEqual(codec.decode(codec.encode(setup)).plugins[200], 'Home: Temperature');
    for (i = 0; i < code.length; i++) assert.strictEqual(codec.decode(code.slice(0, i)), null);   // cut off anywhere
    assert.strictEqual(codec.decode(code.replace(/.{5}$/, function (end) { return (end.charAt(0) === 'A' ? 'B' : 'A') + end.slice(1); })), null);
    // A code from the first version must always come back the same.
    assert.strictEqual(codec.decode('LL1-eyJhIjoxLCJzIjp7fSwicCI6W3siNCI6IjkifSwwLDAsMF19xzyw').presets[1].ROW1, '9');
  }
};
Object.keys(tests).forEach(function (n) { tests[n](); console.log('ok  ' + n); });
