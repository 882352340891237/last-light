// Where you are: from the phone, or typed on the settings page.
var store = require('./store');
var elevation = require('./elevation');
var log = store.log;

var LAST_KEY = 'lastpos';   // [latitude, longitude]
var TIMEOUT_MS = 15000;

var current = null;   // [latitude, longitude] once known

// A typed latitude or longitude in degrees. Takes a decimal comma ("51,48") and N, S, E or W ("0.01 W") as well as a
// plain number; NaN for anything else, so that a half-read number never puts you in the wrong place.
function parseCoordinate(text) {
  var parts = /^([-+\u2212]?)(\d+(?:[.,]\d*)?)\s*\u00b0?\s*([NSEW]?)$/i.exec(String(text).trim());
  if (!parts) return NaN;
  var isNegative = (parts[1] && parts[1] !== '+') || /[SW]/i.test(parts[3]);
  return parseFloat(parts[2].replace(',', '.')) * (isNegative ? -1 : 1);
}

function isTyped(settings) { return String(settings.LOC_MODE) === '1'; }

function typedPosition() {
  var settings = store.settings();
  if (!isTyped(settings) || settings.LOC_LAT === undefined || settings.LOC_LAT === '' || settings.LOC_LON === '') return null;
  var latitude = parseCoordinate(settings.LOC_LAT), longitude = parseCoordinate(settings.LOC_LON);
  if (Math.abs(latitude) <= 90 && Math.abs(longitude) <= 180) return [latitude, longitude];
  log('manual location out of range, using the phone');
  return null;
}

// Calls found(latitude, longitude), or failed().
function find(found, failed) {
  function use(position) {
    current = position;
    found(position[0], position[1]);
  }
  var typed = typedPosition();
  if (typed) {
    use(typed);
    return;
  }
  navigator.geolocation.getCurrentPosition(function (position) {
    var here = [position.coords.latitude, position.coords.longitude];
    store.write(LAST_KEY, here);
    elevation.note(position.coords);
    use(here);
  }, function () {
    var last = store.read(LAST_KEY);
    if (last) {
      use(last);
      return;
    }
    log('no location');
    failed();
  }, { timeout: TIMEOUT_MS, maximumAge: 10 * 60 * 1000 });
}

function sampleElevation() {
  if (isTyped(store.settings())) return;
  navigator.geolocation.getCurrentPosition(function (position) { elevation.note(position.coords); }, function () {},
    { timeout: TIMEOUT_MS, maximumAge: 5 * 60 * 1000 });
}

module.exports = { find: find, sampleElevation: sampleElevation, current: function () { return current; } };
