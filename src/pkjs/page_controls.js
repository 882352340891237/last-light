// A part of the settings page (see page.js): this page's own controls in place of Clay's for a setting. They're put inside
// Clay's element, so that hiding or moving that takes them along.
module.exports = function (page) {
  // Shorter names, for places where the heading already says the rest.
  var LABELS = {
    SUN_MID: 'In the middle', TIDE_GRAPH: 'Small tide curve', TIDE_HTS: 'Height of each tide', STATUS_X: 'Third item',
    BIG_STATUS: 'Battery, Bluetooth and heart rate in the last row', BIG_MAP: 'Size', MAP_PROJ: 'Shape', MAP_STYLE: 'Colours',
    TIME_SIZE: 'Size', DATE_L: 'Left of the date line', DATE_R: 'Right of the date line', FACE_COL: 'Rows: background', FACE_INK: 'Rows: text colour'
  };
  var MAP_SIZES = ['Normal', 'Big', 'Huge', 'Big Robinson'];
  var ROBINSON_SIZE = '3';   // the one size that a flat map doesn't have
  var DATE_FORMAT_NOTE = 'For the sky view and other dates with a month. The date under the time is set in Time and date.';

  Object.keys(LABELS).forEach(function (key) {
    page.configs[key].label = LABELS[key];
    var label = page.boxes[key].querySelector('.label');
    if (label) label.textContent = LABELS[key];
  });
  page.options('BIG_MAP').forEach(function (option) { option.label = MAP_SIZES[option.value] || option.label; });
  ['BIG_MAP', 'STATUS_X'].forEach(function (key) { page.toggleClass(page.boxes[key], 'brief', true); });   // no description: those go by config.js's order
  page.boxes.DAY_FMT.querySelector('.description').textContent = DATE_FORMAT_NOTE;

  // ---- The names of items and rows

  var FIRST_READING = 200, FIRST_FAVOURITE = 240;
  var ROW_NAMES = ['Empty', 'Sun', 'Weather', 'Tides', 'Health', 'Last week', 'This week', 'Next week', 'Battery', 'Weather graph', 'Tall weather graph', 'Custom 1',
    'Custom 2', 'Custom 3', 'Custom 4'];
  var SHORT_ITEM_NAMES = {   // for the little buttons of a row of your own
    2: 'Time left', 4: 'Phone left', 8: 'Sleep', 9: 'Temperature', 13: 'Sunrise', 15: 'Next sun', 16: 'Daylight', 25: 'Next season', 28: 'Moonrise', 32: 'Fishing',
    33: 'Active', 35: 'Calories', 36: 'Deep sleep', 37: 'Sitting', 41: 'Rain in', 47: 'Holiday', 48: 'Alarm'
  };
  page.plugins = {};   // the plugins' readings by number, as plugins.js describes them
  page.data.plugins.forEach(function (reading) { page.plugins[reading.value] = reading; });

  page.itemLabel = function (item) {
    var label = page.labelOf('MAP_ITEM1', item), isReading = +item >= FIRST_READING && +item < FIRST_FAVOURITE;
    return isReading ? label : page.withoutNotes(label);
  };
  page.shortItemName = function (item) {
    var label = page.itemLabel(item);
    if (SHORT_ITEM_NAMES[item]) return SHORT_ITEM_NAMES[item];
    return /: /.test(label) ? label.replace(/^.*: (.)/, function (match, letter) { return letter.toUpperCase(); }) : label;   // a reading without its plugin
  };
  page.isOwnRow = function (kind) { return kind >= 11 && kind <= 14; };
  page.rowName = function (kind) { return page.isOwnRow(kind) ? 'My row' : ROW_NAMES[kind] || page.labelOf('ROW1', kind); };

  // ---- Small pictures of a choice: your own settings with only that one changed

  function pictureHtml(picture) { return '<span class="picture">' + page.imageHtml(picture) + '</span>'; }

  function mapPicture(changes) {
    var height = page.mapHeight(page.mapMode(changes)) - 1;
    changes.POS_MAP = '0';   // at the top, where it's cut out
    return pictureHtml(page.facePicture(changes, 0, 0, 200, height));
  }
  function popupPicture(changes) {   // the lower left of the map, with some pop-ups
    var mode = page.mapMode(), left = [34, 0, 0, 46][mode];
    if (!page.popups().length) {
      changes.MAP_ITEM1 = '9';
      changes.MAP_ITEM2 = '6';
    }
    changes.POS_MAP = '0';
    return pictureHtml(page.facePicture(changes, left, page.mapHeight(mode) - 54, 100, 53));
  }
  function timePicture(changes) {
    changes.POS_TIME = '0';
    changes.POS_MAP = '1';
    return pictureHtml(page.facePicture(changes, 0, 0, 200, page.timeHeight(changes)));
  }
  function sunRowPicture(changes) { return pictureHtml(page.rowPicture(1, changes)); }

  var PICTURES = {   // by setting: value -> html
    BIG_MAP: function (value) { return mapPicture(value === ROBINSON_SIZE ? { BIG_MAP: value, MAP_PROJ: '1' } : { BIG_MAP: value }); },
    MAP_STYLE: function (value) { return mapPicture({ MAP_STYLE: value }); },
    NIGHT: function (value) { return mapPicture({ NIGHT: value }); },
    CLOUD_STYLE: function (value) { return mapPicture({ CLOUD_STYLE: value, CLOUDS: true }); },
    MAP_PROJ: function (value) { return mapPicture(value === '0' && page.value('BIG_MAP') === ROBINSON_SIZE ? { MAP_PROJ: value, BIG_MAP: '1' } : { MAP_PROJ: value }); },
    POP_STYLE: function (value) { return popupPicture({ POP_STYLE: value }); },
    POP_BOX: function (value) { return popupPicture({ POP_BOX: value }); },
    BOX_COL: function (value) { return timePicture({ BOX_COL: value }); },
    BOX_INK: function (value) { return timePicture({ BOX_INK: value }); },
    TIME_SIZE: function (value) { return timePicture({ TIME_SIZE: value }); },
    SECONDS_SIZE: function (value) { return timePicture({ SECONDS_SIZE: value }); },
    ICON_STYLE: function (value) { return sunRowPicture({ ICON_STYLE: value }); },
    SUN_MID: function (value) { return sunRowPicture({ SUN_MID: value }); }
  };

  // ---- Controls

  function replaceControl(key, className, draw) {
    var box = page.boxes[key], label = box.querySelector('label'), control = page.element(className);
    page.toggleClass(label, 'll-off', true);
    box.insertBefore(control, label);
    page.widget(control, function () { return '<h5>' + page.escape(page.configs[key].label) + '</h5>' + draw(page.configs[key]); });
  }

  function choiceButtons(key, className, pictureOf) {
    var isVisible = !!page.boxes[key].offsetParent;   // pictures take time to draw
    return '<div class="' + className + '" role="group" aria-label="' + page.escape(page.configs[key].label) + '">' + page.options(key).map(function (option) {
      return page.button('set', key + ':' + option.value, { className: '', isPressed: option.value === page.value(key) },
        (pictureOf && isVisible ? pictureOf(option.value) : '') + page.escape(option.label));
    }).join('') + '</div>';
  }
  function useButtons(key) {
    var options = page.options(key), hasLong = options.some(function (option) { return option.label.length > 14; });
    var className = options.length === 4 && hasLong ? 'choices two' : 'choices';
    replaceControl(key, 'control inline', function () { return choiceButtons(key, className); });
  }
  function usePictures(key) {
    var count = page.options(key).length, columns = count > 6 || key === 'BIG_MAP' ? ' four' : count % 3 ? '' : ' three';
    replaceControl(key, 'control', function () { return choiceButtons(key, 'pictures' + columns, PICTURES[key]); });
  }
  function useSheet(key) {
    replaceControl(key, 'control inline', function () { return page.button('pick', key, { className: 'pick' }, page.escape(page.chosenLabel(key) || 'Choose')); });
  }
  // A number with buttons for less and more. Clay's slider moved when a finger only scrolled past it.
  function useSteps(key) {
    replaceControl(key, 'control inline', function (config) {
      var value = parseFloat(page.value(key));
      return '<div class="number">' + page.button('step', key + ':-1', { className: 'step', label: config.label + ': less', isDisabled: value <= config.min }, '&#8722;') +
        '<b role="status">' + value + '</b>' + page.button('step', key + ':1', { className: 'step', label: config.label + ': more', isDisabled: value >= config.max }, '+') + '</div>';
    });
  }

  // Buttons for a few short choices and a sheet for longer ones. The rules of the schedule and the cities keep Clay's own.
  page.replaceControls = function () {
    Object.keys(page.configs).forEach(function (key) {
      var config = page.configs[key];
      if (config.type === 'slider') useSteps(key);
      if (config.type !== 'select' || page.hasClass(page.boxes[key], 'll-off')) return;
      var isPlain = /^(R\d_|WORLD)/.test(key), isShort = config.options.length <= 6;
      var letters = config.options.map(function (option) { return option.label; }).join('').length;
      if (PICTURES[key]) usePictures(key);
      else if (/^(FLICK1|APP_START|DATE_[LR]|STATUS_X|WROW\d)$/.test(key) || (!isPlain && isShort && letters > 55)) useSheet(key);
      else if (!isPlain && isShort) useButtons(key);
    });
  };

  page.actions.set = function (target) {   // "KEY:value", with nothing for off
    var colon = target.indexOf(':'), key = target.slice(0, colon), value = target.slice(colon + 1);
    page.set(key, page.configs[key].type === 'toggle' ? !!value : value);
    if (key === 'BIG_MAP' && value === ROBINSON_SIZE) page.set('MAP_PROJ', '1');
    if (key === 'MAP_PROJ' && value === '0' && page.value('BIG_MAP') === ROBINSON_SIZE) page.set('BIG_MAP', '1');
  };
  page.actions.step = function (target) {
    var parts = target.split(':'), key = parts[0], config = page.configs[key];
    var value = (Math.round(parseFloat(page.value(key)) / config.step) + +parts[1]) * config.step;
    page.set(key, Math.min(config.max, Math.max(config.min, value)));
  };
};
