// Readings from Pebble plugins, shown as row items and map pop-ups (Pebble app 2.0 and later; earlier apps have
// no plugins, and the items show dashes). Item ids 200-239 are readings of installed plugins, 240-244 the
// user's Pebble favourites 1-5 (Settings > Plugins > Complications in the Pebble app). A reading gets its id
// the first time the settings page lists it, and keeps it, so a saved choice survives the plugin being removed
// and put back. The watch only ever gets a short label and text for each chosen id (message key PLUGS).
var FIRST = 200, LAST = 239, FAV = 240, FAVS = 5, WATCH_MAX = 12;
var SHAPES = ['shortText', 'numericValue'];   // what a row item can draw
var STORE = 'plug-slots';

var subs = [], favSubs = [], readings = {}, errors = {}, favourites = [], chosen = [], sendTimer = null, sendFn = null;

function has() { return typeof Pebble !== 'undefined' && typeof Pebble.enumeratePlugins === 'function' && typeof Pebble.subscribeToSource === 'function'; }
function load() { try { return JSON.parse(localStorage.getItem(STORE)) || {}; } catch (e) { return {}; } }
function save(t) { localStorage.setItem(STORE, JSON.stringify(t)); }
function words(s) { return String(s || '').replace(/[_/]+/g, ' ').trim(); }
function title(s) { s = words(s); return s.charAt(0).toUpperCase() + s.slice(1); }
// "temperature" -> "TEMP", "air quality" -> "AIR Q": five capitals at most, for the small label on the watch
function shortLabel(s) {
  var w = words(s).toUpperCase().replace(/[^ -~]/g, '').split(' ').filter(String);
  if (!w.length) return 'PLUG';
  if (w[0].length <= 5) return (w[0] + (w[1] ? ' ' + w[1] : '')).slice(0, 5).trim();
  return w[0].slice(0, 4);
}

// Every reading of every installed plugin that a row can show: one per plugin, category, item and property.
function catalogue() {
  var out = [];
  if (!has()) return out;
  var list;
  try { list = Pebble.enumeratePlugins() || []; } catch (e) { return out; }
  list.forEach(function (p) {
    (p.sources || []).forEach(function (src) {
      var props = src.properties || {};
      (src.items || []).forEach(function (item) {
        Object.keys(props).forEach(function (prop) {
          if (prop === 'name') return;
          if (!(props[prop] || []).some(function (sh) { return SHAPES.indexOf(sh) >= 0; })) return;
          out.push({ key: [p.uuid, src.category, item, prop].join('|'), plugin: p.uuid, pluginName: p.name || 'Plugin',
            category: src.category, item: item, property: prop, label: title(item) + ': ' + words(prop) });
        });
      });
    });
  });
  return out;
}

// The id table, with any newly installed readings given the next free ids
function slots() {
  var t = load(), byKey = {}, used = {}, id, changed = false;
  Object.keys(t).forEach(function (k) { byKey[t[k].key] = k; used[k] = 1; });
  catalogue().forEach(function (r) {
    if (byKey[r.key]) { if (t[byKey[r.key]].label !== r.label || t[byKey[r.key]].pluginName !== r.pluginName) { t[byKey[r.key]] = r; changed = true; } return; }
    for (id = FIRST; id <= LAST && used[id]; id++);
    if (id > LAST) return;   // 40 readings already: the rest aren't offered
    t[id] = r; used[id] = 1; byKey[r.key] = String(id); changed = true;
  });
  if (changed) save(t);
  return t;
}

// For the settings page (clay.meta.userData.plugins): [{value, label, group, mark, sample, state}]. mark and sample
// are the small label and the text as the watch draws them, for the page's preview. state is '' (fine),
// 'denied' (needs a permission), 'none' (no reading yet) or 'gone' (plugin removed; kept so the saved choice stays)
function forPage() {
  var t = slots(), live = {}, out = [];
  catalogue().forEach(function (r) { live[r.key] = 1; });
  Object.keys(t).sort(function (a, b) { return a - b; }).forEach(function (id) {
    var r = t[id];
    out.push({ value: id, label: r.label, group: r.pluginName, mark: shortLabel(r.property), sample: readings[id] ? clean(readings[id].txt, 11) : '',
      state: !live[r.key] ? 'gone' : errors[id] === 'PERMISSION_DENIED' ? 'denied' : readings[id] ? '' : 'none' });
  });
  for (var f = 0; f < FAVS; f++) {
    var fav = favourites[f], id = String(FAV + f);
    out.push({ value: id, label: 'Favourite ' + (f + 1) + (fav ? ': ' + title(fav.item) + ' ' + words(fav.property) : ''),
      group: 'Your Pebble favourites', mark: fav && fav.property ? shortLabel(fav.property) : 'PLUG', sample: readings[id] ? clean(readings[id].txt, 11) : '',
      state: !has() ? 'gone' : errors[id] === 'PERMISSION_DENIED' ? 'denied' : readings[id] ? '' : 'none' });
  }
  return out;
}

// Text for a property's shapes: its short text, else the number with its unit
function textOf(shapes) {
  if (!shapes) return '';
  if (shapes.shortText && shapes.shortText.text) return String(shapes.shortText.text);
  var n = shapes.numericValue;
  if (n && typeof n.value === 'number') return (Math.abs(n.value) < 10 && n.value % 1 ? n.value.toFixed(1) : String(Math.round(n.value))) + (n.unit || '');
  return '';
}
function clean(s, max) { return String(s).replace(/°/g, '\x01').replace(/[^ -~\x01]/g, '').replace(/\x01/g, '°').slice(0, max); }

// UTF-8 bytes of a text, at most max of them, without cutting a character in two
function utf8(s, max) {
  var out = [], c;
  for (var i = 0; i < s.length; i++) {
    c = unescape(encodeURIComponent(s.charAt(i)));
    if (out.length + c.length > max) break;
    for (var j = 0; j < c.length; j++) out.push(c.charCodeAt(j));
  }
  return out;
}
// What the watch gets: up to 12 chosen ids, 19 bytes each: id, label (5 bytes), text (11 bytes), then 0s
function bytes() {
  var b = [];
  chosen.slice(0, WATCH_MAX).forEach(function (id) {
    var r = readings[id], e = [], i;
    var lab = r ? r.lab : errors[id] === 'PERMISSION_DENIED' ? 'PERM' : 'PLUG', txt = r ? r.txt : '--';
    for (i = 0; i < 19; i++) e.push(0);
    e[0] = +id;
    utf8(clean(lab, 5), 5).forEach(function (c, k) { e[1 + k] = c; });
    utf8(clean(txt, 11), 11).forEach(function (c, k) { e[6 + k] = c; });
    b = b.concat(e);
  });
  return b;
}
function push() {
  if (sendTimer) clearTimeout(sendTimer);
  sendTimer = setTimeout(function () { sendTimer = null; var b = bytes(); if (sendFn) sendFn({ PLUGS: b.length ? b : [0] }); }, 1000);   // readings arrive in bursts
}

function watchReading(id, r, index) {
  var req = {
    category: r.category, item: r.item, properties: ['name', r.property],
    onData: function (env) {
      var inst = (env && env.instances || [])[index || 0], shapes = inst && inst.properties || {};
      var txt = textOf(shapes[r.property]);
      delete errors[id];
      readings[id] = txt ? { lab: shortLabel(r.property), txt: txt } : null;
      push();
    },
    onError: function (err) { errors[id] = err && err.code; push(); },
  };
  if (r.plugin) req.plugin = r.plugin;
  try { subs.push(Pebble.subscribeToSource(req)); } catch (e) { errors[id] = 'UNKNOWN'; }
}

function stopAll() { subs.concat(favSubs).forEach(function (s) { try { s.unsubscribe(); } catch (e) {} }); subs = []; favSubs = []; }

// Called with the settings whenever they're sent: follows the readings chosen in the rows and pop-ups.
function update(s, send) {
  sendFn = send;
  var want = {};
  for (var r = 1; r <= 4; r++) for (var k = 1; k <= 4; k++) want[parseInt(s['CR' + r + k], 10)] = 1;
  for (var m = 1; m <= 8; m++) want[parseInt(s['MAP_ITEM' + m], 10)] = 1;
  chosen = Object.keys(want).filter(function (id) { return id >= FIRST && id < FAV + FAVS; });
  stopAll();
  if (!chosen.length) { push(); return; }
  if (!has()) { push(); return; }
  var t = slots();
  chosen.forEach(function (id) { if (id <= LAST && t[id]) watchReading(id, t[id], 0); });
  if (chosen.some(function (id) { return id >= FAV; })) {
    try {
      subs.push(Pebble.subscribeToSource({ category: 'preferences', item: 'complications',
        onData: function (env) {
          favourites = (env.instances || []).map(function (inst) {
            var p = inst.properties || {};
            return { category: textOf(p.category), item: textOf(p.item), property: textOf(p.property),
              index: p.index && p.index.numericValue ? p.index.numericValue.value : 0 };
          });
          favSubs.forEach(function (x) { try { x.unsubscribe(); } catch (e) {} });
          var before = subs.length;
          chosen.forEach(function (id) {
            var f = favourites[id - FAV];
            if (id >= FAV && f && f.category) watchReading(id, f, f.index);
          });
          favSubs = subs.splice(before);   // the favourites' own subscriptions, replaced when the favourites change
        },
        onError: function () {} }));
    } catch (e) {}
  }
  push();
}

module.exports = { update: update, forPage: forPage, shortLabel: shortLabel, textOf: textOf, bytes: bytes,
  FIRST: FIRST, FAV: FAV };
