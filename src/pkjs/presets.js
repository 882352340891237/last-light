// Setting presets and the schedule that switches between them. All of this lives on the phone: the
// settings page always shows and edits the active preset, and switching a preset swaps the saved page
// values and sends them to the watch. The schedule is checked every minute while the phone is connected.
//
// Stored in localStorage 'll-presets': { active: 1-4, snaps: { '1': {...page values...}, ... }, places: { work: [lat, lon], home: [lat, lon] }, lastRule: '...', back: 1-4 }

var distanceKm = require('./geo').distanceKm;

var GLOBAL = /^(PRESET_|SCHED_|R[1-4]_|SAVE_WORK|SAVE_HOME|RESET$|PAGE_MINI$)/;   // page items that belong to all presets
var NAMES = ['Main', 'Work', 'Travel', 'Beach'];
// Starting looks for the other presets: the first time one is opened (and after a reset) it starts as a
// copy of preset 1 with these changes. A preset you've already saved keeps your values.
var STARTS = {
  2: { BIG_MAP: '1', BIG_STATUS: false, POS_TIME: '1', ROW1: '5', ROW2: '6', ROW3: '7',                     // Work: weeks, pop-ups up the left
       MAP_ITEM1: '9', MAP_ITEM2: '1', MAP_ITEM3: '6', MAP_ITEM4: '5' },
  3: { BIG_MAP: '2', MAP_PROJ: '1', BIG_STATUS: false, POS_TIME: '1', ROW2: '2',                                           // Travel: huge Robinson
       MAP_ITEM1: '1', MAP_ITEM2: '3', MAP_ITEM3: '6', MAP_ITEM4: '5' },
  4: { ROW1: '3', ROW2: '2', ROW3: '9', ROW4: '1', SUN_MID: '1' }                                              // Beach: tides first
};
var PLACE_KM = 1;       // "at work" / "at home" within this distance
// "Near the coast" rules (WHEN 6, 7, 8): within this many km of the closest shore. Once a rule matches it
// holds until you are COAST_MARGIN_KM further out, so standing at the edge doesn't flip the preset.
var COAST_KM = { 6: 3, 7: 1, 8: 5 };
var COAST_MARGIN_KM = 0.5;

function load() {
  var p = null;
  try { p = JSON.parse(localStorage.getItem('ll-presets')); } catch (e) {}
  p = p || {};
  p.active = p.active >= 1 && p.active <= 4 ? p.active : 1;
  p.snaps = p.snaps || {};
  p.places = p.places || {};
  return p;
}
function save(p) { localStorage.setItem('ll-presets', JSON.stringify(p)); }

function strip(s, keepGlobal) {   // the page values that belong to one preset
  var o = {};
  Object.keys(s).forEach(function (k) { if (keepGlobal ? GLOBAL.test(k) : !GLOBAL.test(k)) o[k] = s[k]; });
  return o;
}

// Switches the page values to preset n (keeping the shared items), and stores the current ones first.
function activate(p, n, page) {
  p.snaps[p.active] = strip(page, false);
  var next = JSON.parse(JSON.stringify(p.snaps[n] || p.snaps[1] || p.snaps[p.active]));   // a new preset starts as a copy of preset 1
  if (!p.snaps[n] && STARTS[n]) Object.keys(STARTS[n]).forEach(function (k) { next[k] = STARTS[n][k]; });   // plus its own look
  var shared = strip(page, true);
  Object.keys(shared).forEach(function (k) { next[k] = shared[k]; });
  next.PRESET_ACTIVE = String(n);
  p.active = n;
  p.snaps[n] = strip(next, false);
  return next;
}

// After the settings page is saved: store this preset, save places, and switch if a different preset
// was picked. Returns the page values to keep and send.
function afterSave(page, here) {
  var p = load();
  if (page.SAVE_WORK && here) p.places.work = here;
  if (page.SAVE_HOME && here) p.places.home = here;
  page.SAVE_WORK = false; page.SAVE_HOME = false;
  var want = parseInt(page.PRESET_ACTIVE, 10) || p.active;
  var out, edits = null;
  try { edits = JSON.parse(page.PRESET_SNAPS); } catch (e) {}
  delete page.PRESET_SNAPS;
  if (edits) {   // page.js switches presets on the page: the values are the chosen preset's, and any others changed come in PRESET_SNAPS
    for (var n = 1; n <= 4; n++) if (n !== want && edits[n] && typeof edits[n] === 'object') p.snaps[n] = strip(edits[n], false);
    p.active = want;
    p.snaps[want] = strip(page, false);
    out = page;
  } else if (want !== p.active) {
    // the page showed the old preset's values: keep those for it, then load the new one
    page.PRESET_ACTIVE = String(p.active);
    out = activate(p, want, page);
  } else {
    p.snaps[p.active] = strip(page, false);
    out = page;
  }
  save(p);
  return out;
}

function minutes(hhmm) {
  var m = /^(\d{1,2}):(\d\d)/.exec(hhmm || '');
  return m ? parseInt(m[1], 10) * 60 + parseInt(m[2], 10) : -1;
}

// Which rule applies now: the first one (1-4) that matches, or null.
function ruleNow(page, now, here, seaKm) {
  if (!page.SCHED_ON) return null;
  var p = load(), day = now.getDay(), min = now.getHours() * 60 + now.getMinutes();
  for (var i = 1; i <= 4; i++) {
    var when = parseInt(page['R' + i + '_WHEN'], 10) || 0, preset = parseInt(page['R' + i + '_PRESET'], 10) || 0;
    if (!when || !preset) continue;
    var ok = false;
    if (when <= 3) {
      var dayOk = when === 1 || (when === 2 ? day >= 1 && day <= 5 : day === 0 || day === 6);
      var a = minutes(page['R' + i + '_FROM']), b = minutes(page['R' + i + '_TO']);
      if (a < 0 || b < 0 || a === b) ok = dayOk;   // no times, or the same twice: all day
      else if (a <= b) ok = dayOk && min >= a && min < b;
      else ok = (dayOk && min >= a) || (min < b && (when === 1 || (when === 2 ? day >= 2 && day <= 6 : day === 0 || day === 1)));   // past midnight: the day it started
    } else if (when === 4 || when === 5) {
      var pl = p.places[when === 4 ? 'work' : 'home'];
      ok = !!(pl && here && distanceKm(here[0], here[1], pl[0], pl[1]) <= PLACE_KM);
    } else if (COAST_KM[when]) {
      var holding = (p.lastRule || '') === 'R' + i + ':' + preset;
      ok = isFinite(seaKm) && seaKm <= COAST_KM[when] + (holding ? COAST_MARGIN_KM : 0);
    }
    if (ok) return { id: 'R' + i + ':' + preset, preset: preset };
  }
  return null;
}

// Called every minute: switches only when the matching rule changes, so a preset you pick by hand
// stays until the schedule next moves on. When a rule ends and no other one matches, it goes back to the
// preset from before the rule (p.back). Returns the new page values, or null for no change.
function tick(page, now, here, seaKm) {
  var p = load(), r = ruleNow(page, now, here, seaKm), id = r ? r.id : '';
  if (id === (p.lastRule || '')) return null;
  var was = parseInt((p.lastRule || '').split(':')[1], 10) || 0;   // the preset of the rule that just ended
  p.lastRule = id;
  var out = null, want = r ? r.preset : was === p.active ? p.back : 0;
  if (r && was !== p.active) p.back = p.active;
  if (!r && !page.SCHED_ON) want = 0;   // the schedule was turned off: leave things as they are
  if (want && want !== p.active) out = activate(p, want, page);
  save(p);
  return out;
}

// After a reset: forget the presets' saved values (so they start fresh with their own looks), keep the saved places.
function reset() { var p = load(); save({ active: 1, snaps: {}, places: p.places }); }
module.exports = { afterSave: afterSave, tick: tick, names: NAMES, starts: STARTS, load: load, reset: reset };
