// The weather from the Pebble app's own weather plugin. It asks for nothing itself: the plugin sends news as it comes.
var store = require('./store');
var watch = require('./watch');
var log = store.log;

var CONDITIONS = { sun: 0, partly_cloudy: 1, cloudy: 2, light_rain: 3, heavy_rain: 4, light_snow: 5, heavy_snow: 6,
  rain_and_snow: 7 };   // see weather_icon() on the watch
var OTHER_CONDITION = 8;
var PROPERTIES = ['temperature', 'feels_like', 'uv_index', 'precipitation', 'daily_precipitation', 'wind_speed',
  'wind_direction', 'condition_code', 'high', 'low', 'humidity', 'hourly_temperature', 'hourly_precipitation'];
var FORECAST_HOURS = 48;
var LIVE_MS = 2 * 3600 * 1000;   // with nothing new for this long, the plugin has stopped

var latest = null;   // the last message to the watch
var receivedAt = 0;
var subscription = null;

// ---- Reading the plugin's values: {value, unit}, or null

function numeric(property) { return property && property.numericValue ? property.numericValue : null; }

function toCelsius(number, unit) { return unit === '\u00b0F' ? (number - 32) * 5 / 9 : number; }

function celsius(property) {
  var value = numeric(property);
  return value ? toCelsius(value.value, value.unit) : null;
}

function kmh(property) {
  var value = numeric(property), KMH_PER_UNIT = { 'm/s': 3.6, 'km/h': 1, 'mph': 1.609344, 'knots': 1.852 };
  return value ? value.value * (KMH_PER_UNIT[value.unit] || 1) : null;
}

function plain(property) {
  var value = numeric(property);
  return value ? value.value : null;
}

function valueToday(property) {   // from one value a day
  var series = property && property.series;
  if (!series || !series.numericValue || !series.numericValue.values) return null;
  var day = series.start !== undefined && series.stepSec ? Math.floor((Date.now() / 1000 - series.start) / series.stepSec) : 0;
  var value = series.numericValue.values[day];
  return value === undefined ? null : value;
}

function hourlyValues(property) {
  var series = property && property.series, values = series && series.numericValue && series.numericValue.values;
  return Array.isArray(values) ? values : [];
}

function isNumber(value) { return value !== null && value !== undefined && isFinite(value); }

function condition(property) {
  var text = property && (property.longText || property.shortText), number = CONDITIONS[text && text.text];
  return number === undefined ? OTHER_CONDITION : number;
}

// ---- The message

// The start (local midnight), 48 temperatures in half degrees Celsius, so that whole degrees Fahrenheit survive, and 48
// chances of rain. 128 and 255 are for unknown.
function forecastBytes(properties) {
  var series = properties.hourly_temperature && properties.hourly_temperature.series;
  var temperatures = hourlyValues(properties.hourly_temperature), rain = hourlyValues(properties.hourly_precipitation);
  if (!series || !series.numericValue || !Array.isArray(series.numericValue.values) || !isFinite(series.start)) return null;
  var temperatureBytes = [], rainBytes = [];
  for (var hour = 0; hour < FORECAST_HOURS; hour++) {
    var halves = Math.round(toCelsius(temperatures[hour], series.numericValue.unit) * 2);
    temperatureBytes.push(isNumber(temperatures[hour]) ? Math.max(-127, Math.min(127, halves)) & 255 : 128);
    rainBytes.push(isNumber(rain[hour]) ? Math.max(0, Math.min(100, Math.round(rain[hour]))) : 255);
  }
  return watch.int32Bytes(series.start | 0).concat(temperatureBytes, rainBytes);
}

function now() { return Math.floor(Date.now() / 1000); }

function toMessage(properties) {
  var message = { WX_TIME: now() };
  function add(key, value, scale) {   // left out when unknown: the watch keeps what it has
    if (value !== null) message[key] = Math.round(value * scale);
  }
  function addOrMinusOne(key, value) { message[key] = value === null ? -1 : Math.round(value); }
  add('WX_TEMP', celsius(properties.temperature), 10);
  add('WX_FEELS', celsius(properties.feels_like), 10);
  addOrMinusOne('WX_UV', plain(properties.uv_index));
  addOrMinusOne('WX_WIND', kmh(properties.wind_speed));
  addOrMinusOne('WX_WDIR', plain(properties.wind_direction));
  if (message.WX_WDIR >= 0) message.WX_WDIR %= 360;
  var rain = valueToday(properties.daily_precipitation);
  addOrMinusOne('WX_RAIN', rain === null ? plain(properties.precipitation) : rain);
  message.WX_COND = condition(properties.condition_code);
  add('WX_HI', celsius(properties.high), 10);
  add('WX_LO', celsius(properties.low), 10);
  add('WX_HUM', plain(properties.humidity), 1);
  var forecast = forecastBytes(properties);
  if (forecast) message.WX_HOURLY = forecast;
  return message;
}

function receive(news) {
  var place = news && news.instances && news.instances[0];
  if (!place || !place.properties) return;
  latest = toMessage(place.properties);
  receivedAt = Date.now();
  watch.send(latest);
}

function subscribe() {
  if (subscription) return;
  if (typeof Pebble.subscribeToSource !== 'function') {
    log('this Pebble app has no weather plugin');
    return;
  }
  try {
    subscription = Pebble.subscribeToSource({
      category: 'weather',
      item: 'location',
      properties: PROPERTIES,
      onData: receive,
      onError: function (error) { log('weather: ' + (error && error.code)); }
    });
  } catch (error) { log('weather subscribe failed: ' + error); }
}

function resend() { if (latest) watch.send(latest); }

// The plugin says nothing while the weather stays the same. This tells the watch that it's still current; without it
// the watch turns it grey.
function confirm() {
  if (!latest || Date.now() - receivedAt >= LIVE_MS) return;
  latest.WX_TIME = now();
  resend();
}

module.exports = { subscribe: subscribe, resend: resend, confirm: confirm };
