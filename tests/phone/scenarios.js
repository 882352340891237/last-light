// What the phone tests go through: each entry starts a made-up phone (fake_phone.js), does things with it and
// returns it. run.js compares the transcripts with expected.txt.
'use strict';
const { startPhone } = require('./fake_phone');
const HOUR = 3600, DAY = 24 * HOUR;
const START = Date.UTC(2027, 0, 12, 9, 30);   // where fake_phone.js starts its clock

// ---------------------------------------------------------------- a small internet
function tideHeight(seconds) { return 1.4 * Math.sin(seconds / 44700 * 2 * Math.PI) + 0.3 * Math.sin(seconds / 43200 * 2 * Math.PI); }
function query(url, name) { const found = new RegExp('[?&]' + name + '=([^&]*)').exec(url); return found ? decodeURIComponent(found[1]) : ''; }
function highsAndLows(from, to) {
  const found = [];
  for (let t = Math.ceil(from / 600) * 600; t < to; t += 600) {
    const before = tideHeight(t - 600), here = tideHeight(t), after = tideHeight(t + 600);
    if ((here > before && here >= after) || (here < before && here <= after)) found.push({ t, level: here, high: here > before });
  }
  return found;
}
const HOLIDAYS = JSON.stringify({ v: 1, y0: 2026, y1: 2028, c: {
  GB: { n: ['20270101 NEW YR', '20271225 XMAS'], r: { ENG: { add: ['20270329 EASTRMON'] }, SCT: { add: ['20270104 2ND JAN'], del: ['20271225'] } } },
  NO: { n: ['20270517 CONST DY'] }, US: { n: ['20270704 INDEP DY'] } } });

function web(now) {
  return function (url) {
    const seconds = Math.floor(now / 1000);
    if (url.includes('marine-api.open-meteo.com') && url.includes('sea_level')) {
      const latitudes = query(url, 'latitude').split(','), longitudes = query(url, 'longitude').split(',');
      const times = [], levels = [];
      for (let i = 0; i < 9 * 96; i++) { times.push(seconds - DAY + i * 900); levels.push(Math.round(tideHeight(times[i]) * 100) / 100); }
      return JSON.stringify(latitudes.map((latitude, i) => ({ latitude: +latitude + 0.02, longitude: +longitudes[i],
        minutely_15: { time: times, sea_level_height_msl: i % 2 ? levels : levels.map(() => null) }, hourly: { time: [], sea_level_height_msl: null } })));
    }
    if (url.includes('marine-api')) return JSON.stringify({ current: { sea_surface_temperature: 8.34, wave_height: 1.26 } });
    if (url.includes('air-quality')) return JSON.stringify({ current: { us_aqi: 37.4 } });
    if (url.includes('cloud_cover')) return JSON.stringify(query(url, 'latitude').split(',').map((_, i) => ({ current: { cloud_cover: i % 101 } })));
    if (url.includes('/v1/forecast')) {
      const quarter = Math.floor(seconds / 900) * 900, times = [], rain = [];
      for (let i = 0; i < 24; i++) { times.push(quarter + i * 900); rain.push(i > 4 && i < 9 ? 0.4 : 0); }
      return JSON.stringify({ current: { pressure_msl: 1012.3, relative_humidity_2m: 81, dew_point_2m: 3.4 }, hourly: { pressure_msl: [1014.1, 1013, 1012.5] }, minutely_15: { time: times, precipitation: rain } });
    }
    if (url.includes('tidesandcurrents')) return JSON.stringify({ predictions: highsAndLows(seconds - DAY, seconds + 8 * DAY).map((e) =>
      ({ t: new Date(e.t * 1000).toISOString().slice(0, 16).replace('T', ' '), v: e.level.toFixed(3), type: e.high ? 'H' : 'L' })) });
    if (url.includes('dfo-mpo')) return JSON.stringify(highsAndLows(seconds - DAY, seconds + 8 * DAY).map((e) => ({ eventDate: new Date(e.t * 1000).toISOString(), value: e.level })));
    if (url.includes('marine.ie')) return JSON.stringify({ table: { rows: highsAndLows(seconds - DAY, seconds + 8 * DAY).map((e) => [new Date(e.t * 1000).toISOString(), e.high ? 'HIGH' : 'LOW', e.level]) } });
    if (url.includes('kartverket')) return '<location name="x" latitude="59.90" longitude="10.70"/>' + highsAndLows(seconds - DAY, seconds + 8 * DAY).map((e) =>
      '<waterlevel value="' + (e.level * 100).toFixed(1) + '" time="' + new Date(e.t * 1000).toISOString().slice(0, 19) + '+00:00" flag="' + (e.high ? 'high' : 'low') + '"/>').join('\n');
    if (url.includes('tide-tables')) {
      const year = +/(\d{4})\.csv/.exec(url)[1], lines = ['\uFEFFheading', ''];
      if (year > 2027) return 404;
      for (let day = Date.UTC(year, 0, 1); day < Date.UTC(year, 1, 20); day += DAY * 1000) {
        const date = new Date(day), cells = [String(date.getUTCDate()).padStart(2, '0'), 'Mo', date.getUTCMonth() + 1, year];
        highsAndLows(day / 1000, day / 1000 + DAY).forEach((e) => cells.push(new Date(e.t * 1000).toISOString().slice(11, 16), e.level.toFixed(1)));
        lines.push(cells.join(','));
      }
      return lines.join('\r\n');
    }
    if (url.includes('holidays.json')) return HOLIDAYS;
    if (url.includes('WMM.COF')) return '    2025.0            WMM-2025     11/13/2024\n';
    return null;
  };
}

// ---------------------------------------------------------------- Pebble app features
function plugin(sources) {   // a Pebble object with these readings: sources[category] is what the subscriber is given
  const subscribed = {};
  return {
    subscribed,
    pebble: {
      subscribeToSource(request) { (subscribed[request.category] = subscribed[request.category] || []).push(request); return { unsubscribe() {} }; },
      enumeratePlugins: () => sources || [],
      invokeAction: (action) => { subscribed.launched = action; return Promise.resolve({ ok: true }); }
    }
  };
}
const HOME_PLUGIN = [{ uuid: 'p1', name: 'Home', sources: [{ category: 'home', items: ['kitchen', 'air_quality'],
  properties: { name: ['shortText'], temperature: ['numericValue'], state: ['shortText'], picture: ['image'] } }] }];
const number = (value, unit) => ({ numericValue: { value, unit } });

function weatherReport(now, fahrenheit) {
  const start = Math.floor(now / 1000 / DAY) * DAY, temperatures = [], rain = [];
  for (let i = 0; i < 60; i++) { temperatures.push(i === 7 ? null : fahrenheit ? 30 + i : i / 3 - 5); rain.push(i % 9 ? i * 2 : null); }
  const degrees = fahrenheit ? '\u00b0F' : '\u00b0C';
  return { instances: [{ properties: {
    temperature: number(fahrenheit ? 41 : 5.3, degrees), feels_like: number(fahrenheit ? 32 : -1.2, degrees), uv_index: number(3.6),
    wind_speed: number(12, fahrenheit ? 'mph' : 'm/s'), wind_direction: number(359.8), condition_code: { longText: { text: fahrenheit ? 'odd weather' : 'light_rain' } },
    high: number(fahrenheit ? 50 : 9, degrees), low: number(fahrenheit ? 28 : 1, degrees), humidity: number(66.6),
    daily_precipitation: { series: { start, stepSec: DAY, numericValue: { values: [55, 10] } } }, precipitation: number(20),
    hourly_temperature: { series: { start, stepSec: HOUR, numericValue: { unit: degrees, values: temperatures } } },
    hourly_precipitation: { series: { start, stepSec: HOUR, numericValue: { values: rain } } } } }] };
}

// ---------------------------------------------------------------- the settings page's answers
function pageAnswer(values) {
  const answer = {};
  Object.keys(values).forEach((key) => { answer[key] = { value: values[key] }; });
  return JSON.stringify(answer);
}
function everySetting(pick) {   // each control on the page, with the value pick(control, number) chooses
  const values = {};
  let count = 0;
  (function walk(controls) {
    controls.forEach((control) => {
      if (control.messageKey) values[control.messageKey] = pick(control, count++);
      if (control.items) walk(control.items);
    });
  }(require('../../src/pkjs/config')));
  delete values.RESET;
  return values;
}
function option(control, number) {
  if (control.type === 'toggle') return number % 2 === 0;
  if (control.options && control.options.length) {
    const flat = [].concat(...control.options.map((o) => (Array.isArray(o.value) ? o.value : [o])));
    return flat[number % flat.length].value;
  }
  if (control.type === 'slider') return Math.min(control.max, control.min + number % 7 * (control.step || 1));
  return control.defaultValue === undefined ? '' : control.defaultValue;
}

const scenarios = {};
[['London', 51.5074, -0.1278, 35], ['Oslo', 59.91, 10.75], ['Boston', 42.355, -71.05], ['Halifax', 44.65, -63.57], ['Dublin', 53.345, -6.21],
  ['Scott Base', -77.85, 166.75], ['Stanley', -51.6938, -57.8536], ['Madrid', 40.4168, -3.7038], ['date line', -16.8, 179.99], ['mid ocean', 0.2, -30]].forEach((place) => {
  scenarios['a day in ' + place[0]] = function () {
    const phone = startPhone({ position: place.slice(1), web: web(START) });
    phone.advance(4000);
    phone.position = [place[1] + 0.01, place[2] + 0.02, (place[3] || 0) + 40];
    phone.advance(5 * HOUR);
    phone.fire('appmessage', { payload: { HELLO: 1 } });
    phone.web = () => null;                                       // the internet goes, and later you do too
    phone.advance(20 * HOUR);
    phone.position = [place[1] + 0.5, place[2] + 0.5];
    phone.advance(3 * HOUR);
    return phone;
  };
});
scenarios['services that answer with an error'] = function () {
  const phone = startPhone({ position: [42.355, -71.05], web: () => 404 });
  phone.advance(100);
  phone.web = () => '{"unexpected": true}';
  phone.advance(2 * HOUR);
  return phone;
};
scenarios['no position, then one'] = function () {
  const phone = startPhone({ position: null, web: web(START) });
  phone.advance(100);
  phone.position = [51.48, -0.01];
  phone.advance(300);
  phone.position = null;
  phone.advance(2 * HOUR);
  return phone;
};
scenarios['saved settings from old versions'] = function () {
  const old = startPhone({ position: null, store: { 'clay-settings': JSON.stringify({ DEFAULTS_V4: true, BIG_MAP: true, ROW2: '7', POP_JOIN: true, LOC_MODE: '1', LOC_LAT: '51,5', LOC_LON: '0.1 W' }) } });
  old.log.push('stored ' + old.store['clay-settings']);
  const broken = startPhone({ position: [10, 20], store: { 'clay-settings': '{oops', tides: '[]', extras: 'x', elev: 'null', clouds: '{}', wmm: '1', drain: '' } });
  old.log.push('--', ...broken.log);
  return old;
};
for (let shift = 0; shift < 6; shift++) {
  scenarios['every setting, choice ' + shift] = function () {
    const phone = startPhone({ position: [51.5, 0], app: shift % 2 === 1, web: web(START) });
    phone.advance(5);
    phone.fire('showConfiguration');
    phone.fire('webviewclosed', { response: pageAnswer(everySetting((control, number) => (shift ? option(control, number + shift) : control.defaultValue === undefined ? '' : control.defaultValue))) });
    phone.advance(120);
    phone.log.push('stored ' + phone.store['clay-settings'], 'presets ' + phone.store['ll-presets']);
    return phone;
  };
}
scenarios['reset, and a page closed without saving'] = function () {
  const phone = startPhone({ position: [51.5, 0], store: { 'clay-settings': JSON.stringify({ ROW1: '5', PRESET_ACTIVE: '2' }) } });
  phone.fire('showConfiguration');
  phone.fire('webviewclosed', {});
  phone.fire('webviewclosed', { response: 'not json' });
  phone.fire('webviewclosed', { response: pageAnswer({ RESET: true, ROW1: '6' }) });
  phone.advance(5);
  phone.log.push('stored ' + phone.store['clay-settings']);
  return phone;
};
scenarios['live changes'] = function () {
  const values = everySetting((control) => (control.defaultValue === undefined ? '' : control.defaultValue));
  const phone = startPhone({ position: [51.5, 0], app: true, web: web(START) });
  phone.advance(5);
  phone.fire('showConfiguration');
  const say = (message) => phone.log.push('answer ' + JSON.stringify(phone.askPage(message)));
  const change = (changes) => { Object.assign(values, changes); say({ type: 'settings', response: pageAnswer(values) }); };
  say({ type: 'open' });
  change({});
  change({ ROW1: '5', SEASONS: false });
  change({ WORLD1: 'PAR' });
  change({ CLOUDS: true });
  change({ APP3: 'll:5' });
  change({ LOC_MODE: '1', LOC_LAT: '10', LOC_LON: '20' });
  change({ CR11: '200' });
  change({ TLB: '3' });
  phone.watchAway = true;
  change({ ROW2: '8' });
  phone.advance(10);
  phone.watchAway = false;
  say({ type: 'open' });
  phone.advance(5);
  say({ type: 'what' });
  say({ type: 'settings', response: '{' });
  phone.advance(70);                                              // the page has gone quiet
  say({ type: 'open' });
  change({ SAVE_WORK: true });
  say({ type: 'closed' });
  phone.advance(5);
  phone.log.push('stored ' + phone.store['clay-settings'], 'presets ' + phone.store['ll-presets']);
  return phone;
};
scenarios['weather plugin'] = function () {
  const app = plugin(), phone = startPhone({ position: [51.5, 0], pebble: app.pebble });
  const report = (weather) => phone.run(() => app.subscribed.weather[0].onData(weather));
  phone.log.push('asked for ' + app.subscribed.weather[0].properties);
  report(weatherReport(phone.now, false));
  phone.advance(3 * HOUR);                                        // repeated for the watch while it's fresh
  report(weatherReport(phone.now, true));
  phone.fire('appmessage', { payload: { HELLO: 1 } });
  report({ instances: [] });
  report({ instances: [{ properties: {} }] });
  phone.run(() => app.subscribed.weather[0].onError({ code: 'NO_DATA' }));
  return phone;
};
scenarios['phone battery'] = function () {
  const app = plugin();
  const phone = startPhone({ position: null, pebble: app.pebble, store: { 'clay-settings': JSON.stringify({ TLA: '2' }) } });
  const level = (percent, charging) => phone.run(() => app.subscribed.phone[0].onData({ instances: [{ properties: { battery_level: number(percent), is_charging: { boolean: { value: charging } } } }] }));
  level(80, false); level(80, false);
  phone.advance(2 * HOUR); level(70, false);
  level(71, true); phone.advance(HOUR); level(100, false);
  phone.run(() => app.subscribed.phone[0].onError({ code: 'GONE' }));
  const quiet = startPhone({ position: null, pebble: plugin().pebble, store: { 'clay-settings': JSON.stringify({ TLA: '0', TLB: '1', STATUS_X: '5' }) } });
  phone.log.push('-- not shown anywhere', ...quiet.log);
  return phone;
};
scenarios['readings of other plugins'] = function () {
  const app = plugin(HOME_PLUGIN);
  const phone = startPhone({ position: null, pebble: app.pebble, store: { 'clay-settings': JSON.stringify({ CR11: '200', CR12: '201', CR13: '239', MAP_ITEM1: '202', MAP_ITEM2: '240' }) } });
  phone.advance(2);
  const readings = app.subscribed.home;
  phone.run(() => {
    readings[0].onData({ instances: [{ properties: { temperature: number(21.46, '\u00b0C') } }] });
    readings[1].onData({ instances: [{ properties: { state: { shortText: { text: 'Caf\u00e9 is open today' } } } }] });
    readings[2].onError({ code: 'PERMISSION_DENIED' });
    app.subscribed.preferences[0].onData({ instances: [{ properties: { category: { shortText: { text: 'home' } }, item: { shortText: { text: 'kitchen' } }, property: { shortText: { text: 'state' } }, index: number(0) } }] });
  });
  phone.advance(2);
  phone.run(() => app.subscribed.home[app.subscribed.home.length - 1].onData({ instances: [{ properties: { state: { shortText: { text: 'on' } } } }] }));
  phone.advance(2);
  phone.log.push('page gets ' + JSON.stringify(phone.askPage({ type: 'open' })), 'stored ' + phone.store['plug-slots']);
  return phone;
};
scenarios['app grid'] = function () {
  const app = plugin(), phone = startPhone({ position: null, app: true, pebble: app.pebble });
  const text = (value) => ({ shortText: { text: value } });
  const locker = [['a1', 'Zebra|crossing#1', 'watchapp'], ['a2', 'Some face', 'watchface'], ['a3', 'A very long application name', 'watchapp'], ['a4', 'Last Light app', 'watchapp']];
  phone.run(() => app.subscribed.watch[0].onData({ instances: locker.map((a) => ({ instanceId: a[0], properties: { name: text(a[1]), type: text(a[2]) } })) }));
  phone.fire('showConfiguration');
  phone.log.push('stored ' + phone.store['clay-settings']);
  phone.fire('webviewclosed', { response: pageAnswer({ APP1: 'a3', APP2: '', APP3: 'll:14', APP4: 'gone' }) });
  phone.fire('appmessage', { payload: { LAUNCH_GO: 0 } });
  phone.log.push('launched ' + JSON.stringify(app.subscribed.launched));
  phone.fire('appmessage', { payload: { LAUNCH_GO: 2 } });
  phone.fire('appmessage', { payload: { HELLO: 1 } });
  return phone;
};
scenarios['a watch that refuses messages'] = function () {
  const phone = startPhone({ position: [51.5, 0] });
  phone.watchAway = true;
  phone.fire('appmessage', { payload: { HELLO: 1 } });
  phone.advance(30);
  phone.watchAway = false;
  phone.advance(30);
  return phone;
};
scenarios['presets by schedule'] = function () {
  const phone = startPhone({ position: [51.5, 0], store: { 'clay-settings': JSON.stringify({ PRESET_ACTIVE: '1', ROW1: '1', SCHED_ON: true, R1_WHEN: '2', R1_PRESET: '2', R1_FROM: '10:00', R1_TO: '12:00', R2_WHEN: '1', R2_PRESET: '3' }) } });
  for (let hour = 0; hour < 5; hour++) { phone.advance(HOUR); phone.log.push('preset ' + phone.settings().PRESET_ACTIVE); }
  return phone;
};
scenarios['presets by place'] = function () {
  const rules = { PRESET_ACTIVE: '1', ROW1: '1', SCHED_ON: true, R1_WHEN: '4', R1_PRESET: '2', R2_WHEN: '5', R2_PRESET: '3', R3_WHEN: '7', R3_PRESET: '4', R4_WHEN: '3', R4_PRESET: '2', R4_FROM: '22:00', R4_TO: '02:00' };
  const phone = startPhone({ position: [40.4168, -3.7038], web: web(START), store: { 'clay-settings': JSON.stringify(rules) } });
  const go = (name, position) => { phone.position = position; phone.advance(HOUR + 60); phone.log.push('preset ' + phone.settings().PRESET_ACTIVE + ' at ' + name); };
  phone.advance(10);
  phone.fire('webviewclosed', { response: pageAnswer(Object.assign(phone.settings(), { SAVE_WORK: true })) });
  phone.position = [40.5, -3.7];
  phone.advance(HOUR);
  phone.fire('webviewclosed', { response: pageAnswer(Object.assign(phone.settings(), { SAVE_HOME: true, PRESET_SNAPS: JSON.stringify({ 3: { ROW1: '6' } }) })) });
  go('home', [40.5, -3.7]); go('work', [40.4168, -3.7038]); go('neither', [40.6, -3.9]); go('the coast', [51.13, 1.32]); go('neither', [40.6, -3.9]);
  for (let night = 0; night < 5; night++) { phone.advance(DAY - (night ? 0 : 5 * HOUR)); phone.log.push('preset ' + phone.settings().PRESET_ACTIVE + ' at ' + new Date(phone.now).toISOString()); }
  phone.fire('webviewclosed', { response: pageAnswer(Object.assign(phone.settings(), { PRESET_ACTIVE: '4' })) });
  phone.log.push('presets ' + phone.store['ll-presets']);
  return phone;
};
scenarios['phone battery from the web'] = function () {
  const battery = { level: 0.5, charging: false, dischargingTime: 7200, on: {}, addEventListener(name, listener) { this.on[name] = listener; } };
  const ready = { then(done) { done(battery); } };
  const phone = startPhone({ position: null, navigator: { getBattery: () => ready } });
  phone.run(() => { battery.level = 0.49; battery.on.levelchange(); battery.charging = true; battery.on.chargingchange(); });
  return phone;
};

module.exports = { scenarios, plugin, weatherReport, HOME_PLUGIN, web, pageAnswer };
