// The four presets (whole sets of settings) and the rules that switch between them. The settings that Clay keeps are
// always the ones of the preset in use; the others wait here. The watch knows nothing of presets: switching just sends
// it other settings.
//
// Kept as: {active: 1 to 4, snaps: {1: settings, ...}, places: {work: [latitude, longitude], home: ...},
// lastRule: the rule in force as "R<rule>:<preset>" or '', back: the preset from before that rule}
var store = require('./store');
var distanceKm = require('./geo').distanceKm;

var KEY = 'll-presets';
var COUNT = 4;
var NAMES = ['Main', 'Work', 'Travel', 'Beach'];

// Settings that belong to all presets, by their keys. The settings page gets this too.
var SHARED = /^(PRESET_|SCHED_|R[1-4]_|SAVE_WORK|SAVE_HOME|RESET$|PAGE_MINI$)/;

// A preset that has never been opened starts as a copy of preset 1 with these changes.
var STARTS = {
  // Work: three weeks of calendar, with pop-ups on the map
  2: { BIG_MAP: '1', BIG_STATUS: false, POS_TIME: '1', ROW1: '5', ROW2: '6', ROW3: '7',
       MAP_ITEM1: '9', MAP_ITEM2: '1', MAP_ITEM3: '6', MAP_ITEM4: '5' },
  // Travel: the huge Robinson map
  3: { BIG_MAP: '2', MAP_PROJ: '1', BIG_STATUS: false, POS_TIME: '1', ROW2: '2',
       MAP_ITEM1: '1', MAP_ITEM2: '3', MAP_ITEM3: '6', MAP_ITEM4: '5' },
  // Beach: tides first
  4: { ROW1: '3', ROW2: '2', ROW3: '9', ROW4: '1', SUN_MID: '1' }
};

function load() {
  var presets = store.read(KEY) || {};
  if (!(presets.active >= 1 && presets.active <= COUNT)) presets.active = 1;
  presets.snaps = presets.snaps || {};
  presets.places = presets.places || {};
  return presets;
}

function save(presets) { store.write(KEY, presets); }

function pick(settings, wantShared) {
  var picked = {};
  Object.keys(settings).forEach(function (name) { if (SHARED.test(name) === wantShared) picked[name] = settings[name]; });
  return picked;
}

function own(settings) { return pick(settings, false); }

function copyInto(target, values) { Object.keys(values).forEach(function (name) { target[name] = values[name]; }); }

// Puts the settings in use away and returns the ones of another preset.
function activate(presets, number, settings) {
  presets.snaps[presets.active] = own(settings);
  var next = {};
  if (presets.snaps[number]) {
    copyInto(next, presets.snaps[number]);
  } else {
    copyInto(next, presets.snaps[1] || presets.snaps[presets.active]);
    copyInto(next, STARTS[number] || {});
  }
  copyInto(next, pick(settings, true));
  next.PRESET_ACTIVE = String(number);
  presets.active = number;
  presets.snaps[number] = own(next);
  return next;
}

// ---- After the settings page

function readEdits(settings) {
  var edits = null;
  try { edits = JSON.parse(settings.PRESET_SNAPS); } catch (error) { /* the page only fills it in after a switch */ }
  delete settings.PRESET_SNAPS;
  return edits;
}

// Files what the page saved. here is [latitude, longitude] or null. Returns the settings to use.
function afterSave(settings, here) {
  var presets = load();
  if (settings.SAVE_WORK && here) presets.places.work = here;
  if (settings.SAVE_HOME && here) presets.places.home = here;
  settings.SAVE_WORK = false;   // they're buttons, really
  settings.SAVE_HOME = false;
  var wanted = parseInt(settings.PRESET_ACTIVE, 10) || presets.active, edits = readEdits(settings);
  if (edits) {   // page.js switched: these are the wanted preset's settings, and edits has the others that changed
    for (var number = 1; number <= COUNT; number++) {
      if (number !== wanted && edits[number] && typeof edits[number] === 'object') presets.snaps[number] = own(edits[number]);
    }
    presets.active = wanted;
  } else if (wanted !== presets.active) {   // Clay's plain page, without page.js: these are the old preset's settings
    settings.PRESET_ACTIVE = String(presets.active);
    settings = activate(presets, wanted, settings);
  }
  presets.snaps[presets.active] = own(settings);
  save(presets);
  return settings;
}

function reset() { save({ active: 1, snaps: {}, places: load().places }); }

// ---- The schedule

var EVERY_DAY = 1, WEEKDAYS = 2, WEEKENDS = 3, AT_WORK = 4, AT_HOME = 5;   // R1_WHEN to R4_WHEN
var COAST_KM = { 6: 3, 7: 1, 8: 5 };   // and "near the coast", within this far of the closest shore
var COAST_MARGIN_KM = 0.5;   // farther before such a rule ends, so that standing at its edge doesn't switch back and forth
var PLACE_KM = 1;

function minuteOfDay(text) {   // of "08:30", or -1
  var parts = /^(\d{1,2}):(\d\d)/.exec(text || '');
  return parts ? parseInt(parts[1], 10) * 60 + parseInt(parts[2], 10) : -1;
}

function isRuleDay(when, day) {   // 0 is Sunday
  var isWeekend = day === 0 || day === 6;
  return when === EVERY_DAY || (when === WEEKENDS ? isWeekend : !isWeekend);
}

function matchesTime(when, from, to, now) {
  var day = now.getDay(), minute = now.getHours() * 60 + now.getMinutes();
  if (from < 0 || to < 0 || from === to) return isRuleDay(when, day);   // all day
  if (from < to) return isRuleDay(when, day) && minute >= from && minute < to;
  return (isRuleDay(when, day) && minute >= from) || (isRuleDay(when, (day + 6) % 7) && minute < to);   // past midnight
}

// The first rule that applies, as {id, preset}, or null.
function currentRule(presets, settings, now, here, seaKm) {
  if (!settings.SCHED_ON) return null;
  for (var number = 1; number <= COUNT; number++) {
    var name = 'R' + number, when = parseInt(settings[name + '_WHEN'], 10) || 0;
    var preset = parseInt(settings[name + '_PRESET'], 10) || 0, id = name + ':' + preset, applies = false;
    if (!when || !preset) continue;
    if (when <= WEEKENDS) {
      applies = matchesTime(when, minuteOfDay(settings[name + '_FROM']), minuteOfDay(settings[name + '_TO']), now);
    } else if (when === AT_WORK || when === AT_HOME) {
      var place = presets.places[when === AT_WORK ? 'work' : 'home'];
      applies = !!(place && here) && distanceKm(here[0], here[1], place[0], place[1]) <= PLACE_KM;
    } else if (COAST_KM[when]) {
      applies = seaKm <= COAST_KM[when] + (presets.lastRule === id ? COAST_MARGIN_KM : 0);
    }
    if (applies) return { id: id, preset: preset };
  }
  return null;
}

// Run every minute. Returns the settings of another preset, or null for no change.
//
// It only acts when another rule comes into force, so a preset that you pick by hand stays until then. When a rule ends
// and no other takes over, the preset from before it comes back.
function tick(settings, now, here, seaKm) {
  var presets = load(), rule = currentRule(presets, settings, now, here, seaKm);
  var lastRule = presets.lastRule || '', newRule = rule ? rule.id : '';
  if (newRule === lastRule) return null;
  var isStillRulesPreset = parseInt(lastRule.split(':')[1], 10) === presets.active;   // nobody picked another meanwhile
  var wanted = 0;
  presets.lastRule = newRule;
  if (rule) {
    wanted = rule.preset;
    if (!isStillRulesPreset) presets.back = presets.active;
  } else if (isStillRulesPreset && settings.SCHED_ON) {   // turning the schedule off leaves things as they are
    wanted = presets.back;
  }
  var next = wanted && wanted !== presets.active ? activate(presets, wanted, settings) : null;
  save(presets);
  return next;
}

module.exports = { shared: SHARED.source, afterSave: afterSave, tick: tick, load: load, reset: reset, names: NAMES, starts: STARTS };
