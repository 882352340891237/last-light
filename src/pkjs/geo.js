// Distances and directions on the globe, and the grid that keeps your position private.
var EARTH_RADIUS_KM = 6371;
var RADIANS = Math.PI / 180;

function wrapLongitude(longitude) { return ((longitude + 180) % 360 + 360) % 360 - 180; }

function distanceKm(latitudeA, longitudeA, latitudeB, longitudeB) {   // right for places near each other
  var east = wrapLongitude(longitudeB - longitudeA) * RADIANS * Math.cos((latitudeA + latitudeB) / 2 * RADIANS);
  var north = (latitudeB - latitudeA) * RADIANS;
  return Math.sqrt(east * east + north * north) * EARTH_RADIUS_KM;
}

function bearing(latitudeA, longitudeA, latitudeB, longitudeB) {   // whole degrees clockwise from north, from A to B
  var turn = (longitudeB - longitudeA) * RADIANS;
  var a = latitudeA * RADIANS, b = latitudeB * RADIANS;
  var east = Math.sin(turn) * Math.cos(b);
  var north = Math.cos(a) * Math.sin(b) - Math.sin(a) * Math.cos(b) * Math.cos(turn);
  return Math.round((Math.atan2(east, north) / RADIANS + 360) % 360) % 360;
}

// Privacy: a position sent off the phone is always the centre of a cell of a fixed grid, about 1 km across (0.01
// degrees of latitude, and as many of longitude as make it square there). The grid never moves and nothing is random:
// noise could be averaged away over many requests, but the same cell again tells nothing new.
function snapToGrid(latitude, longitude) {
  var HEIGHT = 0.01;
  var centreLatitude = (Math.floor(latitude / HEIGHT) + 0.5) * HEIGHT;
  var width = HEIGHT / Math.max(0.05, Math.cos(centreLatitude * RADIANS));
  width = 360 / Math.max(1, Math.round(360 / width));   // a whole number of cells around the globe
  var column = Math.floor((((longitude + 180) % 360) + 360) % 360 / width);
  return [centreLatitude, (column + 0.5) * width - 180];
}

// The two numbers as every service takes them, or lists of them for several places.
function query(places) {
  return 'latitude=' + places.map(function (place) { return place[0].toFixed(3); }).join(',') +
    '&longitude=' + places.map(function (place) { return place[1].toFixed(3); }).join(',');
}

module.exports = { distanceKm: distanceKm, bearing: bearing, snapToGrid: snapToGrid, query: query };
