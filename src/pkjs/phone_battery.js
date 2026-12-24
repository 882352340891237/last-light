// The phone's battery, from the Pebble app's phone plugin, or from the browser when there's no plugin.
var store = require('./store');
var send = require('./watch').send;

var DRAIN_KEY = 'drain';   // {lv: the level (0 to 1) when it was last unplugged, t: when}
var LONGEST_MINUTES = 30000;   // what fits the watch's 16 bits

var battery = null;   // {level: 0 to 1, charging, dischargingTime: in seconds, if the phone has an estimate}
var lastSent = {};
var subscription = null;

// Minutes left, or -1 when that's unknown. Android says it itself; otherwise it follows from how fast the level has
// dropped since the phone was unplugged.
function minutesLeft() {
  if (!battery) return -1;
  if (battery.charging) {
    localStorage.removeItem(DRAIN_KEY);
    return -1;
  }
  if (isFinite(battery.dischargingTime) && battery.dischargingTime > 0) return Math.round(battery.dischargingTime / 60);
  var level = battery.level, now = Date.now(), start = store.read(DRAIN_KEY);
  if (!start || !isFinite(start.lv) || level > start.lv + 0.02) {
    start = { lv: level, t: now };
    store.write(DRAIN_KEY, start);
  }
  var used = start.lv - level, hours = (now - start.t) / 3600000;
  if (used < 0.03 || hours < 0.5) return -1;   // too little to go by
  return Math.min(LONGEST_MINUTES, Math.round(level / (used / hours) * 60));
}

function sendLevel(isForced) {
  var CHARGING = 128;
  var percent = battery ? Math.max(0, Math.min(100, Math.round(battery.level * 100))) + (battery.charging ? CHARGING : 0) : -1;
  var left = minutesLeft();
  if (!isForced && percent === lastSent.percent && left === lastSent.left) return;
  lastSent = { percent: percent, left: left };
  send({ PHONE_BAT: percent, PHONE_LEFT: left });
}

// Whether anything picked in settings shows it: the top-left lines, the battery row's third place, an item, or the date
// row, where items count from 100.
function isShown(settings) {
  function isItem(value) { return String(value) === '3' || String(value) === '4'; }   // the level, the time left
  if (!(parseInt(settings.TLA, 10) < 2 && parseInt(settings.TLB, 10) < 2)) return true;
  if (settings.STATUS_X === undefined || String(settings.STATUS_X) === '0') return true;   // "the other battery"
  if (isItem(settings.DATE_L - 100) || isItem(settings.DATE_R - 100)) return true;
  return Object.keys(settings).some(function (key) {
    return /^(CR[1-4][1-4]|MAP_ITEM[1-8])$/.test(key) && isItem(settings[key]);
  });
}

function useBrowser() {
  try {
    if (!navigator.getBattery) {
      sendLevel(true);
      return;
    }
    navigator.getBattery().then(function (found) {
      battery = found;
      found.addEventListener('levelchange', function () { sendLevel(false); });
      found.addEventListener('chargingchange', function () { sendLevel(false); });
      sendLevel(true);
    }, function () { sendLevel(true); });
  } catch (error) { sendLevel(true); }
}

function receive(news) {
  var properties = news && news.instances && news.instances[0] && news.instances[0].properties;
  var level = properties && properties.battery_level && properties.battery_level.numericValue;
  if (!level) return;
  var isCharging = Object.keys(properties).some(function (key) {   // its name isn't the same on every phone
    return /charg/i.test(key) && properties[key] && properties[key].boolean && properties[key].boolean.value;
  });
  battery = { level: level.value / 100, charging: isCharging };
  sendLevel(false);
}

// Starts listening once something shows it, and sends what's known.
function update() {
  if (!isShown(store.settings())) return;
  if (battery) {
    sendLevel(true);
    return;
  }
  if (!subscription && typeof Pebble.subscribeToSource === 'function') {
    try {
      subscription = Pebble.subscribeToSource({
        category: 'phone',
        item: 'phone_state',
        onData: receive,
        onError: function (error) {
          store.log('phone state: ' + (error && error.code));
          subscription = null;
          useBrowser();
        }
      });
      return;
    } catch (error) { subscription = null; }
  }
  useBrowser();
}

function refresh() { if (battery) sendLevel(false); }   // the time left changes even when the level doesn't

module.exports = { update: update, refresh: refresh, isShown: isShown };
