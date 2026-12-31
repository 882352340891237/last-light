// The settings as the watch gets them, and sending them.
var store = require('./store');
var watch = require('./watch');
var timeZones = require('./time_zones');

// Sent as one number each, under the same name as on the settings page. COMPASS and WROW1 have left the page, but the
// watch still follows them for people who set them before that.
var NUMBERS = [
  // the map
  'BIG_MAP', 'BIG_STATUS', 'MAP_STYLE', 'MAP_PROJ', 'MAP_BORDER', 'MAP_ROUND', 'RELIEF', 'SNOW', 'SEASONS', 'TWILIGHT_LINE', 'NIGHT',
  'CLOUDS', 'CLOUD_STYLE', 'CROSS', 'POP_ORDER', 'POP_STYLE', 'POP_BOX', 'POP_CORNER',
  // rows, time and date
  'ROW1', 'ROW2', 'ROW3', 'ROW4', 'ROW5', 'POS_MAP', 'POS_TIME', 'TLA', 'TLB', 'SUN_MID', 'STATUS_X', 'TIDE_GRAPH', 'TIDE_HTS',
  'DATE_L', 'DATE_R', 'CLOCK24', 'AMPM_RIGHT', 'TIME_SIZE', 'SECONDS', 'SECONDS_SIZE', 'ICON_STYLE', 'GREY_LBL', 'BOX_COL', 'BOX_SUN', 'BOX_INK', 'FACE_COL', 'FACE_INK',
  // units
  'UNITS', 'TEMP_UNIT', 'WIND_UNIT', 'PRESS_UNIT', 'DAY_FMT', 'FEELS',
  // full-screen views
  'WROW1', 'WROW2', 'WROW3', 'WZONE', 'HEALTH_CHART', 'STEP_GOAL', 'SLEEP_GOAL', 'VIEW_SECS', 'VIEW_LIGHT', 'COMPASS',
  'COMPASS_SECS', 'FLICK1', 'APP_START', 'APP_QUIT', 'TAP_ROWS', 'G_TAPMAP', 'G_TAPTIME', 'G_UP', 'G_DOWN', 'G_LEFT', 'G_RIGHT',
  // buzzes and chimes
  'VIBE_BT', 'HOUR_BUZZ', 'BUZZ_LEN', 'BUZZ_SPEED', 'CHIME_TUNE', 'CHIME_VOL', 'MOVE_BUZZ'
];

var CUSTOM_ROW_ITEMS = [1, 5, 7, 6, 9, 10, 11, 12, 13, 17, 14, 0, 18, 8, 16, 0];   // the defaults, row by row
var MAP_POPUPS = 8;
var RESET_KEY = 'll-reset';   // true from a reset until the watch has taken it

// What the watch confirmed last for each value, as JSON, so that a live change only sends what differs.
var confirmed = {};

function isEmpty(value) { return value === undefined || value === ''; }
function toWhole(value) { return parseInt(value, 10) || 0; }

function toNumber(name, value) {
  if (typeof value === 'boolean') return value ? 1 : 0;
  if (name === 'SLEEP_GOAL') return Math.round((parseFloat(value) || 8) * 60);   // hours on the page, minutes on the watch
  return toWhole(value);
}

function customRows(settings) {
  return CUSTOM_ROW_ITEMS.map(function (original, i) {
    var item = settings['CR' + (Math.floor(i / 4) + 1) + (i % 4 + 1)];
    return isEmpty(item) ? original : toWhole(item);
  });
}

function mapPopups(settings) {
  var items = [];
  for (var i = 1; i <= MAP_POPUPS; i++) items.push(toWhole(settings['MAP_ITEM' + i]));
  return items;
}

function countdownDate(settings) {   // yyyymmdd, or 0 for none
  var parts = /^(\d{4})-(\d{2})-(\d{2})$/.exec(typeof settings.CD_DATE === 'string' ? settings.CD_DATE : '');
  return parts ? parseInt(parts[1] + parts[2] + parts[3], 10) : 0;
}

function countdownName(settings) {
  var name = typeof settings.CD_NAME === 'string' ? settings.CD_NAME.trim() : '';
  return (name || 'DAYS').toUpperCase().replace(/[^ -~]/g, '').slice(0, 7);
}

function forWatch(settings) {
  var values = {};
  NUMBERS.forEach(function (name) {
    if (!isEmpty(settings[name])) values[name] = toNumber(name, settings[name]);
  });
  if (values.POP_BOX === undefined && store.isOn(settings.POP_JOIN)) values.POP_BOX = 2;   // before 0.6.8 "joined" was a switch
  values.CUSTOM = customRows(settings);
  values.CD_DATE = countdownDate(settings);
  values.CD_NAME = countdownName(settings);
  values.MAP_ITEMS = mapPopups(settings);
  var second = timeZones.zoneInfo(typeof settings.SECOND_TZ === 'string' ? settings.SECOND_TZ : 'UTC', Date.now());
  values.SECOND_OFF = second.off;
  values.SECOND_OFF2 = second.off2;
  values.SECOND_NEXT = second.next;
  return values;
}

// All the settings in one message come close to what the watch's inbox holds (1,024 bytes), and it could refuse them.
var MOST_IN_A_MESSAGE = 45;

// A reset has to come before the settings, which leave out what's at its default. When the watch is out of reach it goes
// with the next ones instead, even if that's another day.
function sendReset() {
  confirmed = {};
  watch.send({ RESET: 1 }, function (hasArrived) {
    if (!hasArrived) return;
    confirmed = {};   // also what was still on its way when this was asked for
    store.write(RESET_KEY, false);
  });
}

// done, if given, is called with whether the watch took everything.
function sendValues(values, done) {
  var names = Object.keys(values), haveAllArrived = true;
  var split = names.length > MOST_IN_A_MESSAGE ? Math.ceil(names.length / 2) : names.length;
  var parts = [names.slice(0, split), names.slice(split)].filter(function (part) { return part.length; });
  var waiting = parts.length;
  if (!waiting && done) done(true);
  parts.forEach(function (part) {
    var message = {};
    part.forEach(function (name) { message[name] = values[name]; });
    watch.send(message, function (hasArrived) {
      part.forEach(function (name) {
        if (hasArrived) confirmed[name] = JSON.stringify(values[name]);
        else delete confirmed[name];
      });
      haveAllArrived = haveAllArrived && hasArrived;
      if (!--waiting && done) done(haveAllArrived);
    });
  });
}

function sendAll(settings) {
  if (store.read(RESET_KEY)) sendReset();
  sendValues(forWatch(settings));
}

function sendChanged(settings, done) {
  if (store.read(RESET_KEY)) sendReset();
  var values = forWatch(settings), changed = {};
  Object.keys(values).forEach(function (name) {
    if (confirmed[name] !== JSON.stringify(values[name])) changed[name] = values[name];
  });
  sendValues(changed, done);
}

// Back to the defaults, which the watch has too. Goes out with the settings, which are always sent after it.
function reset() { store.write(RESET_KEY, true); }

module.exports = { sendAll: sendAll, sendChanged: sendChanged, reset: reset };
