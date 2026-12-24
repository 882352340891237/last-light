// Readings from other plugins in the Pebble app (2.0 and later), as row items and map pop-ups.
//
// Every reading of an installed plugin gets a number from 200 to 239 the first time that the settings page lists it, and
// keeps it, so that a choice still holds when a plugin is removed and put back. 240 to 244 are the favourites 1 to 5 in
// the Pebble app (Settings > Plugins > Complications). The watch only gets a short label and text for each number that
// is picked.
var store = require('./store');
var watch = require('./watch');

var KEY = 'plug-slots';   // {number: a reading as in catalogue()}
var FIRST = 200, LAST = 239, FIRST_FAVOURITE = 240, FAVOURITES = 5;
var MOST_ON_WATCH = 12;   // MAX_READINGS in plugin_readings.c
var LABEL_BYTES = 5, TEXT_BYTES = 11;
var DENIED = 'PERMISSION_DENIED';

var picked = [];   // the numbers that the settings use
var values = {};   // number: {label, text}, or null when the plugin has nothing
var errors = {};   // number: the code of the last error
var favourites = [];   // {category, item, property, index}
var subscriptions = [], favouriteSubscriptions = [];
var sendTimer = null;

function hasPlugins() { return typeof Pebble.enumeratePlugins === 'function' && typeof Pebble.subscribeToSource === 'function'; }

// ---- Texts

function spaced(name) { return String(name || '').replace(/[_/]+/g, ' ').trim(); }

function title(name) {
  var text = spaced(name);
  return text.charAt(0).toUpperCase() + text.slice(1);
}

// "temperature" is TEMP and "air quality" AIR Q: at most five capitals, for the small label on the watch.
function shortLabel(name) {
  var words = spaced(name).toUpperCase().replace(/[^ -~]/g, '').split(' ').filter(String);
  if (!words.length) return 'PLUG';
  if (words[0].length > LABEL_BYTES) return words[0].slice(0, LABEL_BYTES - 1);
  return words.slice(0, 2).join(' ').slice(0, LABEL_BYTES).trim();
}

function textOf(property) {   // its short text, or else its number with the unit
  if (!property) return '';
  if (property.shortText && property.shortText.text) return String(property.shortText.text);
  var number = property.numericValue;
  if (!number || typeof number.value !== 'number') return '';
  var needsDecimal = Math.abs(number.value) < 10 && number.value % 1 !== 0;
  return (needsDecimal ? number.value.toFixed(1) : String(Math.round(number.value))) + (number.unit || '');
}

function printable(text, length) { return String(text).replace(/[^ -~\u00b0]/g, '').slice(0, length); }   // the watch's font has these

// ---- Which readings there are

// Everything that an item can show, as {key, plugin, pluginName, category, item, property, label}. These are stored.
function catalogue() {
  var readings = [], installed;
  if (!hasPlugins()) return readings;
  try { installed = Pebble.enumeratePlugins() || []; } catch (error) { return readings; }
  function canShow(shapes) { return (shapes || []).some(function (shape) { return shape === 'shortText' || shape === 'numericValue'; }); }
  installed.forEach(function (plugin) {
    (plugin.sources || []).forEach(function (source) {
      var properties = source.properties || {};
      var names = Object.keys(properties).filter(function (name) { return name !== 'name' && canShow(properties[name]); });
      (source.items || []).forEach(function (item) {
        names.forEach(function (name) {
          readings.push({ key: [plugin.uuid, source.category, item, name].join('|'), plugin: plugin.uuid,
            pluginName: plugin.name || 'Plugin', category: source.category, item: item, property: name,
            label: title(item) + ': ' + spaced(name) });
        });
      });
    });
  });
  return readings;
}

// The numbers given out so far, with new readings added. When all 40 are taken, the rest aren't offered.
function numbered(readings) {
  var table = store.read(KEY) || {}, numbers = {}, hasChanged = false, free = FIRST;
  Object.keys(table).forEach(function (number) { numbers[table[number].key] = number; });
  readings.forEach(function (reading) {
    var number = numbers[reading.key];
    if (number && table[number].label === reading.label && table[number].pluginName === reading.pluginName) return;
    if (!number) {
      while (free <= LAST && table[free]) free++;
      if (free > LAST) return;
      number = numbers[reading.key] = String(free);
    }
    table[number] = reading;
    hasChanged = true;
  });
  if (hasChanged) store.write(KEY, table);
  return table;
}

// ---- For the settings page

function sampleOf(number) { return values[number] ? printable(values[number].text, TEXT_BYTES) : ''; }

function stateOf(number, isThere) {
  if (!isThere) return 'gone';
  if (errors[number] === DENIED) return 'denied';
  return values[number] ? '' : 'none';
}

// [{value, label, group, mark, sample, state}]. mark and sample are what the watch draws. state is '' (fine), 'denied'
// (it needs a permission), 'none' (no reading yet) or 'gone' (the plugin was removed: it stays, so the choice does too).
function forPage() {
  var readings = catalogue(), table = numbered(readings);
  var installed = readings.map(function (reading) { return reading.key; });
  var list = Object.keys(table).sort(function (a, b) { return a - b; }).map(function (number) {
    var reading = table[number];
    return { value: number, label: reading.label, group: reading.pluginName, mark: shortLabel(reading.property),
      sample: sampleOf(number), state: stateOf(number, installed.indexOf(reading.key) >= 0) };
  });
  for (var i = 0; i < FAVOURITES; i++) {
    var favourite = favourites[i], number = String(FIRST_FAVOURITE + i);
    var name = favourite ? ': ' + title(favourite.item) + ' ' + spaced(favourite.property) : '';
    list.push({ value: number, label: 'Favourite ' + (i + 1) + name, group: 'Your Pebble favourites',
      mark: favourite ? shortLabel(favourite.property) : 'PLUG', sample: sampleOf(number), state: stateOf(number, hasPlugins()) });
  }
  return list;
}

// ---- For the watch

function utf8(text, size) {   // exactly size bytes: zeros after the text, and no character cut in two
  var bytes = [];
  for (var i = 0; i < text.length; i++) {
    var character = unescape(encodeURIComponent(text.charAt(i)));
    if (bytes.length + character.length > size) break;
    for (var j = 0; j < character.length; j++) bytes.push(character.charCodeAt(j));
  }
  while (bytes.length < size) bytes.push(0);
  return bytes;
}

// 19 bytes for each: the number, 5 of label, 11 of text and 2 unused (plugin_readings.c).
function toBytes() {
  return picked.slice(0, MOST_ON_WATCH).reduce(function (bytes, number) {
    var value = values[number] || { label: errors[number] === DENIED ? 'PERM' : 'PLUG', text: '--' };
    return bytes.concat(+number, utf8(printable(value.label, LABEL_BYTES), LABEL_BYTES), utf8(printable(value.text, TEXT_BYTES), TEXT_BYTES + 2));
  }, []);
}

function sendSoon() {   // readings come in bursts
  if (sendTimer) clearTimeout(sendTimer);
  sendTimer = setTimeout(function () {
    sendTimer = null;
    var bytes = toBytes();
    watch.send({ PLUGS: bytes.length ? bytes : [0] });
  }, 1000);
}

// ---- Following the ones that are picked

function follow(number, reading, index) {   // returns the subscription, or null
  var request = {
    category: reading.category,
    item: reading.item,
    properties: ['name', reading.property],
    onData: function (news) {
      var instance = ((news && news.instances) || [])[index], text = textOf(instance && instance.properties && instance.properties[reading.property]);
      delete errors[number];
      values[number] = text ? { label: shortLabel(reading.property), text: text } : null;
      sendSoon();
    },
    onError: function (error) {
      errors[number] = error && error.code;
      sendSoon();
    }
  };
  if (reading.plugin) request.plugin = reading.plugin;
  try {
    return Pebble.subscribeToSource(request);
  } catch (error) {
    errors[number] = 'UNKNOWN';
    return null;
  }
}

function stop(list) {
  list.forEach(function (subscription) {
    try { if (subscription) subscription.unsubscribe(); } catch (error) { store.log('plugins: ' + error); }
  });
}

function receiveFavourites(news) {
  favourites = (news.instances || []).map(function (instance) {
    var properties = instance.properties || {}, index = properties.index && properties.index.numericValue;
    return { category: textOf(properties.category), item: textOf(properties.item), property: textOf(properties.property),
      index: index ? index.value : 0 };
  });
  stop(favouriteSubscriptions);
  favouriteSubscriptions = picked.filter(function (number) {
    var favourite = favourites[number - FIRST_FAVOURITE];
    return favourite && favourite.category;
  }).map(function (number) {
    var favourite = favourites[number - FIRST_FAVOURITE];
    return follow(number, favourite, favourite.index || 0);
  });
}

function pickedIn(settings) {
  var found = {};
  Object.keys(settings).forEach(function (name) {
    var number = parseInt(settings[name], 10);
    if (/^(CR[1-4][1-4]|MAP_ITEM[1-8])$/.test(name) && number >= FIRST && number < FIRST_FAVOURITE + FAVOURITES) found[number] = true;
  });
  return Object.keys(found);
}

function update(settings) {
  picked = pickedIn(settings);
  stop(subscriptions);
  stop(favouriteSubscriptions);
  subscriptions = [];
  favouriteSubscriptions = [];
  sendSoon();
  if (!picked.length || !hasPlugins()) return;
  var table = numbered(catalogue());
  picked.forEach(function (number) { if (table[number]) subscriptions.push(follow(number, table[number], 0)); });
  if (!picked.some(function (number) { return number >= FIRST_FAVOURITE; })) return;
  try {
    subscriptions.push(Pebble.subscribeToSource({
      category: 'preferences', item: 'complications', onData: receiveFavourites, onError: function () {}
    }));
  } catch (error) { store.log('favourites: ' + error); }
}

module.exports = { update: update, forPage: forPage };
