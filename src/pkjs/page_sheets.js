// A part of the settings page (see page.js): the sheets to choose from, with pictures.
module.exports = function (page) {
  var shade = null;   // the dark layer with the sheet on it, while one is open
  var onChoose = null, focusAfter = null;

  page.sheet = function () { return shade; };
  page.isShade = function (element) { return !!shade && element === shade; };
  page.openSheet = function (title, html, closeText) {
    page.hideToast();
    focusAfter = document.activeElement;
    shade = page.element('shade', '<div class="sheet" role="dialog" aria-modal="true" aria-label="' + page.escape(title) + '"><header><span>' + page.escape(title) + '</span>' +
      page.button('close', '', { className: 'plain' }, closeText) + '</header>' + html + '</div>');
    document.body.appendChild(shade);
    return shade;
  };
  page.actions.close = function () {
    if (!shade) return;
    document.body.removeChild(shade);
    shade = null;
    if (focusAfter && document.contains(focusAfter)) focusAfter.focus();
  };

  // ---- Items, by kind and with the most used ones first. An item that isn't in here goes in the last group.

  var GROUPS = [
    { name: 'Weather', items: [9, 12, 11, 10, 41, 43, 44, 42, 45] },
    { name: 'Sun, moon and tides', items: [15, 18, 16, 13, 14, 19, 20, 38, 27, 28, 29, 30, 31, 22, 23, 24, 25, 26, 32, 39, 40] },
    { name: 'Health', items: [7, 6, 8, 34, 33, 35, 36, 37] },
    { name: 'Battery and phone', items: [1, 2, 3, 4, 5] },
    { name: 'Time, dates and place', items: [17, 46, 47, 48, 21] }];
  var SHOWN_FIRST = 3, FIRST_DATE_ITEM = 100, FIRST_FAVOURITE = 240;   // the date row counts items from 100
  var READING_NOTES = { denied: 'Allow it in the Pebble app under Plugins', gone: 'Not available on this phone now' };

  // [{name, options}]: ours, then a group for each plugin.
  function groupItems(options, isDateRow, chosen) {
    var left = {}, groups = [], plugins = [];
    options.forEach(function (option) { left[option.value] = option; });
    function take(value) {
      var option = left[value];
      delete left[value];
      return option;
    }
    if (isDateRow) groups.push({ name: 'Date', isWhole: true, options: options.filter(function (option) { return +option.value < FIRST_DATE_ITEM; }).map(function (option) { return take(option.value); }) });
    else take('0');   // an item is taken away with its cross
    page.data.plugins.forEach(function (reading) {
      var option = take(reading.value);
      if (!option || (reading.state === 'gone' && reading.value !== String(chosen))) return;   // one that's gone only while it's picked
      var group = plugins.filter(function (each) { return each.name === reading.group; })[0];
      if (!group) plugins.push(group = { name: reading.group, options: [] });
      group.options.push(option);
    });
    GROUPS.forEach(function (group) {
      groups.push({ name: group.name, options: group.items.map(function (item) { return take(isDateRow ? FIRST_DATE_ITEM + item : item); }).filter(Boolean) });
    });
    var last = groups[groups.length - 1];
    last.options = last.options.concat(options.filter(function (option) { return left[option.value]; }));
    return groups.concat(plugins).filter(function (group) { return group.options.length; });
  }

  function itemsHtml(key, chosen) {
    var isDateRow = /^DATE_/.test(key);
    function isChosen(option) { return option.value === String(chosen); }
    function optionHtml(option) {
      var item = isDateRow ? +option.value - FIRST_DATE_ITEM : +option.value, reading = page.plugins[option.value], note = reading && READING_NOTES[reading.state];
      var hasPicture = isDateRow ? item > 0 : item >= 0;
      return page.button('choose', option.value, { className: 'option', isPressed: isChosen(option) }, (hasPicture ? '<span class="item-picture">' + page.itemHtml(item) + '</span>' : '') +
        '<span>' + page.escape(option.label) + (note ? '<small>' + note + '</small>' : '') + '</span>');
    }
    return groupItems(page.options(key), isDateRow, chosen).map(function (group, number) {
      var count = group.isWhole || group.options.length < SHOWN_FIRST + 2 ? group.options.length : SHOWN_FIRST;
      if (group.options.slice(count).some(isChosen)) count = group.options.length;
      var rest = group.options.slice(count), note = group.options[0].value >= FIRST_FAVOURITE ? ': pick them in the Pebble app, under Plugins' : '';
      return '<h6>' + page.escape(group.name) + note + '</h6>' + group.options.slice(0, count).map(optionHtml).join('') +
        (rest.length ? page.button('rest', number, { className: 'option fewer' }, '<span class="more-arrow">' + rest.length + ' more</span>') +
          '<div class="rest" data-group="' + number + '">' + rest.map(optionHtml).join('') + '</div>' : '');
    }).join('');
  }
  page.actions.rest = function (number) {
    page.toggleClass(shade.querySelector('.rest[data-group="' + number + '"]'), 'on', true);
    page.toggleClass(shade.querySelector('.fewer[data-v="' + number + '"]'), 'll-hide', true);
  };

  // ---- Rows. Your own rows live in four numbered places, but nobody needs to know: the ones with something of yours in
  // them are offered, and one that's free.

  function rowsHtml(key, chosen) {
    var OWN = [11, 12, 13, 14], usedBy = {}, free = 0, isWorldRow = key.charAt(0) === 'W';
    ['ROW1', 'ROW2', 'ROW3', 'ROW4', 'ROW5', 'WROW2', 'WROW3'].forEach(function (other) {
      var kind = page.value(other);
      if (other !== key && !usedBy[kind]) usedBy[kind] = other.charAt(0) === 'W' ? 'also on the world clocks' : 'also on the face';
    });
    function isEdited(kind) {
      return page.range(1, 4).some(function (i) {
        var itemKey = 'CR' + (kind - 10) + i;
        return String(page.value(itemKey)) !== String(page.configs[itemKey].defaultValue);
      });
    }
    var own = OWN.filter(function (kind) {
      if (String(kind) === String(chosen) || isEdited(kind) || usedBy[kind]) return true;
      free = free || kind;
      return false;
    });
    function rowHtml(kind, label) {
      return page.button('choose', kind, { className: 'option tall', isPressed: String(kind) === String(chosen) },
        page.escape(label) + (+kind > 0 && +kind <= OWN[3] ? '<span class="strip">' + page.rowHtml(kind) + '</span>' : ''));
    }
    return page.options(key).filter(function (option) {
      return !page.isOwnRow(+option.value) && (option.value !== '0' || isWorldRow);
    }).map(function (option) { return rowHtml(option.value, option.label); }).join('') + '<h6>Your own row, made of up to four items</h6>' +
      own.map(function (kind) { return rowHtml(kind, 'My row' + (usedBy[kind] ? ', ' + usedBy[kind] : '')); }).join('') + (free ? rowHtml(free, 'New row') : '');
  }

  // ---- Full-screen views, by their number: a picture in pics.js

  var VIEW_PICTURES = {
    1: 'vweeks', 2: 'vcompass', 3: 'vworld-clocks', 4: 'vsun-moon', 5: 'vweather', 6: 'vhealth', 7: 'vtides', 8: 'vcalendar', 9: 'vgrid', 10: 'vcompass-full',
    12: 'vsky', 14: 'vstopwatch', 15: 'vtimer', 16: 'vskymap'
  };
  var APP_ONLY = ' (Last Light app only)';

  function viewPicture(view) {
    var picture = page.data.pics[VIEW_PICTURES[view]];
    if (!VIEW_PICTURES[view]) return '<span class="view-picture" style="background:none"></span>';
    return '<span class="view-picture">' + (picture ? '<img alt="" src="data:image/png;base64,' + picture + '">' : '') + '</span>';
  }

  function optionsHtml(key, chosen, isOffered) {
    var hasViews = /^(G_|FLICK|APP_START)/.test(key), isApp = page.data.isApp;
    return page.options(key).filter(function (option) {
      if (isOffered) return isOffered(option);
      return isApp || !hasViews || option.label.indexOf(APP_ONLY) < 0 || option.value === String(chosen);   // the face can't open the app's screens
    }).map(function (option) {
      return page.button('choose', option.value, { className: 'option', isPressed: option.value === String(chosen) }, (hasViews ? viewPicture(option.value) : '') +
        '<span>' + page.escape(isApp ? option.label.replace(APP_ONLY, '') : option.label) + '</span>');
    }).join('');
  }

  // Offers the options of a setting and calls done(value) with the one that's tapped. isOffered(option), if given, picks
  // the ones to show.
  page.choose = function (title, key, chosen, done, isOffered) {
    var html = /^W?ROW/.test(key) ? rowsHtml(key, chosen) : page.holdsItem(key) || /^DATE_/.test(key) ? itemsHtml(key, chosen) : optionsHtml(key, chosen, isOffered);
    page.openSheet(title, '<div class="options">' + html + '</div>', 'Cancel');
    onChoose = done;
    var pressed = shade.querySelector('[aria-pressed=true]');
    (pressed || shade.querySelector('button')).focus();
    if (pressed && pressed.scrollIntoView) pressed.scrollIntoView({ block: 'center' });
  };
  page.actions.choose = function (value) {
    page.actions.close();
    onChoose(value);
  };
  page.actions.pick = function (key) {
    page.choose(page.configs[key].label, key, page.value(key), function (value) { page.set(key, value); });
  };
};
