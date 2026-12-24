// The cities on the world time screen.
var timeZones = require('./time_zones');
var watch = require('./watch');

var OWN_CITIES = ['LON', 'NYC', 'LAX', 'TYO', 'SYD', 'DXB'];   // until you pick others
var CITIES_PER_MESSAGE = 25;   // about half of what the watch's inbox holds

function textBytes(text, size) {   // always with a 0 at the end
  var bytes = [];
  for (var i = 0; i < size; i++) bytes.push(i < size - 1 && i < text.length ? text.charCodeAt(i) & 127 : 0);
  return bytes;
}

// 28 bytes, exactly as the watch keeps a city (City in time_zones.h).
function cityBytes(id) {
  var zone = timeZones.zone(id), clock = timeZones.zoneInfo(id, Date.now());
  var bytes = textBytes(id, 4).concat(textBytes(zone.name, 12));
  [zone.lat * 100, zone.lon * 100, clock.off, clock.off2].forEach(function (number) {
    bytes = bytes.concat(watch.int16Bytes(Math.round(number)));
  });
  return bytes.concat(watch.int32Bytes(clock.next | 0));
}

function sendOwnCities(settings) {
  var bytes = [];
  OWN_CITIES.forEach(function (original, i) {
    var picked = settings['WORLD' + (i + 1)], id = picked === undefined ? original : picked;
    if (id && timeZones.zone(id)) bytes = bytes.concat(cityBytes(id));
  });
  watch.send({ WORLD: bytes.length ? bytes : [0] });
}

// The cities of Casio's world time watches. Each message starts with the number of its first city and of all of them.
function sendCasioCities() {
  var ids = timeZones.casio;
  for (var first = 0; first < ids.length; first += CITIES_PER_MESSAGE) {
    var bytes = [first, ids.length];
    ids.slice(first, first + CITIES_PER_MESSAGE).forEach(function (id) { bytes = bytes.concat(cityBytes(id)); });
    watch.send({ CASIO: bytes });
  }
}

function sendCities(settings) {
  sendOwnCities(settings);
  sendCasioCities();
}

module.exports = { send: sendCities };
