// What the phone keeps between runs, and the log.
//
// The keys in localStorage can't be renamed: phones hold what an older version saved under them.

function log(text) { console.log('[last-light] ' + text); }

function read(key) {   // null when there's nothing, or nothing readable
  try { return JSON.parse(localStorage.getItem(key)); } catch (error) { return null; }
}

function write(key, value) { localStorage.setItem(key, JSON.stringify(value)); }

// The settings live where Clay keeps them, so the settings page and this script share one copy.
function settings() { return read('clay-settings') || {}; }
function saveSettings(values) { write('clay-settings', values); }

// A switch is true or false from the page, 1 or 0 (or as text) from a preset or a backup code.
function isOn(value) { return value === true || value === 1 || value === '1'; }

module.exports = { log: log, read: read, write: write, settings: settings, saveSettings: saveSettings, isOn: isOn };
