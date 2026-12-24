// How far compass north is from true north here (wmm.js), and newer data for that when there is some.
//
// The World Magnetic Model is replaced every five years: WMM2025 runs to 2030. The newest official file is kept in this
// project's repository as data/WMM.COF, so that a face nobody updates any more still gets it. The phone looks once a
// month. The request says nothing about you.
var store = require('./store');
var getText = require('./web').getText;
var wmm = require('./wmm');

var URL = 'https://raw.githubusercontent.com/882352340891237/last-light/main/data/WMM.COF';
var KEY = 'wmm';   // {at, text: a model newer than the built-in one, or ''}
var CHECK_MS = 30 * 24 * 3600 * 1000;
var YEAR_MS = 365.25 * 24 * 3600 * 1000;

function loadModel() {
  var cache = store.read(KEY), text = (cache && cache.text) || '';
  if (text) wmm.setModel(text);
  if (cache && Date.now() - cache.at < CHECK_MS) return;
  getText(URL, function (newText) {
    if (parseFloat(newText) > wmm.modelEpoch() && wmm.setModel(newText)) text = newText;
    store.write(KEY, { at: Date.now(), text: text });
  }, function (reason) { store.log('magnetic model: ' + reason); });
}

function declinationX10(latitude, longitude) {
  var now = new Date(), year = now.getUTCFullYear();
  try {
    return Math.round(wmm.declination(latitude, longitude, year + (now - Date.UTC(year, 0, 1)) / YEAR_MS) * 10);
  } catch (error) {
    return 0;
  }
}

module.exports = { loadModel: loadModel, declinationX10: declinationX10 };
