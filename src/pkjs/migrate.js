// Brings settings that an older version saved up to date. The oldest version in the store was 0.5.1. Backups and
// presets from old versions can still come in, so none of this can go.
var store = require('./store');

// 0.6 changed these defaults, but someone who updates should keep the look they had. A setting they never touched still
// has its old default on the watch, so the page gets it too: otherwise the first Save would change their layout.
// ICON_STYLE isn't here on purpose: everyone got the 3D icons in 0.8.7, so that the update shows.
var OLD_DEFAULTS = {
  MAP_ROUND: false, ROW1: '3', ROW2: '2', ROW3: '1', STEP_GOAL: 10000, FLICK1: '3', APP_START: '0', G_UP: '8', G_LEFT: '5',
  G_RIGHT: '2', WROW2: '21', WROW3: '22', BIG_STATUS: false
};

// These say which steps have been done, or don't apply to a newer install.
function markDone(settings) {
  ['DEFAULTS_V4', 'DEFAULTS_V6', 'DEFAULTS_V8'].forEach(function (name) { settings[name] = true; });
  return settings;
}

function migrate() {
  var settings = store.settings(), before = JSON.stringify(settings);
  if (settings.DEFAULTS_V4 && !settings.DEFAULTS_V6 && !settings.DEFAULTS_V8) {
    Object.keys(OLD_DEFAULTS).forEach(function (name) {
      if (settings[name] === undefined || name === 'BIG_STATUS') settings[name] = OLD_DEFAULTS[name];
    });
  }
  markDone(settings);
  if (typeof settings.BIG_MAP === 'boolean') settings.BIG_MAP = settings.BIG_MAP ? '1' : '0';   // it was a switch
  if (JSON.stringify(settings) !== before) store.saveSettings(settings);
}

module.exports = { migrate: migrate, markDone: markDone };
