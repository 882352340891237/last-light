// Prints the app version's package.json: the watchface's, with what's in app.json changed. Used by build.sh.
//
// It isn't a file of its own because the message keys are numbered by their place in the list, so the two would have to be
// kept the same by hand.
'use strict';
const manifest = require('../package.json');
const app = require('./app.json');

manifest.name = app.name;
manifest.pebble.displayName = app.displayName;
manifest.pebble.uuid = app.uuid;
manifest.pebble.watchapp.watchface = false;
manifest.pebble.resources.media.push({ type: 'bitmap', name: 'MENU_ICON', file: app.menuIcon, menuIcon: true });
console.log(JSON.stringify(manifest, null, 2));
