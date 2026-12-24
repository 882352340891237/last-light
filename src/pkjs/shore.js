// SPDX-License-Identifier: GPL-3.0-only
// The nearest sea to a position, worked out on the phone from the coastline in coast_data.js. Nothing is sent.
// It's a part of the Tides plugin's src/coast.js (github.com/882352340891237/pebble-plugins). Fix bugs in both.

var COAST_DATA = require('./coast_data');
var stations = require('./tide_stations');
var SEA_REACH_KM = 100;
var KM_PER_DEGREE = 111.2;

var coastTiles = {};   // decoded so far, by "south,west"

// The lines of one square degree: [{station, ys, xs}], in degrees. station is an index, or -1 for none.
function coastTile(south, west) {
  var key = south + ',' + west;
  if (coastTiles[key]) return coastTiles[key];
  var lines = [];
  var text = COAST_DATA.tiles[key];
  if (text) {
    var bytes = atob(text);
    var place = 0;
    var next = function () {
      var number = 0;
      var shift = 0;
      var byte;
      do {
        byte = bytes.charCodeAt(place++);
        number |= (byte & 127) << shift;
        shift += 7;
      } while (byte & 128);
      return number;
    };
    var step = function () {
      var number = next();
      return number & 1 ? -(number + 1) / 2 : number / 2;
    };
    while (place < bytes.length) {
      var line = { station: next() - 1, ys: [], xs: [] };
      var count = next();
      var y = next();
      var x = next();
      for (var i = 0; i < count; i++) {
        if (i) {
          y += step();
          x += step();
        }
        line.ys.push(south + y / COAST_DATA.unitsPerDegree);
        line.xs.push(west + x / COAST_DATA.unitsPerDegree);
      }
      lines.push(line);
    }
  }
  coastTiles[key] = lines;
  return lines;
}

function wrapLongitude(longitude) {
  return ((longitude + 540) % 360 + 360) % 360 - 180;
}

// The square degrees with a coast within reachKm, nearest first: [{south, west, km}].
function tilesAround(latitude, longitude, kmPerLongitude, reachKm) {
  var tiles = [];
  var rows = reachKm / KM_PER_DEGREE;
  var columns = Math.min(180, reachKm / kmPerLongitude);
  for (var south = Math.floor(latitude - rows); south <= Math.floor(latitude + rows); south++) {
    for (var west = Math.floor(longitude - columns); west <= Math.floor(longitude + columns); west++) {
      var wrapped = wrapLongitude(west);
      if (!COAST_DATA.tiles[south + ',' + wrapped]) continue;
      var north = Math.max(south - latitude, 0, latitude - south - 1) * KM_PER_DEGREE;
      var east = Math.max(west - longitude, 0, longitude - west - 1) * kmPerLongitude;
      var km = Math.sqrt(north * north + east * east);
      if (km <= reachKm) tiles.push({ south: south, west: wrapped, km: km });
    }
  }
  return tiles.sort(function (a, b) { return a.km - b.km; });
}

// Returns {km, latitude, longitude, station}, or null. station is the number of the station nearest to that shore by
// water, or -1.
function nearestSea(latitude, longitude) {
  var kmPerLongitude = KM_PER_DEGREE * Math.max(0.02, Math.cos(latitude * Math.PI / 180));
  var best = null;
  tilesAround(latitude, longitude, kmPerLongitude, SEA_REACH_KM).forEach(function (tile) {
    if (best && tile.km > best.km) return;
    coastTile(tile.south, tile.west).forEach(function (line) {
      // Everything in km from the position.
      var ax = wrapLongitude(line.xs[0] - longitude) * kmPerLongitude;
      var ay = (line.ys[0] - latitude) * KM_PER_DEGREE;
      for (var i = 1; i < line.xs.length; i++) {
        var bx = wrapLongitude(line.xs[i] - longitude) * kmPerLongitude;
        var by = (line.ys[i] - latitude) * KM_PER_DEGREE;
        var dx = bx - ax;
        var dy = by - ay;
        var length = dx * dx + dy * dy;
        var along = length ? Math.max(0, Math.min(1, -(ax * dx + ay * dy) / length)) : 0;
        var x = ax + along * dx;
        var y = ay + along * dy;
        var km = Math.sqrt(x * x + y * y);
        // How squarely the shore is seen, and from which side: land is on the left, so land is positive.
        var side = length && km ? (dy * x - dx * y) / (Math.sqrt(length) * km) : 0;
        // Two steps that share the nearest corner tie, and the one seen more squarely knows the side. When both see it
        // the same, as at the tip of a spit drawn as one line, land is the better guess.
        if (!best || km < best.km - 1e-6 ||
            (km < best.km + 1e-6 && Math.abs(side) + (side > 0 ? 0.05 : 0) > Math.abs(best.side) + (best.side > 0 ? 0.05 : 0))) {
          best = { km: km, x: x, y: y, side: side, station: line.station };
        }
        ax = bx;
        ay = by;
      }
    });
  });
  if (!best || best.km > SEA_REACH_KM) return null;
  return {
    km: best.km,
    latitude: latitude + best.y / KM_PER_DEGREE,
    longitude: wrapLongitude(longitude + best.x / kmPerLongitude),
    station: best.station
  };
}

// The coastline data numbers the tide stations of all services in one row, in this order.
var SERVICES = [
  { name: 'chs', count: stations.chs.length / 3 }, { name: 'linz', count: stations.linz.length },
  { name: 'ie', count: stations.ie.length }, { name: 'noaa', count: stations.noaa.length / 3 }
];

// Station number -> {service, index}: which entry of that service's list in tide_stations.js. null for no station.
function stationAt(number) {
  var total = SERVICES.reduce(function (sum, service) { return sum + service.count; }, 0);
  if (number < 0 || total !== COAST_DATA.stationCount) return null;   // the lists changed since the data was built
  for (var i = 0; i < SERVICES.length; i++) {
    if (number < SERVICES[i].count) return { service: SERVICES[i].name, index: number };
    number -= SERVICES[i].count;
  }
  return null;
}

module.exports = {
  // nearest(latitude, longitude): {lat, lon, km, station} of the closest shore, or null with none within 100 km. station
  // is the official station nearest to that shore by water, not across land, or null.
  nearest: function (latitude, longitude) {
    var sea = nearestSea(latitude, longitude);
    return sea && { lat: sea.latitude, lon: sea.longitude, km: sea.km, station: stationAt(sea.station) };
  }
};
