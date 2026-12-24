// Your height above the sea and the climbing you've done today, from the phone's GPS. Only ever sent to the watch.
var store = require('./store');
var send = require('./watch').send;

var KEY = 'elev';   // {day, ref: the last turning point, gain, now, at}
var CLIMB_STEP = 15;   // metres: less than this is GPS noise
var WORST_ACCURACY = 50;

function dayNumber(date) { return date.getFullYear() * 400 + date.getMonth() * 32 + date.getDate(); }

// A climb counts once you're CLIMB_STEP above the lowest point since the last one that counted.
function note(coordinates) {
  var altitude = coordinates.altitude;
  if (altitude === null || altitude === undefined || !isFinite(altitude)) return;
  if (coordinates.altitudeAccuracy > WORST_ACCURACY) return;
  var today = dayNumber(new Date()), state = store.read(KEY);
  if (!state || state.day !== today || !isFinite(state.ref)) state = { day: today, ref: altitude, gain: 0 };
  if (altitude >= state.ref + CLIMB_STEP) {
    state.gain += altitude - state.ref;
    state.ref = altitude;
  } else if (altitude <= state.ref - CLIMB_STEP) {
    state.ref = altitude;
  }
  state.now = altitude;
  state.at = Date.now();
  store.write(KEY, state);
  send({ ELEV: Math.round(altitude), ELEV_GAIN: Math.round(state.gain) });
}

module.exports = { note: note };
