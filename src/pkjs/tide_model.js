// High and low waters from Open-Meteo's ocean model, which covers every coast. A tide is {t: UTC seconds, hi, level: in
// metres}; that's also how they are stored.
var store = require('./store');
var geo = require('./geo');
var getText = require('./web').getText;

// Two turns closer together than this are the same slack water, split by rounding.
var SMALLEST_RANGE = 0.05;   // metres
var SHORTEST_GAP = 2 * 3600;

// The highs and lows in a row of water levels. Each is placed between the samples with a parabola through the three
// around it.
function findTurns(times, levels) {
  var turns = [];
  for (var i = 1; i < levels.length - 1; i++) {
    var before = levels[i - 1], level = levels[i], after = levels[i + 1];
    if (before === null || level === null || after === null) continue;
    var isHigh = level > before && level >= after, isLow = level < before && level <= after;
    if (!isHigh && !isLow) continue;
    var curve = before - 2 * level + after;
    var offset = curve ? Math.max(-0.5, Math.min(0.5, 0.5 * (before - after) / curve)) : 0;
    var turn = { t: Math.round(times[i] + offset * (times[i + 1] - times[i])), hi: isHigh, level: level };
    var previous = turns[turns.length - 1];
    if (!previous || previous.hi !== isHigh) turns.push(turn);
    else if (isHigh ? level > previous.level : level < previous.level) turns[turns.length - 1] = turn;   // a flat top, split in two
  }
  return withoutRipples(turns);
}

// Removes the smallest false pair of a high and a low, until every pair could be a real tide.
function withoutRipples(turns) {
  for (;;) {
    var smallest = -1, smallestRange = Infinity;
    for (var i = 0; i + 1 < turns.length; i++) {
      var range = Math.abs(turns[i + 1].level - turns[i].level), gap = turns[i + 1].t - turns[i].t;
      if ((range < SMALLEST_RANGE || gap < SHORTEST_GAP) && range < smallestRange) {
        smallestRange = range;
        smallest = i;
      }
    }
    if (smallest < 0) return turns;
    turns.splice(smallest, 2);
  }
}

// The model has nothing for a cell on land. For someone a little inland this asks about 16 more places in the same
// request, on circles of about 15 and 30 km. Farther inland there are no tides.
function placesToAsk(latitude, longitude) {
  var places = [[latitude, longitude]], stretch = 1 / Math.max(0.2, Math.cos(latitude * Math.PI / 180));
  [0.14, 0.28].forEach(function (radius) {
    for (var i = 0; i < 8; i++) {
      var angle = i * Math.PI / 4;
      var north = latitude + radius * Math.cos(angle), east = longitude + radius * stretch * Math.sin(angle);
      places.push([Math.max(-89.9, Math.min(89.9, north)), (east + 540) % 360 - 180]);
    }
  });
  return places;
}

// Open-Meteo's sea level runs about 30 minutes early, as if averages over an hour were stamped at its start: official
// predictions at 190 ports in three countries are 28 to 35 minutes later on open coasts.
var MODEL_LAG_SECONDS = 30 * 60;

function turnsAt(answer) {
  var quarters = answer.minutely_15 && answer.minutely_15.sea_level_height_msl, hours = answer.hourly && answer.hourly.sea_level_height_msl;
  var turns = [];
  var isKnown = function (level) { return level !== null; }, A_DAY_OF_QUARTERS = 96;
  if (quarters && quarters.filter(isKnown).length > A_DAY_OF_QUARTERS) turns = findTurns(answer.minutely_15.time, quarters);
  if (turns.length < 4 && hours) turns = findTurns(answer.hourly.time, hours);
  turns.forEach(function (turn) { turn.t += MODEL_LAG_SECONDS; });
  return turns;
}

// Calls done(turns, sea): the tides of the nearest cell that has any, and where that is as [latitude, longitude]. Both
// are empty, [] and null, far from the sea.
//
// Everything here goes by the centre of your 1 km cell, not by you: 17 places that each follow from where exactly you are
// would give you away far closer than the one cell does.
function fetchModelTides(exactLatitude, exactLongitude, done, failed) {
  var cell = geo.snapToGrid(exactLatitude, exactLongitude), latitude = cell[0], longitude = cell[1];
  var url = 'https://marine-api.open-meteo.com/v1/marine?' + geo.query(placesToAsk(latitude, longitude)) +
    '&minutely_15=sea_level_height_msl&hourly=sea_level_height_msl&past_days=1&forecast_days=8' +
    '&timeformat=unixtime&timezone=GMT&cell_selection=sea';
  getText(url, function (text) {
    var answers = JSON.parse(text), best = { km: Infinity, turns: [], sea: null };
    if (!Array.isArray(answers)) answers = [answers];
    answers.forEach(function (answer, i) {
      var turns = turnsAt(answer);
      if (turns.length < 2) return;
      // your own cell always wins
      var km = i === 0 ? 0 : geo.distanceKm(latitude, longitude, answer.latitude, answer.longitude);
      if (km >= best.km) return;
      var hasPlace = isFinite(answer.latitude) && isFinite(answer.longitude);
      best = { km: km, turns: turns, sea: hasPlace ? [answer.latitude, answer.longitude] : null };
    });
    if (!best.turns.length) store.log('no sea within about 30 km');
    done(best.turns, best.sea);
  }, function (reason) {
    store.log('Open-Meteo tides: ' + reason);
    failed(reason);
  });
}

module.exports = { fetch: fetchModelTides };
