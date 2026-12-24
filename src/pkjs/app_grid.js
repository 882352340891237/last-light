// The app version's grid of nine tiles that open other watch apps or Last Light's own screens. The Pebble app's Watch
// State plugin lists what's on the watch (which needs the ReadApps permission) and opens one (LaunchApps).
var store = require('./store');
var send = require('./watch').send;
var IS_APP = require('./app_mode');
var log = store.log;

var KEY = 'll-apps';   // [{id, name, type}]
var WATCH_STATE_PLUGIN = '00000000-0000-0000-0001-000000000007';
var TILES = 9;

// Picked as "ll:" and the VIEW_ number in settings.h. tile: a name that breaks better over two lines.
var OWN_SCREENS = [
  { view: 3, name: 'World time' }, { view: 4, name: 'Sun and moon' }, { view: 12, name: 'Sky' },
  { view: 16, name: 'Sky map' }, { view: 5, name: 'Weather' }, { view: 7, name: 'Tides' }, { view: 6, name: 'Health' },
  { view: 8, name: 'Calendar' }, { view: 1, name: 'Weeks' }, { view: 2, name: 'Compass' }, { view: 10, name: 'Big compass' },
  { view: 14, name: 'Stopwatch', tile: 'Stop watch' }, { view: 15, name: 'Timer' }, { view: 13, name: 'Feel time' }
];

function installedApps() { return store.read(KEY) || []; }

// With nothing picked: the first watch apps, in the Pebble app's order.
function defaultTiles() {
  return installedApps().filter(function (app) {
    return app.type === 'watchapp' && !/^Last Light/.test(app.name);
  }).slice(0, TILES);
}

function tiles() {   // null for an empty one
  var settings = store.settings(), byId = {}, picked = [];
  installedApps().forEach(function (app) { byId[app.id] = app; });
  OWN_SCREENS.forEach(function (screen) { byId['ll:' + screen.view] = { name: screen.tile || screen.name, view: screen.view }; });
  for (var i = 1; i <= TILES; i++) picked.push(byId[settings['APP' + i]] || null);
  return picked.some(function (tile) { return tile; }) ? picked : defaultTiles();
}

// The names, with | between them. A screen of our own is "#<view><name>": the watch opens it by itself.
function sendTiles() {
  if (!IS_APP) return;
  var names = tiles().map(function (tile) {
    if (!tile) return '';
    return tile.view ? '#' + tile.view + tile.name.slice(0, 12) : tile.name.replace(/[|#]/g, '/').slice(0, 15);
  });
  while (names.length < TILES) names.push('');
  send({ LAUNCH_NAMES: names.join('|') });
}

function shortText(property) { return property && property.shortText && property.shortText.text; }

function subscribe() {
  if (!IS_APP || !Pebble.subscribeToSource) return;
  try {
    Pebble.subscribeToSource({
      category: 'watch',
      item: 'app',
      onData: function (news) {
        store.write(KEY, (news.instances || []).map(function (instance) {
          var properties = instance.properties || {};
          return { id: instance.instanceId, name: shortText(properties.name) || '?', type: shortText(properties.type) || '' };
        }));
        sendTiles();
      },
      onError: function (error) { log('app list: ' + (error && error.code)); }
    });
  } catch (error) { log('app list: ' + error); }
}

function launch(index) {
  var tile = tiles()[index];
  if (!tile || tile.view || !Pebble.invokeAction) return;
  Pebble.invokeAction({ plugin: WATCH_STATE_PLUGIN, action: 'launch_app', args: { uuid: tile.id, instanceId: tile.id } })
    .then(function (result) {
      log('launch ' + tile.name + (result && result.ok ? ' ok' : ' failed: ' + (result && result.code)));
    }, function (error) { log('launch failed: ' + error); });
}

// ---- For the settings page

function options() {
  var list = [{ label: 'Empty', value: '' }];
  OWN_SCREENS.forEach(function (screen) { list.push({ label: 'Last Light: ' + screen.name, value: 'll:' + screen.view }); });
  installedApps().slice().sort(function (a, b) { return a.name.localeCompare(b.name); }).forEach(function (app) {
    list.push({ label: app.name + (app.type === 'watchface' ? ' (face)' : ''), value: app.id });
  });
  return list;
}

// Until something is picked, the page gets the tiles that the grid shows by itself, so that they can be changed.
function fillSettings() {
  var settings = store.settings();
  for (var i = 1; i <= TILES; i++) if (settings['APP' + i]) return;
  defaultTiles().forEach(function (app, index) { settings['APP' + (index + 1)] = app.id; });
  store.saveSettings(settings);
}

module.exports = { subscribe: subscribe, send: sendTiles, launch: launch, options: options, fillSettings: fillSettings };
