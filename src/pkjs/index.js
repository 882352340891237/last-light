// The phone's half of Last Light: a script that the Pebble app runs while the watch shows it. The watch can't go online
// or work out where you are, so this finds the place, gets the weather, tides and the rest, and sends them over. It also
// opens the settings page. docs/code-map.md says what each file does.
var appGrid = require('./app_grid');
var location = require('./location');
var magnetic = require('./magnetic');
var migrate = require('./migrate');
var phoneBattery = require('./phone_battery');
var schedule = require('./schedule');
var settingsPage = require('./settings_page');
var log = require('./store').log;
var updates = require('./updates');
var weather = require('./weather');

var MINUTE = 60 * 1000;
var HOUR = 60 * MINUTE;

Pebble.addEventListener('ready', function () {
  log('ready');
  try { magnetic.loadModel(); } catch (error) { log('magnetic model check skipped'); }
  try { migrate.migrate(); } catch (error) { log('settings migration skipped'); }
  weather.subscribe();
  updates.sendSettings();   // the watch's hello can come before this script is ready, so don't wait for it
  updates.refreshPlace();
  setInterval(weather.confirm, 30 * MINUTE);
  setInterval(function () {
    updates.refreshPlace();
    phoneBattery.refresh();
  }, HOUR);
  setInterval(location.sampleElevation, 10 * MINUTE);   // often enough to add up a day's climbing
  setInterval(updates.sendSettings, 24 * HOUR);   // for the time zones: the watch only knows the next clock change
  setInterval(schedule.check, MINUTE);
  schedule.check();
  appGrid.subscribe();
});

Pebble.addEventListener('appmessage', function (event) {
  var message = event.payload || {};
  if (message.LAUNCH_GO !== undefined) {   // a tile of the app grid
    appGrid.launch(message.LAUNCH_GO);
  } else if (message.HELLO !== undefined) {   // the watch has just started, or is connected again
    updates.sendSettings();
    appGrid.send();
    weather.resend();
    updates.refreshPlace();
  }
});

settingsPage.listen();
