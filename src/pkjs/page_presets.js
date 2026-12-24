// A part of the settings page (see page.js): the four presets, and undo and redo.
//
// Clay's controls hold the preset that shows. Another preset that was opened here waits in `held`; the rest is as the
// phone had it when the page opened.
module.exports = function (page) {
  var data = page.data, PRESETS = ['1', '2', '3', '4'];
  var SHARED = /^(PRESET_|SCHED_|R[1-4]_|SAVE_WORK|SAVE_HOME|RESET$|PAGE_MINI$)/;   // settings of all presets, as in presets.js
  var held = {};     // by preset: the values it has on this page while it isn't showing
  var stored = { presets: {}, shared: {}, active: '' };   // what the phone has now; of the presets only the ones opened here

  function keys() { return Object.keys(page.configs); }
  function active() { return page.value('PRESET_ACTIVE'); }
  function pick(isWanted) {
    var values = {};
    keys().filter(isWanted).forEach(function (key) { values[key] = page.value(key); });
    return values;
  }
  function showing() { return pick(function (key) { return !SHARED.test(key); }); }
  function shared() { return pick(function (key) { return SHARED.test(key) && key !== 'PRESET_SNAPS' && key !== 'PRESET_ACTIVE'; }); }
  function differences(a, b) { return Object.keys(a).filter(function (key) { return String(a[key]) !== String(b[key]); }); }

  // ---- Presets

  function complete(values) {   // a preset saved before a setting existed gets its default
    var whole = {};
    keys().forEach(function (key) {
      if (SHARED.test(key)) return;
      var config = page.configs[key], value = values[key] === undefined ? config.defaultValue : values[key];
      whole[key] = config.type === 'toggle' ? value === true || value === 'true' || +value === 1 : value;
    });
    return whole;
  }

  function startingLook(preset) {   // one never opened is a copy of preset 1 with some changes, as in presets.js
    var look = {}, first = preset === '1' ? showing() : valuesOf('1'), changes = data.starts[preset] || {};
    Object.keys(first).forEach(function (key) { look[key] = first[key]; });
    Object.keys(changes).forEach(function (key) { look[key] = changes[key]; });
    return look;
  }

  function valuesOf(preset) {
    if (preset === active()) return showing();
    return held[preset] || (data.snaps[preset] ? complete(data.snaps[preset]) : startingLook(preset));
  }

  function changed() {
    return PRESETS.filter(function (preset) { return stored.presets[preset] && differences(valuesOf(preset), stored.presets[preset]).length; });
  }

  // Puts the other presets that changed where presets.js finds them.
  function handOver() {
    var others = {};
    // The preset in use may never have been stored as a preset: without this, switching away would lose its settings.
    if (stored.active && active() !== stored.active) others[stored.active] = valuesOf(stored.active);
    changed().forEach(function (preset) { if (preset !== active()) others[preset] = valuesOf(preset); });
    page.setQuietly('PRESET_SNAPS', JSON.stringify(others));
  }

  function show(preset, values) {
    Object.keys(values).forEach(function (key) { if (page.configs[key]) page.setQuietly(key, values[key]); });
    page.setQuietly('PRESET_ACTIVE', preset);
    delete held[preset];
    if (!stored.presets[preset]) stored.presets[preset] = showing();
  }

  function open(preset) {
    var values = valuesOf(preset);
    if (preset === active()) return;
    page.record();
    held[active()] = showing();
    show(preset, values);
    handOver();
    page.redraw();
  }

  function resetShowing() {
    var changes = data.starts[active()] || {};
    Object.keys(showing()).forEach(function (key) {
      page.setQuietly(key, changes[key] !== undefined ? changes[key] : page.configs[key].defaultValue);
    });
    page.redraw();
  }

  page.presets = {
    all: PRESETS,
    active: active,
    valuesOf: valuesOf,
    nameOf: function (preset) { return String(page.value('PRESET_NAME' + preset) || '').trim() || data.names[preset - 1] || 'Preset ' + preset; },
    handOver: handOver,
    resetShowing: resetShowing,
    holdAll: function () {
      PRESETS.forEach(function (preset) {
        if (preset === active()) return;
        held[preset] = valuesOf(preset);
        if (!stored.presets[preset]) stored.presets[preset] = held[preset];
      });
    },
    willSwitch: function () { return active() !== stored.active; },
    countUnsaved: function () {
      return changed().reduce(function (sum, preset) { return sum + differences(valuesOf(preset), stored.presets[preset]).length; },
        differences(shared(), stored.shared).length);
    },
    unsaved: function () {   // what's sent now, for markStored() when it has arrived
      var values = { active: active(), shared: shared(), presets: {} };
      changed().concat(active(), stored.active).forEach(function (preset) { values.presets[preset] = valuesOf(preset); });
      return values;
    },
    markStored: function (values) {
      Object.keys(values.presets).forEach(function (preset) { stored.presets[preset] = values.presets[preset]; });
      stored.shared = values.shared;
      stored.active = values.active;
    }
  };
  page.startPresets = function () {
    stored.active = active();
    stored.shared = shared();
    stored.presets[stored.active] = showing();
    handOver();
  };
  page.actions.preset = open;

  // ---- Undo and redo
  //
  // Every settled change adds the whole setup to a list, and undo steps back through it. Looking at another preset isn't a
  // change, but each step remembers which one showed, so that undo goes to where the change was.

  var MOST_STEPS = 100, NOTE_MS = 4000;
  var ONE_TIME = ['SAVE_WORK', 'SAVE_HOME', 'RESET'];   // these do something once, so there's nothing to undo
  var steps = [], at = -1;   // steps[at] is what the page shows
  var note = '', noteTimer = 0;

  page.setup = function () {   // {active, shared, presets: the ones opened here, from: the preset that showed before}
    var setup = { active: active(), presets: {}, shared: shared() };
    ONE_TIME.forEach(function (key) { delete setup.shared[key]; });
    Object.keys(held).forEach(function (preset) { setup.presets[preset] = held[preset]; });
    setup.presets[setup.active] = showing();
    return setup;
  };

  function changesBetween(a, b) {   // a preset that only one of them has was opened in between, not changed
    return Object.keys(a.presets).reduce(function (found, preset) {
      return b.presets[preset] ? found.concat(differences(a.presets[preset], b.presets[preset])) : found;
    }, differences(a.shared, b.shared));
  }

  page.record = function () {
    if (page.isTyping) return;   // a word counts once, when its field is left
    var setup = page.setup();
    if (at >= 0 && !changesBetween(setup, steps[at]).length) {
      setup.from = steps[at].from;
      steps[at] = setup;
      return;
    }
    setup.from = setup.active;
    steps = steps.slice(Math.max(0, at - MOST_STEPS + 1), at + 1);
    steps.push(setup);
    at = steps.length - 1;
  };

  page.applySetup = function (setup, preset) {   // preset: the one to show
    held[active()] = showing();
    Object.keys(setup.presets).forEach(function (each) { held[each] = setup.presets[each]; });
    Object.keys(setup.shared).forEach(function (key) { if (page.configs[key]) page.setQuietly(key, setup.shared[key]); });
    show(preset, held[preset] || valuesOf(preset));
    setup.active = preset;
    setup.presets[preset] = showing();
    handOver();
    page.redraw();
  };

  function travel(by) {   // -1 for undo, 1 for redo
    page.hideToast();
    page.isTyping = false;
    page.record();
    var now = steps[at], next = steps[at + by], places = {};
    if (!next) return;
    changesBetween(now, next).forEach(function (key) { places[page.sectionOf[key]] = true; });
    var names = Object.keys(places);
    at += by;
    page.applySetup(next, by < 0 ? next.active : next.from);
    note = (by < 0 ? 'Undone' : 'Redone') + (names.length === 1 ? ': ' + page.sections[names[0]].title : '');
    clearTimeout(noteTimer);
    noteTimer = setTimeout(function () {
      note = '';
      page.redraw();
    }, NOTE_MS);
  }

  page.undoNote = function () { return note; };
  page.drawUndo = function () {
    page.header.querySelector('[data-a=undo]').disabled = at < 1;
    page.header.querySelector('[data-a=redo]').disabled = at >= steps.length - 1;
  };
  page.actions.undo = function () { travel(-1); };
  page.actions.redo = function () { travel(1); };
};
