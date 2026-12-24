// Opens the settings page and takes what it sends back. The page itself is made by Clay from config.js, and page.js
// runs in it.
//
// Newer Pebble apps let the open page talk to this script, so each change goes to the watch as it's made. Older ones
// only hand over the settings when Save closes the page. Both ways end in store().
var Clay = require('@rebble/clay');
var config = require('./config');
var IS_APP = require('./app_mode');
var appGrid = require('./app_grid');
var clouds = require('./clouds');
var location = require('./location');
var migrate = require('./migrate');
var phoneBattery = require('./phone_battery');
var plugins = require('./plugins');
var presets = require('./presets');
var schedule = require('./schedule');
var store = require('./store');
var timeZones = require('./time_zones');
var updates = require('./updates');
var watch = require('./watch');
var watchSettings = require('./watch_settings');
var worldClocks = require('./world_clocks');
var log = store.log;

// ---- The page

if (IS_APP) {   // tapping the time opens the app grid there, unless you pick something else
  config.forEach(function (section) {
    (section.items || []).forEach(function (item) { if (item.messageKey === 'G_TAPTIME') item.defaultValue = '9'; });
  });
}

// The page's own code, in the order that it runs. page.js says why it's sent along like this.
var PARTS = [require('./page_header'), require('./page_presets'), require('./page_live'), require('./page_controls'), require('./page_pictures'),
  require('./page_face'), require('./page_cards'), require('./page_sections'), require('./page_sheets'), require('./page_backup'), require('./page_drag')];

var clay = new Clay(config, require('./page'), { autoHandleEvents: false });
var optionLists = packOptions(clay.config);

// The page travels inside its own address, so it has to be small. Many of its pickers share a long list of options: each
// list goes along once, and a picker only gets its number, which page.js swaps back. This changes Clay's copy of the
// config, not the one in config.js.
function packOptions(sections) {
  var lists = [];
  sections.forEach(function (section) {
    (section.items || []).forEach(function (item) {
      if (!item.options) return;
      var number = lists.indexOf(item.options);
      if (number < 0) number = lists.push(item.options) - 1;
      item.options = number;
    });
  });
  return lists;
}

// The lists that depend on this phone. The pickers on the page share them, so they're changed in place.
function fillOptions(settings) {
  var apps = clay.config.APP_OPTIONS;
  apps.length = 0;
  appGrid.options().forEach(function (option) { apps.push(option); });
  clay.config.PRESETS.forEach(function (option, i) {
    var name = settings['PRESET_NAME' + (i + 1)];
    option.label = (i + 1) + ': ' + (typeof name === 'string' && name.trim() ? name.trim().slice(0, 20) : presets.names[i]);
  });
}

function show() {
  var PREVIEW_TIME = 1797944280000;   // the moment that the preview shows: SAMPLE_TIME in tools/preview/preview.c
  fillOptions(store.settings());
  if (IS_APP) appGrid.fillSettings();
  clay.meta.userData = {
    parts: PARTS,
    style: require('./page_style'),
    lists: optionLists,
    watch: require('./preview'),
    pics: require('./pics'),
    offs: timeZones.options.map(function (option) { return timeZones.zoneInfo(option.value, PREVIEW_TIME).off; }),
    backup: require('./backup'),
    plugins: plugins.forPage(),
    snaps: presets.load().snaps,
    starts: presets.starts,
    names: presets.names,
    sharedKeys: presets.shared,
    isApp: IS_APP
  };
  keepAppOpen(true);
  Pebble.openURL(clay.generateUrl());
}

// The watch app closes by itself after a while, and the Pebble app then closes the settings page too.
function keepAppOpen(isOpen) { if (IS_APP) watch.send({ CFG_OPEN: isOpen ? 1 : 0 }); }

// ---- What it sends back

// response is Clay's text. Throws when it can't be read.
function save(response) {
  clay.getSettings(response);   // this also stores it
  if (store.settings().RESET) {
    store.saveSettings(migrate.markDone({}));
    presets.reset();
    watchSettings.reset();
    log('settings reset to defaults');
  }
  try { store.saveSettings(presets.afterSave(store.settings(), location.current())); } catch (error) { log('presets: ' + error); }
}

function closed(event) {
  if (session && !(event && event.response)) {   // after live changes, which may not have reached the watch yet
    endSession();
    return;
  }
  if (session) clearInterval(session.timer);
  session = null;
  schedule.setPaused(false);
  keepAppOpen(false);
  if (!event || !event.response) return;   // cancelled
  try {
    save(event.response);
  } catch (error) {
    log('settings not saved: ' + error);
    return;
  }
  updates.sendSettings();
  schedule.check();   // a schedule that was just turned on applies now, not in a minute
  appGrid.send();
  updates.refreshPlace(true);
  log('settings saved');
}

// ---- Changes while it's open

// Leaving the page with Back tells this script nothing, so the page says "open" every 20 seconds, and is taken to be
// gone when it goes quiet.
var GONE_MS = 45 * 1000;
var session = null;   // {seenAt, isSending, sendAgain, hasFailed, timer} while the page is open

function keepSession() {
  if (!session) {
    session = { seenAt: 0, isSending: false, sendAgain: false, hasFailed: false };
    session.timer = setInterval(function () { if (Date.now() - session.seenAt > GONE_MS) endSession(); }, 15 * 1000);
    schedule.setPaused(true);
    keepAppOpen(true);
  }
  session.seenAt = Date.now();
}

function endSession() {
  if (!session) return;
  var hasFailed = session.hasFailed;
  clearInterval(session.timer);
  session = null;
  schedule.setPaused(false);
  keepAppOpen(false);
  if (hasFailed) updates.sendSettings();
  schedule.check();
}

// One round at a time. What changes meanwhile goes in the next one.
function sendChanges() {
  var current = session;
  if (current.isSending) {
    current.sendAgain = true;
    return;
  }
  current.isSending = true;
  watchSettings.sendChanged(store.settings(), function (hasArrived) {
    var isOpen = session === current;
    current.isSending = false;
    current.hasFailed = !hasArrived;
    if (current.sendAgain) {
      current.sendAgain = false;
      if (isOpen) {
        sendChanges();
        return;
      }
      current.hasFailed = true;
    }
    if (isOpen) Pebble.sendConfigMessage({ type: 'watch', ok: hasArrived });
    else if (current.hasFailed) updates.sendSettings();   // the page closed while this was on its way
  });
}

function saveChange(response) {
  var before = store.settings();
  save(response);
  var after = store.settings();
  function hasChanged(names) {
    return Object.keys(after).some(function (name) { return names.test(name) && String(after[name]) !== String(before[name]); });
  }
  sendChanges();
  if (hasChanged(/^WORLD\d/)) worldClocks.send(after);
  if (hasChanged(/^APP\d/)) appGrid.send();
  if (hasChanged(/^CLOUDS$/)) clouds.update();
  if (phoneBattery.isShown(after) && !phoneBattery.isShown(before)) phoneBattery.update();
  if (hasChanged(/^(LOC|HOL)_/)) updates.refreshPlace(true);
  if (hasChanged(/^(CR\d\d|MAP_ITEM\d)$/)) plugins.update(after);
}

function receive(event) {
  var message = event.data || {};
  if (message.type === 'closed') {
    endSession();
    event.respond({ ok: true });
  } else if (message.type === 'open') {
    keepSession();
    if (session.hasFailed) sendChanges();   // the watch may be back
    event.respond({ ok: true, plugins: plugins.forPage() });   // with readings that came in since
  } else if (message.type === 'settings') {
    keepSession();
    try {
      var page = JSON.parse(message.response);
      saveChange(message.response);
      event.respond({ ok: true, placeKnown: !!location.current(), placeAsked: isTicked(page.SAVE_WORK) || isTicked(page.SAVE_HOME) });
    } catch (error) {
      log('live settings: ' + error);
      event.respond({ error: 'not saved' });
    }
  } else {
    event.respond({ error: 'unknown message' });
  }
}

function isTicked(item) { return !!(item && item.value); }

function listen() {
  Pebble.addEventListener('showConfiguration', show);
  try { Pebble.addEventListener('configmessage', receive); } catch (error) { log('no live settings here'); }
  Pebble.addEventListener('webviewclosed', closed);
}

module.exports = { listen: listen };
