// The closest shore to a place, and the official tide station on the same water. Worked out on the phone from the
// coastline data in the app, so nothing is sent for it.
var store = require('./store');
var shore = require('./shore');
var stations = require('./tide_stations');
var distanceKm = require('./geo').distanceKm;

// The tide arrow, the choice of station and the preset schedule all ask about the same spot, so the last one is kept.
var last = { latitude: NaN, longitude: NaN, shore: null };

// {lat, lon, km, station: {service, index} or null}, or null with no coast within 100 km.
function closestShore(latitude, longitude) {
  if (latitude === last.latitude && longitude === last.longitude) return last.shore;
  var found = null;
  try { found = shore.nearest(latitude, longitude); } catch (error) { store.log('shore lookup ' + error); }
  last = { latitude: latitude, longitude: longitude, shore: found };
  return found;
}

// tide_stations.js has a flat list of id, latitude and longitude for the services with thousands of stations, and a
// list of threes for the others.
function isFlat(list) { return !Array.isArray(list[0]); }

function stationCount(service) { return isFlat(stations[service]) ? stations[service].length / 3 : stations[service].length; }

function station(service, index) {
  var list = stations[service], row = isFlat(list) ? list.slice(index * 3, index * 3 + 3) : list[index];
  return row && row.length ? { service: service, id: row[0], latitude: row[1] / 1000, longitude: row[2] / 1000 } : null;
}

// The station nearest to the closest shore by water, not across a neck of land; or null.
function stationByWater(closest) {
  return closest && closest.station ? station(closest.station.service, closest.station.index) : null;
}

// The station nearest in a straight line, with its km; or null with none within half a degree of latitude.
function nearestStation(service, latitude, longitude) {
  var best = null;
  for (var i = 0; i < stationCount(service); i++) {
    var candidate = station(service, i);
    if (Math.abs(candidate.latitude - latitude) > 0.5) continue;
    candidate.km = distanceKm(latitude, longitude, candidate.latitude, candidate.longitude);
    if (!best || candidate.km < best.km) best = candidate;
  }
  return best;
}

module.exports = { closestShore: closestShore, stationByWater: stationByWater, nearestStation: nearestStation };
