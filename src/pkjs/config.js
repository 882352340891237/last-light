// The settings page (Clay). Each item's messageKey must also be listed in package.json
// (pebble.messageKeys) and handled in main.c's inbox handler (SET/SETM macros). Values arrive on the
// watch as numbers; option values here are strings because Clay sends select values as strings.
// Lists below: ROWS = what a face row can show (ROW_* in main.c), ACTIONS = full-screen views (A_* in main.c).

var ROWS = [
  { label: 'Sunrise, second time, sunset', value: '1' }, { label: 'Weather', value: '2' }, { label: 'Tides', value: '3' },
  { label: 'Steps, heart rate, sleep', value: '4' }, { label: 'Calendar: last week', value: '5' },
  { label: 'Calendar: this week', value: '6' }, { label: 'Calendar: next week', value: '7' }, { label: 'Battery, Bluetooth, heart rate', value: '8' },
  { label: 'Weather graph (1 row)', value: '9' }, { label: 'Weather graph (2 rows: uses the row below too)', value: '10' }, { label: 'Empty', value: '0' }];
var WROWS = [{ label: 'City name, UTC offset, difference', value: '20' }, { label: 'Other cities 1 and 2', value: '21' },
  { label: 'Other cities 3 and 4', value: '22' }].concat(ROWS);
var POS = ['1st', '2nd', '3rd', '4th', '5th', '6th'].map(function (l, i) { return { label: l, value: String(i) }; });
var TZ_OPTIONS = require('./tz').options;
var TL_OPTIONS = [{ label: 'Watch battery', value: '0' }, { label: 'Watch battery time left', value: '1' },
  { label: 'Phone battery', value: '2' }, { label: 'Phone battery time left', value: '3' }];
var ACTIONS = [
  { label: 'Nothing', value: '0' }, { label: 'World clocks (big map)', value: '3' }, { label: 'Calendar', value: '8' },
  { label: 'Last, this and next week', value: '1' }, { label: 'Sun and moon', value: '4' }, { label: 'Weather', value: '5' },
  { label: 'Health', value: '6' }, { label: 'Tides', value: '7' }, { label: 'Compass', value: '2' }];
var CITY_OPTIONS = [{ label: 'None', value: '' }].concat(TZ_OPTIONS.filter(function (o) { return o.value !== 'UTC'; }));

module.exports = [
  { type: 'heading', defaultValue: 'Last Light' },
  { type: 'submit', defaultValue: 'Save' },
  { type: 'text', defaultValue: 'A world map with live day and night, plus your weather, tides and health.' },
  {
    type: 'section',
    items: [
      { type: 'heading', defaultValue: 'Map' },
      { type: 'select', messageKey: 'MAP_STYLE', label: 'Colours', defaultValue: '2',
        options: [{ label: 'Colour', value: '0' }, { label: 'Atlas: forests, deserts, sea depth, city lights', value: '2' }, { label: 'Height colours: green lowlands, khaki hills, brown mountains', value: '3' }, { label: 'No colour', value: '1' }] },
      { type: 'select', messageKey: 'NIGHT', label: 'Night darkness', defaultValue: '4',
        options: [{ label: 'A: lighter', value: '0' }, { label: 'B: darker twilight', value: '1' }, { label: 'C: black night sea', value: '2' }, { label: 'D: darkest', value: '3' }, { label: 'E: black sea, twilight between C and D (default)', value: '4' }, { label: 'F: navy through twilight, black at night', value: '5' }] },
      { type: 'toggle', messageKey: 'CLOUDS', label: 'Cloud cover', description: 'Live clouds from Open-Meteo, updated every 6 hours.', defaultValue: false },
      { type: 'select', messageKey: 'CLOUD_STYLE', label: 'Cloud look', defaultValue: '0',
        options: [{ label: '1: dithered', value: '0' }, { label: '2: light veil', value: '1' }, { label: '3: see-through checker', value: '2' }, { label: '4: soft, solid only where thick', value: '3' }] },
      { type: 'select', messageKey: 'MAP_PROJ', label: 'Projection', defaultValue: '0',
        options: [{ label: 'Flat', value: '0' }, { label: 'Robinson', value: '1' }] },
      { type: 'select', messageKey: 'CROSS', label: 'Your location on the map', defaultValue: '1',
        options: [{ label: 'Crosshair', value: '1' }, { label: 'Crosshair, straight up and down on Robinson', value: '2' }, { label: 'Nothing', value: '0' }] },
      { type: 'select', messageKey: 'RELIEF', label: 'Mountains', defaultValue: '2',
        options: [{ label: 'Off', value: '0' }, { label: 'Height tint', value: '1' }, { label: 'Height tint and sun shading', value: '2' }] },
      { type: 'toggle', messageKey: 'SNOW', label: 'Seasonal snow', defaultValue: true },
      { type: 'select', messageKey: 'TWILIGHT_LINE', label: 'Line through the middle of twilight', defaultValue: '1',
        options: [{ label: 'Only on the no-colour map', value: '2' }, { label: 'Always', value: '1' }, { label: 'Never', value: '0' }] },
      { type: 'select', messageKey: 'MAP_BORDER', label: 'Border', defaultValue: '0',
        options: [{ label: 'None', value: '0' }, { label: 'White', value: '1' }, { label: 'Grey', value: '2' }] },
      { type: 'toggle', messageKey: 'MAP_ROUND', label: 'Rounded corners', defaultValue: false }
    ]
  },
  {
    type: 'section',
    items: [
      { type: 'heading', defaultValue: 'Location' },
      { type: 'select', messageKey: 'LOC_MODE', label: 'Where you are', defaultValue: '0',
        options: [{ label: 'Phone location', value: '0' }, { label: 'Manual', value: '1' }] },
      { type: 'input', messageKey: 'LOC_LAT', label: 'Manual latitude', defaultValue: '',
        attributes: { placeholder: 'e.g. 51.48', type: 'text' } },
      { type: 'input', messageKey: 'LOC_LON', label: 'Manual longitude', defaultValue: '',
        attributes: { placeholder: 'e.g. -0.01', type: 'text' } }
    ]
  },
  {
    type: 'section',
    items: [
      { type: 'heading', defaultValue: 'Layout' },
      { type: 'toggle', messageKey: 'BIG_MAP', label: 'Big map across the top', defaultValue: false,
        description: 'Rows 1 to 3 below still choose what goes under it (row 4 makes way). For battery, Bluetooth and heart rate, pick that row.' },
      { type: 'select', messageKey: 'POS_MAP', label: 'Map position (top to bottom)', defaultValue: '0', options: POS },
      { type: 'select', messageKey: 'POS_TIME', label: 'Time position (top to bottom)', defaultValue: '2', options: POS,
        description: 'The four rows below fill the other places, in order.' },
      { type: 'select', messageKey: 'ROW1', label: 'Row 1', defaultValue: '3', options: ROWS },
      { type: 'select', messageKey: 'ROW2', label: 'Row 2', defaultValue: '2', options: ROWS },
      { type: 'select', messageKey: 'ROW3', label: 'Row 3', defaultValue: '1', options: ROWS },
      { type: 'select', messageKey: 'ROW4', label: 'Row 4', defaultValue: '4', options: ROWS },
      { type: 'select', messageKey: 'TLA', label: 'Top-left first line', defaultValue: '0', options: TL_OPTIONS },
      { type: 'select', messageKey: 'TLB', label: 'Top-left second line', defaultValue: '1', options: TL_OPTIONS,
        description: 'Phone time left is the phone\'s own estimate where it gives one, otherwise worked out from how fast its battery has been dropping.' },
      { type: 'select', messageKey: 'STATUS_X', label: 'Battery row: third item', defaultValue: '0',
        description: 'For the row with battery, Bluetooth and heart rate.',
        options: [{ label: 'The other battery (phone or watch; Android only for the phone)', value: '0' }, { label: 'Steps', value: '1' }, { label: 'Second time (globe)', value: '2' }, { label: 'Temperature', value: '3' }, { label: 'Next sunrise or sunset', value: '4' }, { label: 'Sunrise', value: '12' }, { label: 'Sunset', value: '13' }, { label: 'Daylight left (or time to sunrise)', value: '11' }, { label: 'UV index', value: '6' }, { label: 'Wind', value: '7' }, { label: 'Chance of rain', value: '8' }, { label: 'Next tide', value: '9' }, { label: 'Last night\'s sleep', value: '10' }, { label: 'Nothing', value: '5' }] },
      { type: 'toggle', messageKey: 'TIDE_GRAPH', label: 'Tide row: small tide curve instead of wave icons', defaultValue: true },
    ]
  },
  {
    type: 'section',
    items: [
      { type: 'heading', defaultValue: 'Time and units' },
      { type: 'toggle', messageKey: 'CLOCK24', label: '24-hour time', defaultValue: true },
      { type: 'select', messageKey: 'SUN_MID', label: 'Middle of the sun row', defaultValue: '0',
        options: [{ label: 'Second time (globe)', value: '0' }, { label: 'Daylight left (DAY), or time to sunrise at night (NGT)', value: '1' }] },
      { type: 'select', messageKey: 'SECOND_TZ', label: 'Second time (globe)', defaultValue: 'UTC',
        description: 'Follows daylight saving for the city you pick.', options: TZ_OPTIONS },
      { type: 'select', messageKey: 'UNITS', label: 'Units', defaultValue: '0', options: [{ label: 'Metric (°C, km/h, km, m)', value: '0' }, { label: 'US (°F, mph, miles, feet)', value: '1' }] },
      { type: 'toggle', messageKey: 'FEELS', label: 'Show feels-like temperature', defaultValue: false }
    ]
  },
  {
    type: 'section',
    items: [
      { type: 'heading', defaultValue: 'Health' },
      { type: 'slider', messageKey: 'STEP_GOAL', label: 'Steps target', defaultValue: 10000, min: 2000, max: 30000, step: 500 },
      { type: 'slider', messageKey: 'SLEEP_GOAL', label: 'Sleep target (hours)', defaultValue: 8, min: 4, max: 12, step: 0.25 }
    ]
  },
  {
    type: 'section',
    items: [
      { type: 'heading', defaultValue: 'Wrist flick' },
      { type: 'select', messageKey: 'FLICK1', label: 'Flicking your wrist opens', defaultValue: '3',
        description: 'Flick again to close it. Set to Nothing to turn flicks off.', options: ACTIONS },
      { type: 'select', messageKey: 'VIEW_SECS', label: 'Views stay open for', defaultValue: '60',
        description: 'Watch faces get no buttons, so Back can\'t close it: flick again, or wait.',
        options: [{ label: '15 seconds', value: '15' }, { label: '30 seconds', value: '30' }, { label: '1 minute', value: '60' }, { label: '2 minutes', value: '120' }] },
      { type: 'toggle', messageKey: 'VIEW_LIGHT', label: 'Keep the backlight on while a view is open', defaultValue: true },
      { type: 'select', messageKey: 'COMPASS_SECS', label: 'Compass and week calendar stay for', defaultValue: '10',
        options: [{ label: '5 seconds', value: '5' }, { label: '10 seconds', value: '10' }, { label: '20 seconds', value: '20' }, { label: '30 seconds', value: '30' }] }
    ]
  },
  {
    type: 'section',
    items: [
      { type: 'heading', defaultValue: 'Taps and swipes (Last Light app)' },
      { type: 'text', defaultValue: 'These work in the Last Light app. Watch faces can\'t use touch yet; if a watch update allows it, they start working on the face too. The app works just like the face, with these taps and swipes working too. Swipes start at the screen edge (for example, swipe up from the bottom edge). Back closes an open screen, then exits. On the world time screen, Up and Down step west and east through the cities (it opens on your own time zone) and Select jumps to London.' },
      { type: 'select', messageKey: 'APP_START', label: 'The app opens on', defaultValue: '0', description: 'The app keeps its own settings: set it up from its own page in the Pebble app.',
        options: [{ label: 'The face', value: '0' }].concat(ACTIONS.filter(function (a) { return a.value !== '0'; })) },
      { type: 'select', messageKey: 'G_TAPMAP', label: 'Tap the map', defaultValue: '3', options: ACTIONS },
      { type: 'select', messageKey: 'G_TAPTIME', label: 'Tap the time', defaultValue: '0', options: ACTIONS },
      { type: 'toggle', messageKey: 'TAP_ROWS', label: 'Tap a row to open its full view', defaultValue: true },
      { type: 'select', messageKey: 'G_UP', label: 'Swipe up', defaultValue: '8', options: ACTIONS },
      { type: 'select', messageKey: 'G_DOWN', label: 'Swipe down', defaultValue: '4', options: ACTIONS },
      { type: 'select', messageKey: 'G_LEFT', label: 'Swipe left', defaultValue: '5', options: ACTIONS },
      { type: 'select', messageKey: 'G_RIGHT', label: 'Swipe right', defaultValue: '2', options: ACTIONS }
    ]
  },
  {
    type: 'section',
    items: [
      { type: 'heading', defaultValue: 'World clocks' },
      { type: 'select', messageKey: 'WROW1', label: 'World time screen: row 1', defaultValue: '20', options: WROWS },
      { type: 'select', messageKey: 'WROW2', label: 'World time screen: row 2', defaultValue: '21', options: WROWS },
      { type: 'select', messageKey: 'WROW3', label: 'World time screen: row 3', defaultValue: '22', options: WROWS },
      { type: 'select', messageKey: 'WORLD1', label: 'City 1', defaultValue: 'LON', options: CITY_OPTIONS },
      { type: 'select', messageKey: 'WORLD2', label: 'City 2', defaultValue: 'NYC', options: CITY_OPTIONS },
      { type: 'select', messageKey: 'WORLD3', label: 'City 3', defaultValue: 'LAX', options: CITY_OPTIONS },
      { type: 'select', messageKey: 'WORLD4', label: 'City 4', defaultValue: 'TYO', options: CITY_OPTIONS },
      { type: 'select', messageKey: 'WORLD5', label: 'City 5', defaultValue: 'SYD', options: CITY_OPTIONS },
      { type: 'select', messageKey: 'WORLD6', label: 'City 6', defaultValue: 'DXB', options: CITY_OPTIONS }
    ]
  },
  {
    type: 'section',
    items: [
      { type: 'heading', defaultValue: 'Bluetooth' },
      { type: 'toggle', messageKey: 'VIBE_BT', label: 'Vibrate when the phone disconnects or reconnects', defaultValue: true },
      { type: 'toggle', messageKey: 'HOUR_BUZZ', label: 'Short buzz on the hour', description: 'Quiet during Quiet Time. Watchface only.', defaultValue: false }
    ]
  },
  { type: 'text', defaultValue: 'Privacy: once a day your approximate location is sent to Open-Meteo for tide times, snapped to the centre of a fixed grid square about 1 km across (no random noise, so repeated requests reveal nothing more). Cloud cover asks for a world grid, not your location. The compass correction and your elevation (from the phone\'s GPS) are worked out on your phone. Nothing else leaves your phone, and there are no accounts or analytics.' },
  { type: 'text', defaultValue: 'Weather comes from the Pebble app\'s weather settings. Tides and clouds: Open-Meteo. Compass: World Magnetic Model 2025 (NOAA/BGS). Atlas colours: Copernicus ERA5 land cover; city lights: Natural Earth. Snow and elevation: Copernicus ERA5. Land: Natural Earth.' },
  { type: 'submit', defaultValue: 'Save' }
];
