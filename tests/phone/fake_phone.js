// A made-up phone for tests: runs the real phone script (src/pkjs) with a fake Pebble app, clock, storage,
// position and internet, and keeps a transcript of everything it does.
//
// startPhone(options): options.store is what localStorage holds, options.position [lat, lon, altitude] or
// null, options.app true for the watch app version, options.now a time in ms, options.web(url) what an address
// answers (text, or null for no connection), options.pebble extra things for the Pebble object.
'use strict';
process.env.TZ = 'Europe/London';
const path = require('path');
const Module = require('module');
const SOURCE = path.join(__dirname, '../../src/pkjs');
const MESSAGE_KEYS = {};
require('../../package.json').pebble.messageKeys.forEach((name, index) => { MESSAGE_KEYS[name] = 10000 + index; });
const RealDate = Date;

function startPhone(options) {
  const log = [];
  const listeners = {};
  const store = Object.assign({}, options.store);
  const timers = [];
  const phone = { log, store, position: options.position, watchAway: false, web: options.web || (() => null), now: options.now || RealDate.UTC(2027, 0, 12, 9, 30) };

  class FakeDate extends RealDate {
    constructor(...parts) { if (parts.length) super(...parts); else super(phone.now); }
    static now() { return phone.now; }
  }
  function addTimer(callback, delay, repeat) {
    timers.push({ id: timers.length + 1, at: phone.now + (delay || 0), callback, repeat });
    return timers.length;
  }
  function removeTimer(id) { if (timers[id - 1]) timers[id - 1].callback = null; }

  function FakeRequest() {}
  FakeRequest.prototype.open = function (method, url) { this.url = url; };
  FakeRequest.prototype.send = function () {
    log.push('GET ' + this.url);
    const answer = phone.web(this.url);
    addTimer(() => {
      if (answer === null) { this.onerror(); return; }
      this.status = answer === 404 ? 404 : 200;
      this.responseText = String(answer);
      this.onload();
    }, 200);
  };

  const pebble = Object.assign({
    addEventListener(name, listener) { (listeners[name] = listeners[name] || []).push(listener); },
    sendAppMessage(message, arrived, refused) {
      if (phone.watchAway) { log.push('refused ' + Object.keys(message)); refused({}); return; }
      log.push('watch ' + JSON.stringify(message));
      arrived();
    },
    sendConfigMessage(message) { log.push('page ' + JSON.stringify(message)); },
    openURL(url) { phone.page = url; log.push('opened the settings page'); },
    getActiveWatchInfo: () => ({ platform: 'emery', model: 'x', language: 'en_US', firmware: { major: 4, minor: 9 } }),
    getAccountToken: () => '',
    getWatchToken: () => ''
  }, options.pebble);

  const globals = {
    Date: FakeDate, Pebble: pebble, XMLHttpRequest: FakeRequest,
    localStorage: {
      getItem: (key) => (key in store ? store[key] : null),
      setItem(key, value) { store[key] = String(value); },
      removeItem(key) { delete store[key]; }
    },
    navigator: Object.assign({
      geolocation: {
        getCurrentPosition(found, failed) {
          if (!phone.position) { failed({ code: 1 }); return; }
          found({ coords: { latitude: phone.position[0], longitude: phone.position[1], altitude: phone.position[2] === undefined ? null : phone.position[2], altitudeAccuracy: 5 } });
        }
      }
    }, options.navigator),
    setTimeout: (callback, delay) => addTimer(callback, delay, 0),
    setInterval: (callback, delay) => addTimer(callback, delay, delay),
    clearTimeout: removeTimer,
    clearInterval: removeTimer
  };
  // The fakes are only in place while the script runs, so tests can use the real ones around it.
  function inPhone(run) {
    const before = {}, realLog = console.log;
    Object.keys(globals).forEach((name) => {
      before[name] = Object.getOwnPropertyDescriptor(global, name);
      Object.defineProperty(global, name, { value: globals[name], configurable: true, writable: true });
    });
    console.log = (text) => log.push('says ' + text);
    try { return run(); } finally {
      console.log = realLog;
      Object.keys(before).forEach((name) => { if (before[name]) Object.defineProperty(global, name, before[name]); else delete global[name]; });
    }
  }

  phone.run = inPhone;
  phone.fire = (name, event) => inPhone(() => (listeners[name] || []).forEach((listener) => listener(event || {})));
  phone.advance = function (seconds) {
    const end = phone.now + seconds * 1000;
    for (;;) {
      const due = timers.filter((timer) => timer.callback && timer.at <= end).sort((a, b) => a.at - b.at || a.id - b.id)[0];
      if (!due) break;
      phone.now = Math.max(phone.now, due.at);
      const callback = due.callback;
      if (due.repeat) due.at += due.repeat; else due.callback = null;
      inPhone(callback);
    }
    phone.now = end;
  };
  phone.askPage = function (message) {   // what the open settings page says; returns the script's answer
    let answer;
    phone.fire('configmessage', { data: message, respond(reply) { answer = reply; } });
    return answer;
  };
  phone.settings = () => JSON.parse(store['clay-settings'] || '{}');
  phone.last = function (key) {   // the newest value the watch got under this message key
    let value;
    log.filter((line) => line.startsWith('watch ')).forEach((line) => { const message = JSON.parse(line.slice(6)); if (key in message) value = message[key]; });
    return value;
  };
  phone.messages = () => log.filter((line) => line.startsWith('watch ')).map((line) => JSON.parse(line.slice(6)));

  const realLoad = Module._load;
  Object.keys(require.cache).forEach((file) => { if (file.startsWith(SOURCE)) delete require.cache[file]; });
  Module._load = function (name, ...rest) {
    if (name === 'message_keys') return MESSAGE_KEYS;
    if (name === './app_mode') return !!options.app;
    if (name === '@rebble/clay') return realLoad.call(this, path.join(__dirname, '../../node_modules/@rebble/clay/dist/js/index.js'), ...rest);
    return realLoad.call(this, name, ...rest);
  };
  try { inPhone(() => require(path.join(SOURCE, 'index.js'))); } finally { Module._load = realLoad; }
  phone.fire('ready');
  return phone;
}

module.exports = { startPhone, SOURCE };
