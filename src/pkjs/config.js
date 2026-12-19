var ROWS = [
  { label: 'Sunrise, second time, sunset', value: '1' }, { label: 'Weather', value: '2' }, { label: 'Tides', value: '3' },
  { label: 'Steps, heart rate, sleep', value: '4' }, { label: 'Calendar: last week', value: '5' },
  { label: 'Calendar: this week', value: '6' }, { label: 'Calendar: next week', value: '7' }, { label: 'Empty', value: '0' }];
var POS = ['1st', '2nd', '3rd', '4th', '5th', '6th'].map(function (l, i) { return { label: l, value: String(i) }; });
var TZ_OPTIONS = require('./tz').options;

module.exports = [
  { type: 'heading', defaultValue: 'Terminator' },
  { type: 'text', defaultValue: 'A world map with live day and night, plus your weather, tides and health.' },
  {
    type: 'section',
    items: [
      { type: 'heading', defaultValue: 'Map' },
      { type: 'select', messageKey: 'MAP_STYLE', label: 'Colours', defaultValue: '0',
        options: [{ label: 'Colour', value: '0' }, { label: 'No colour', value: '1' }] },
      { type: 'select', messageKey: 'MAP_PROJ', label: 'Projection', defaultValue: '0',
        options: [{ label: 'Flat', value: '0' }, { label: 'Robinson', value: '1' }] },
      { type: 'select', messageKey: 'RELIEF', label: 'Mountains', defaultValue: '2',
        options: [{ label: 'Off', value: '0' }, { label: 'Height tint', value: '1' }, { label: 'Height tint and sun shading', value: '2' }] },
      { type: 'toggle', messageKey: 'SNOW', label: 'Seasonal snow', defaultValue: true },
      { type: 'toggle', messageKey: 'TWILIGHT_LINE', label: 'Line through the middle of twilight', defaultValue: false },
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
      { type: 'select', messageKey: 'POS_MAP', label: 'Map position (top to bottom)', defaultValue: '0', options: POS },
      { type: 'select', messageKey: 'POS_TIME', label: 'Time position (top to bottom)', defaultValue: '2', options: POS,
        description: 'The four rows below fill the other places, in order.' },
      { type: 'select', messageKey: 'ROW1', label: 'Row 1', defaultValue: '3', options: ROWS },
      { type: 'select', messageKey: 'ROW2', label: 'Row 2', defaultValue: '2', options: ROWS },
      { type: 'select', messageKey: 'ROW3', label: 'Row 3', defaultValue: '1', options: ROWS },
      { type: 'select', messageKey: 'ROW4', label: 'Row 4', defaultValue: '4', options: ROWS },
      { type: 'toggle', messageKey: 'SWIPE', label: 'Swipe up to see last, this and next week',
        description: 'Shows for the same time as the compass. Keeps the touch sensor on, which uses a little more battery.', defaultValue: false },
      { type: 'select', messageKey: 'TL1', label: 'Top-left first line', defaultValue: '0',
        options: [{ label: 'Watch battery', value: '0' }, { label: 'Phone battery (Android)', value: '1' }] },
      { type: 'select', messageKey: 'TL2', label: 'Top-left second line', defaultValue: '0',
        options: [{ label: 'Watch battery time left', value: '0' }, { label: 'Watch battery', value: '1' }, { label: 'Phone battery (Android)', value: '2' }] },
      { type: 'toggle', messageKey: 'TIDE_GRAPH', label: 'Tide row: small tide curve instead of wave icons', defaultValue: false },
      { type: 'toggle', messageKey: 'CLOCK24', label: '24-hour time', defaultValue: true },
      { type: 'select', messageKey: 'SECOND_TZ', label: 'Second time (globe)', defaultValue: 'UTC',
        description: 'Follows daylight saving for the city you pick.', options: TZ_OPTIONS },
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
      { type: 'heading', defaultValue: 'Compass' },
      { type: 'select', messageKey: 'COMPASS', label: 'Show the compass', defaultValue: '0',
        options: [{ label: 'Off', value: '0' }, { label: 'Flick your wrist', value: '1' }, { label: 'Swipe left to right', value: '2' }, { label: 'Either', value: '3' }] },
      { type: 'select', messageKey: 'COMPASS_SECS', label: 'For', defaultValue: '10',
        options: [{ label: '5 seconds', value: '5' }, { label: '10 seconds', value: '10' }, { label: '20 seconds', value: '20' }, { label: '30 seconds', value: '30' }] }
    ]
  },
  {
    type: 'section',
    items: [
      { type: 'heading', defaultValue: 'Bluetooth' },
      { type: 'toggle', messageKey: 'VIBE_BT', label: 'Vibrate when the phone disconnects or reconnects', defaultValue: true }
    ]
  },
  { type: 'text', defaultValue: 'Privacy: once a day your approximate location (rounded to about 5 km) is sent to Open-Meteo to get tide times. Nothing else leaves your phone, and there are no accounts or analytics.' },
  { type: 'text', defaultValue: 'Weather comes from the Pebble app\'s weather settings. Tides: Open-Meteo Marine. Snow and elevation: Copernicus ERA5. Land: Natural Earth.' },
  { type: 'submit', defaultValue: 'Save' }
];
