// The clouds on the map: how cloudy it is now at 36 x 14 points all over the world, 10 degrees apart. The request is the
// same for everybody and says nothing about where you are.
var store = require('./store');
var getText = require('./web').getText;
var send = require('./watch').send;

var KEY = 'clouds';   // {at, grid: 504 numbers from 0 to 255}
var KEEP_MS = 6 * 3600 * 1000;
var ROWS = 14, COLUMNS = 36;   // the first at 75 north, 175 west, as in map_shading.c
var isAsking = false;   // starting up asks twice: for the settings, then for the place

function gridPoints() {
  var points = [];
  for (var row = 0; row < ROWS; row++) {
    for (var column = 0; column < COLUMNS; column++) points.push([75 - 10 * row, -175 + 10 * column]);
  }
  return points;
}

function toByte(point) {
  var percent = point && point.current && point.current.cloud_cover;
  return isFinite(percent) ? Math.max(0, Math.min(255, Math.round(percent * 2.55))) : 0;
}

function update() {
  if (isAsking || !store.isOn(store.settings().CLOUDS)) return;
  var cache = store.read(KEY), count = ROWS * COLUMNS;
  if (cache && Array.isArray(cache.grid) && cache.grid.length === count && Date.now() - cache.at < KEEP_MS) {
    send({ CLOUD_GRID: cache.grid });
    return;
  }
  var points = gridPoints();
  var url = 'https://api.open-meteo.com/v1/forecast?latitude=' + points.map(function (point) { return point[0]; }).join(',') +
    '&longitude=' + points.map(function (point) { return point[1]; }).join(',') + '&current=cloud_cover&cell_selection=nearest';
  isAsking = true;
  getText(url, function (text) {
    isAsking = false;
    var answer = JSON.parse(text);
    if (!Array.isArray(answer) || answer.length !== count) {
      store.log('clouds: unexpected reply');
      return;
    }
    var grid = answer.map(toByte);
    store.write(KEY, { at: Date.now(), grid: grid });
    send({ CLOUD_GRID: grid });
  }, function (reason) {
    isAsking = false;
    store.log('clouds: ' + reason);
  });
}

module.exports = { update: update };
