// Checks every minute whether another preset should be in use now: by the time, at work or home, or near the coast. The
// rules themselves are in presets.js.
var config = require('./config');
var store = require('./store');
var coast = require('./coast');
var distanceKm = require('./geo').distanceKm;
var location = require('./location');
var presets = require('./presets');
var tides = require('./tides');
var updates = require('./updates');

var isPaused = false;

function kmToSea(here) {   // NaN when unknown
  if (!here) return NaN;
  var shore = coast.closestShore(here[0], here[1]), sea = shore ? [shore.lat, shore.lon] : tides.sea();
  return sea ? distanceKm(here[0], here[1], sea[0], sea[1]) : NaN;
}

// A preset saved before a setting existed doesn't have it. Without the default, the watch would keep the value of the
// preset before.
function fillGaps(settings, before) {
  config.forEach(function (section) {
    (section.items || []).forEach(function (item) {
      var name = item.messageKey;
      if (name && settings[name] === undefined && before[name] !== undefined) settings[name] = item.defaultValue;
    });
  });
}

function check() {
  if (isPaused) return;
  try {
    var here = location.current(), before = store.settings();
    var after = presets.tick(before, new Date(), here, kmToSea(here));
    if (!after) return;
    fillGaps(after, before);
    store.saveSettings(after);
    store.log('schedule: preset ' + after.PRESET_ACTIVE);
    updates.sendSettings();
  } catch (error) { store.log('schedule: ' + error); }
}

// While the settings page is open, or a preset could change under someone's hands.
function setPaused(value) { isPaused = value; }

module.exports = { check: check, setPaused: setPaused };
