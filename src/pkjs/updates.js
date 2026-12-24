// What to send the watch, and when: everything about the place you're at, and everything that follows from the settings.
var store = require('./store');
var clouds = require('./clouds');
var extras = require('./extras');
var holidays = require('./holidays');
var location = require('./location');
var magnetic = require('./magnetic');
var phoneBattery = require('./phone_battery');
var plugins = require('./plugins');
var tides = require('./tides');
var watch = require('./watch');
var watchSettings = require('./watch_settings');
var worldClocks = require('./world_clocks');

var MINUTE_MS = 60 * 1000;

// ---- The place

var isRefreshing = false;
var refreshAgain = false;   // something changed while the place was being looked up
var unansweredTimer = null;
var refreshedAt = 0;
var retries = 0;

function endRefresh() {
  clearTimeout(unansweredTimer);
  isRefreshing = false;
  if (!refreshAgain) return;
  refreshAgain = false;
  refreshPlace(true);
}

function sendPlace(latitude, longitude) {
  var message = { LAT: Math.round(latitude * 1e4), LON: Math.round(longitude * 1e4), DECL: magnetic.declinationX10(latitude, longitude) };
  watch.send(message, function () {
    var settings = store.settings();
    clouds.update();
    tides.update(latitude, longitude);
    extras.update(latitude, longitude);
    holidays.update(latitude, longitude, settings.HOL_MODE, settings.HOL_PLACE);
    endRefresh();
  });
}

// A new install may still be waiting for the location permission. Asking again after 1, 2, 4 ... 32 minutes beats a face
// without sun, moon and tides until the next hourly refresh.
function retryLater() {
  var MOST_RETRIES = 6;
  endRefresh();
  if (!isRefreshing && retries < MOST_RETRIES) setTimeout(function () { refreshPlace(true); }, MINUTE_MS * Math.pow(2, retries++));
}

// One at a time, and at most once a minute unless isForced: starting up, the watch's hello and a save come together.
// A forced one during another, such as for a place typed just now, runs after it.
function refreshPlace(isForced) {
  if (isRefreshing) {
    refreshAgain = refreshAgain || !!isForced;
    return;
  }
  if (!isForced && Date.now() - refreshedAt < MINUTE_MS) return;
  isRefreshing = true;
  refreshedAt = Date.now();
  unansweredTimer = setTimeout(endRefresh, MINUTE_MS);   // in case the phone never answers
  location.find(sendPlace, retryLater);
}

// ---- The settings

function sendSettings() {
  var settings = store.settings();
  watchSettings.sendAll(settings);
  worldClocks.send(settings);
  plugins.update(settings);
  phoneBattery.update();
  clouds.update();
}

module.exports = { refreshPlace: refreshPlace, sendSettings: sendSettings };
