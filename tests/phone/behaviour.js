// What the phone script must do, one rule at a time. Run by run.js.
'use strict';
const assert = require('assert');
const path = require('path');
const { startPhone, SOURCE } = require('./fake_phone');
const { plugin, pageAnswer } = require('./scenarios');

function placeSentFor(latitude, longitude) {   // where the watch is told it is, with this typed on the settings page
  const phone = startPhone({ position: [10, 20], store: { 'clay-settings': JSON.stringify({ LOC_MODE: '1', LOC_LAT: latitude, LOC_LON: longitude }) } });
  return [phone.last('LAT') / 1e4, phone.last('LON') / 1e4];
}

module.exports = {
  'typed coordinates': function () {
    assert.deepStrictEqual(placeSentFor('-51.69', '-57.85'), [-51.69, -57.85]);
    assert.deepStrictEqual(placeSentFor('51,48', '-0,01'), [51.48, -0.01]);          // decimal comma
    assert.deepStrictEqual(placeSentFor('51.48 N', '0.01 W'), [51.48, -0.01]);
    assert.deepStrictEqual(placeSentFor('51.69\u00b0 S', '57.85\u00b0w'), [-51.69, -57.85]);
    assert.deepStrictEqual(placeSentFor('\u221251.69', '57'), [-51.69, 57]);         // a real minus sign
    [['', ''], ['51 28 40', '0'], ['91', '0'], ['12', '181'], ['here', '1']].forEach(function (v) {
      assert.deepStrictEqual(placeSentFor(v[0], v[1]), [10, 20], v.join('/'));       // can't be read: the phone's own location
    });
  },
  'hourly temperatures keep whole degrees F': function () {
    const app = plugin(), phone = startPhone({ position: [10, 20], pebble: app.pebble }), fahrenheit = [];
    for (let i = 0; i < 48; i++) fahrenheit.push(i * 3 - 20);               // -20 to 121 F
    phone.run(() => app.subscribed.weather[0].onData({ instances: [{ properties: { hourly_temperature: { series: { start: 1797897600, stepSec: 3600, numericValue: { unit: '\u00b0F', values: fahrenheit } } } } }] }));
    const bytes = phone.last('WX_HOURLY');
    fahrenheit.forEach((want, i) => { const halfDegrees = bytes[4 + i] << 24 >> 24; assert.strictEqual(Math.round((halfDegrees * 9 + 320) / 10), want); });
  },
  'first start with no location, internet or plugin': function () {
    const phone = startPhone({ position: null });
    phone.advance(5);
    assert.strictEqual(phone.last('LAT'), undefined);
    assert.ok(phone.last('CUSTOM') && phone.last('WORLD').length === 6 * 28);
    assert.strictEqual(phone.last('PHONE_BAT'), -1);
  },
  'location allowed a minute after the first start': function () {
    const phone = startPhone({ position: null });
    phone.position = [51.48, -0.01];
    phone.advance(61);
    assert.strictEqual(phone.last('LAT'), 514800);
  },
  'a scheduled preset without a newer setting gets its default': function () {
    const page = { PRESET_ACTIVE: '1', SCHED_ON: true, R1_WHEN: '1', R1_PRESET: '2', BOX_COL: '4', ROW1: '3' };
    const phone = startPhone({ position: null, store: { 'clay-settings': JSON.stringify(page), 'll-presets': JSON.stringify({ active: 1, snaps: { 2: { ROW1: '5' } } }) } });
    assert.strictEqual(phone.last('ROW1'), 5);
    assert.strictEqual(phone.last('BOX_COL'), 0);
  },
  'preset schedule goes back when a rule ends': function () {
    const page = { ROW1: '1', PRESET_ACTIVE: '1', SCHED_ON: true, R1_WHEN: '2', R1_PRESET: '2', R1_FROM: '08:30', R1_TO: '17:00' };
    const phone = startPhone({ position: null, now: Date.UTC(2027, 0, 6, 7), store: { 'clay-settings': JSON.stringify(page) } });
    const at = (hour, preset) => { phone.advance((Date.UTC(2027, 0, 6, hour, 1) - phone.now) / 1000); assert.strictEqual(phone.settings().PRESET_ACTIVE, preset, hour + ':01'); };
    const save = (changes) => phone.fire('webviewclosed', { response: pageAnswer(Object.assign(phone.settings(), changes)) });
    at(7, '1'); at(9, '2'); at(16, '2'); at(17, '1'); at(20, '1');
    assert.strictEqual(phone.settings().ROW1, '1');
    at(24 + 9, '2');
    save({ PRESET_ACTIVE: '3' });                                           // picked by hand during the rule: stays
    at(24 + 12, '3'); at(24 + 18, '3');
    at(48 + 9, '2'); save({ SCHED_ON: false }); at(48 + 18, '2');           // schedule turned off: nothing moves
  },
  'every setting on the page reaches the watch': function () {
    const config = require(path.join(SOURCE, 'config')), values = {};
    // These work on the phone, or go to the watch in another form.
    const other = /^(PRESET_|SCHED_|R\d_|SAVE_|LOC_|HOL_|WORLD\d|APP\d|CR\d\d|MAP_ITEM\d|CD_|SECOND_TZ|PAGE_MINI|RESET)/;
    config.forEach((section) => (section.items || []).forEach((item) => {
      if (item.messageKey && !other.test(item.messageKey)) values[item.messageKey] = item.defaultValue;
    }));
    const phone = startPhone({ position: null, store: { 'clay-settings': JSON.stringify(values) } });
    phone.advance(5);
    assert.deepStrictEqual(Object.keys(values).filter((name) => phone.last(name) === undefined), []);
  },
  'requests are the same for everyone in the same 1 km cell': function () {
    const requests = (position) => { const phone = startPhone({ position }); phone.advance(5); return phone.log.filter((line) => line.startsWith('GET ')); };
    // the last cell is one where the tide station closest to each corner is another one
    [[[51.5005, -0.1190], [51.5095, -0.1270]], [[-51.6999, -57.8501], [-51.6901, -57.8590]], [[40.7905, -73.9570], [40.7995, -73.9450]]].forEach((cell) => {
      assert.ok(requests(cell[0]).length > 4);
      assert.deepStrictEqual(requests(cell[0]), requests(cell[1]));
    });
  },
  'the phone battery is sent when anything shows it': function () {
    const nowhere = { TLA: '0', TLB: '1', STATUS_X: '1' };
    const isSent = (changes) => {
      const phone = startPhone({ position: null, store: { 'clay-settings': JSON.stringify(Object.assign({}, nowhere, changes)) } });
      phone.advance(5);
      return phone.last('PHONE_BAT') !== undefined;
    };
    assert.strictEqual(isSent({}), false);
    [{ TLA: '2' }, { STATUS_X: '0' }, { CR23: '3' }, { MAP_ITEM8: '4' }, { DATE_L: '103' }, { DATE_R: '104' }].forEach((changes) => {
      assert.ok(isSent(changes), JSON.stringify(changes));
    });
  },
  'live settings: only what changed is sent, and a watch out of reach gets it later': function () {
    const phone = startPhone({ position: null, store: { 'clay-settings': JSON.stringify({ PRESET_ACTIVE: '1', ROW1: '1', ROW2: '2' }) } });
    const change = (values) => phone.askPage({ type: 'settings', response: pageAnswer(values) });
    phone.advance(5);
    assert.ok(phone.askPage({ type: 'open' }).ok);
    let before = phone.messages().length;
    assert.ok(change({ PRESET_ACTIVE: '1', ROW1: '3', ROW2: '2' }).ok);
    assert.deepStrictEqual(phone.messages().slice(before), [{ ROW1: 3 }]);
    assert.ok(phone.log.includes('page {"type":"watch","ok":true}'));
    assert.strictEqual(phone.settings().ROW1, '3');
    phone.watchAway = true;
    change({ PRESET_ACTIVE: '1', ROW1: '4', ROW2: '2' });
    phone.advance(10);                                                      // it tries again a few times, then gives up
    assert.ok(phone.log.includes('page {"type":"watch","ok":false}'));
    phone.watchAway = false;
    before = phone.messages().length;
    phone.askPage({ type: 'open' });                                        // the page's next sign of life
    assert.deepStrictEqual(phone.messages().slice(before), [{ ROW1: 4 }]);
    assert.ok(phone.askPage({ type: 'settings', response: 'not json' }).error);
    assert.strictEqual(phone.settings().ROW1, '4');
  },
  'a reset reaches a watch that was out of reach, before the settings': function () {
    const phone = startPhone({ position: null, store: { 'clay-settings': JSON.stringify({ PRESET_ACTIVE: '1', ROW1: '9' }) } });
    phone.advance(5);
    phone.watchAway = true;
    phone.askPage({ type: 'settings', response: pageAnswer({ PRESET_ACTIVE: '1', ROW1: '9', RESET: true }) });
    phone.askPage({ type: 'closed' });
    phone.advance(60);
    phone.watchAway = false;
    const before = phone.messages().length;
    phone.fire('appmessage', { payload: { HELLO: 1 } });
    phone.advance(5);
    phone.fire('appmessage', { payload: { HELLO: 1 } });
    phone.advance(5);
    const names = phone.messages().slice(before).map((message) => Object.keys(message)[0]);
    assert.strictEqual(names[0], 'RESET');
    assert.strictEqual(names.filter((name) => name === 'RESET').length, 1);
  },
  'a new place typed while the last one is being looked up is used': function () {
    const answers = [], navigator = { geolocation: { getCurrentPosition: (found) => answers.push(found) } };
    const phone = startPhone({ navigator, store: { 'clay-settings': JSON.stringify({ PRESET_ACTIVE: '1' }) } });
    phone.askPage({ type: 'settings', response: pageAnswer({ PRESET_ACTIVE: '1', LOC_MODE: '1', LOC_LAT: '-51.69', LOC_LON: '-57.85' }) });
    phone.run(() => answers[0]({ coords: { latitude: 51.5, longitude: -0.12, altitude: null } }));
    phone.advance(5);
    assert.strictEqual(phone.last('LAT'), -516900);
  },
  'closing the page without an answer still sends what the watch missed': function () {
    const phone = startPhone({ position: null, store: { 'clay-settings': JSON.stringify({ PRESET_ACTIVE: '1', ROW1: '1' }) } });
    phone.advance(5);
    phone.watchAway = true;
    phone.askPage({ type: 'settings', response: pageAnswer({ PRESET_ACTIVE: '1', ROW1: '4' }) });
    phone.advance(10);
    phone.watchAway = false;
    phone.fire('webviewclosed', {});
    phone.askPage({ type: 'closed' });
    phone.advance(5);
    assert.strictEqual(phone.last('ROW1'), 4);
  },
  'a holiday list in its last year is asked for once a day, not every hour': function () {
    const list = JSON.stringify({ v: 1, y1: 2027, c: { GB: { n: ['20271225 XMAS'] } } });
    const phone = startPhone({ position: [51.5, -0.12], web: (url) => (/holidays\.json/.test(url) ? list : null) });
    phone.advance(23 * 3600);
    assert.strictEqual(phone.log.filter((line) => /^GET .*holidays\.json/.test(line)).length, 1);
    phone.advance(3 * 3600);
    assert.strictEqual(phone.log.filter((line) => /^GET .*holidays\.json/.test(line)).length, 2);
  },
  'the schedule waits while the settings page is open': function () {
    const phone = startPhone({ position: null, store: { 'clay-settings': JSON.stringify({ PRESET_ACTIVE: '1' }) } });
    phone.askPage({ type: 'settings', response: pageAnswer({ PRESET_ACTIVE: '1', SCHED_ON: true, R1_WHEN: '1', R1_PRESET: '2' }) });
    assert.strictEqual(phone.settings().PRESET_ACTIVE, '1');
    phone.askPage({ type: 'closed' });
    assert.strictEqual(phone.settings().PRESET_ACTIVE, '2');
  },
  'backup codes': function () {
    var backup = require(path.join(SOURCE, 'backup')), codec = backup.makeCodec(backup.table), first = {}, setup, code, i;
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
