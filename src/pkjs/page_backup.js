// A part of the settings page (see page.js): backup codes, and going back to the defaults. backup.js makes and reads the
// codes themselves.
module.exports = function (page) {
  var backup = page.data.backup, codec = backup.makeCodec(backup.table);
  var LEFT_OUT = /^(LOC_LAT|LOC_LON)$/;   // where you live isn't for a code that people share
  var FIRST_READING = 200, FIRST_FAVOURITE = 240;

  function isReading(id) { return +id >= FIRST_READING && +id < FIRST_FAVOURITE; }
  function nameOf(reading) { return reading.group + ': ' + reading.label; }

  // ---- Making a code

  function makeCode() {
    var setup = page.setup(), code = { active: setup.active, shared: setup.shared, presets: {}, plugins: {} };
    page.presets.all.forEach(function (preset) {
      if (preset !== '1' && !setup.presets[preset] && !page.data.snaps[preset]) return;   // never used
      var values = page.presets.valuesOf(preset), kept = code.presets[preset] = {};
      Object.keys(values).forEach(function (key) {
        if (LEFT_OUT.test(key)) return;
        kept[key] = values[key];
        // The number of a plugin's reading only means something on this phone, so the code has its name too.
        var reading = page.holdsItem(key) && isReading(values[key]) && page.plugins[values[key]];
        if (reading) code.plugins[reading.value] = nameOf(reading);
      });
    });
    return codec.encode(code);
  }

  // ---- Restoring one

  function checked(key, value) {   // from another version or phone, it may not fit this page
    var config = page.configs[key];
    if (value === undefined || value === null) return config.defaultValue;
    if (config.type === 'toggle') return value === true || +value === 1;
    if (config.type === 'slider') return isFinite(parseFloat(value)) ? Math.min(config.max, Math.max(config.min, parseFloat(value))) : config.defaultValue;
    if (config.type !== 'select') return String(value).slice(0, 40);
    if (page.options(key).some(function (option) { return option.value === String(value); })) return String(value);
    if (page.holdsItem(key)) return '0';
    return /^APP\d$/.test(key) ? '' : config.defaultValue;
  }

  function findReadings(code) {   // the same reading has another number here, or isn't there and leaves its place empty
    Object.keys(code.presets).forEach(function (preset) {
      var values = code.presets[preset];
      Object.keys(values).forEach(function (key) {
        if (!page.holdsItem(key) || !isReading(values[key])) return;
        var name = code.plugins[values[key]], same = page.data.plugins.filter(function (reading) { return nameOf(reading) === name; })[0];
        values[key] = same ? same.value : '0';
      });
    });
  }

  function restore(text) {   // returns whether it was a good code
    var code = codec.decode(text);
    if (!code) return false;
    findReadings(code);
    page.isTyping = false;
    page.presets.holdAll();   // so that undo brings each of them back
    page.record();
    var now = page.setup(), next = { active: String(code.active), presets: {}, shared: {} };
    Object.keys(now.shared).forEach(function (key) { next.shared[key] = checked(key, code.shared[key]); });
    page.presets.all.forEach(function (preset) {
      var values = code.presets[preset], changes = page.data.starts[preset] || {}, target = next.presets[preset] = {};
      Object.keys(now.presets[preset]).forEach(function (key) {
        if (LEFT_OUT.test(key)) target[key] = now.presets[preset][key];
        else if (values) target[key] = checked(key, values[key]);
        else target[key] = changes[key] !== undefined ? changes[key] : next.presets[1][key];
      });
    });
    page.applySetup(next, next.active);
    return true;
  }

  // ---- The sheet

  var isSure = false;   // "Everything" has been pressed once

  function resetButtons() {
    return page.button('reset', 'preset', { className: 'reset' }, 'Only ' + page.escape(page.presets.nameOf(page.presets.active()))) +
      page.button('reset', 'all', { className: 'reset' }, isSure ? 'Press again to reset' : 'Everything');
  }

  page.actions.menu = function (part) {   // part: 'reset' to show that end of it
    isSure = false;
    var sheet = page.openSheet('Backup and reset', '<div class="options backup"><h5>Backup code</h5>' +
      '<p style="margin:0 0 6px">All four presets, their names, the schedule and the countdown. Saved places and typed coordinates are left out.</p>' +
      '<textarea readonly rows="4" aria-label="Your backup code">' + page.escape(makeCode()) + '</textarea>' + page.button('copycode', '', { className: 'plain' }, 'Copy code') +
      '<h5 style="margin-top:18px">Restore from a code</h5><textarea rows="3" placeholder="Paste a code that starts with LL1-" aria-label="Paste a backup code"></textarea>' +
      page.button('restore', '', { className: 'plain' }, 'Restore') + '<p role="status">Replaces everything on this page. Undo puts it back.</p>' +
      '<h5>Reset to defaults</h5><div class="two">' + resetButtons() + '</div><p style="margin-bottom:0">Undo puts one preset back. Everything means all four presets, their names and the schedule. ' +
      'It closes this page and can\'t be undone, so copy a backup code first if you may want it back.</p></div>', 'Close');
    if (part) sheet.querySelector('.options').scrollTop = 9999;
    sheet.querySelector('button').focus();
  };

  page.actions.copycode = function () {
    var code = page.sheet().querySelector('textarea'), button = page.sheet().querySelector('[data-a=copycode]'), hasCopied = false;
    code.focus();
    code.select();
    code.setSelectionRange(0, code.value.length);
    // The newer clipboard interface needs a secure page, which this one isn't.
    try { hasCopied = document.execCommand('copy'); } catch (error) { console.log('copy: ' + error); }
    button.textContent = hasCopied ? 'Copied' : 'Hold the code above and choose Copy';
  };

  page.actions.restore = function () {
    var text = page.sheet().querySelectorAll('textarea')[1].value, message = page.sheet().querySelector('[role=status]');
    if (restore(text)) {
      page.actions.close();
      page.toast('Restored', true);
      return;
    }
    message.className = 'bad';
    message.textContent = text.trim() ? 'That isn\'t a complete code, so nothing was changed. Copy all of it, from LL1- to the end.' : 'Paste a code first.';
  };

  page.actions.reset = function (what) {
    if (what === 'preset') {
      page.presets.resetShowing();
      page.actions.close();
      page.toast(page.presets.nameOf(page.presets.active()) + ' is back to its defaults', true);
    } else if (isSure) {
      page.set('RESET', true);   // settings_page.js does it
      page.actions.save();
    } else {
      isSure = true;
      page.sheet().querySelector('.two').innerHTML = resetButtons();
      page.sheet().querySelector('[data-v=all]').focus();
    }
  };
};
