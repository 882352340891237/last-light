// The settings, as Clay (Pebble's library for settings pages) wants them, and what each one can be. page.js and the
// page_*.js files lay the page out from this. A messageKey for the watch is also in package.json's messageKeys, in
// NUMBERS in watch_settings.js and in the table in src/c/settings.c. AGENTS.md has the steps for a new one.
//
// NEVER change a messageKey or an option's value: people's saved settings hold them. The values are strings, because Clay
// sends a select's value as one. They're the numbers of the enums in settings.h.

var ROW_OPTIONS = [
  { label: 'Sunrise, second time, sunset', value: '1' }, { label: 'Weather', value: '2' }, { label: 'Tides', value: '3' },
  { label: 'Steps, heart rate, sleep', value: '4' }, { label: 'Calendar: last week', value: '5' },
  { label: 'Calendar: this week', value: '6' }, { label: 'Calendar: next week', value: '7' }, { label: 'Battery, Bluetooth, heart rate', value: '8' },
  { label: 'Weather graph (1 row)', value: '9' }, { label: 'Weather graph (2 rows: uses the row below too)', value: '10' },
  { label: 'Custom row 1', value: '11' }, { label: 'Custom row 2', value: '12' }, { label: 'Custom row 3', value: '13' },
    { label: 'Custom row 4', value: '14' }, { label: 'Empty', value: '0' }];
var WORLD_ROW_OPTIONS = [{ label: 'Daylight saving: on or off, and the next change', value: '23' }, { label: 'Other cities 1 and 2', value: '21' },
  { label: 'Other cities 3 and 4', value: '22' }].concat(ROW_OPTIONS);
var ITEM_OPTIONS = [{ label: 'Nothing', value: '0' }, { label: 'Watch battery', value: '1' }, { label: 'Watch battery time left', value: '2' },
  { label: 'Phone battery (Android)', value: '3' }, { label: 'Phone battery time left (Android)', value: '4' },
  { label: 'Bluetooth (shown when connected)', value: '5' }, { label: 'Heart rate', value: '6' }, { label: 'Steps', value: '7' },
  { label: 'Last night\'s sleep', value: '8' }, { label: 'Temperature with weather icon', value: '9' }, { label: 'UV index', value: '10' },
  { label: 'Wind', value: '11' }, { label: 'Chance of rain', value: '12' }, { label: 'Sunrise', value: '13' }, { label: 'Sunset', value: '14' },
  { label: 'Next sunrise or sunset', value: '15' }, { label: 'Daylight left (or time to sunrise)', value: '16' },
  { label: 'Second time', value: '17' }, { label: 'Next tide', value: '18' }, { label: 'Next high tide', value: '19' },
  { label: 'Next low tide', value: '20' }, { label: 'Elevation (GPS)', value: '21' }, { label: 'Solar noon', value: '22' },
  { label: 'True solar time', value: '23' }, { label: 'Equation of time (sun vs clock)', value: '24' },
  { label: 'Next solstice or equinox (days)', value: '25' }, { label: 'Sun sign (zodiac)', value: '26' }, { label: 'Moon age', value: '27' },
  { label: 'Next moonrise or moonset', value: '28' }, { label: 'Days to new moon', value: '29' }, { label: 'Days to full moon', value: '30' },
  { label: 'Days to perigee (or supermoon)', value: '31' }, { label: 'Next solunar period (fishing)', value: '32' },
  { label: 'Active minutes', value: '33' }, { label: 'Distance walked', value: '34' }, { label: 'Active calories', value: '35' },
  { label: 'Deep sleep last night', value: '36' }, { label: 'Time since you last moved', value: '37' }, { label: 'Tide height now', value: '38' },
  { label: 'Sea temperature', value: '39' }, { label: 'Wave height', value: '40' }, { label: 'Rain starts or stops in', value: '41' },
  { label: 'Air pressure (+ rising, - falling)', value: '42' }, { label: 'Humidity', value: '43' }, { label: 'Dew point', value: '44' },
  { label: 'Air quality (US AQI)', value: '45' }, { label: 'Countdown to a date', value: '46' }, { label: 'Next public holiday', value: '47' },
  { label: 'Next alarm (watch Alarms app)', value: '48' }];
// Left and right on the date row: pieces of the date, then the items as 100 + their number. The first four, the batteries,
// are left out: their icons don't read on white.
var DATE_ROW_OPTIONS = [{ label: 'Nothing', value: '0' }, { label: 'Weekday (Tue)', value: '1' }, { label: 'Weekday in full (Tuesday)', value: '2' },
  { label: '2026-12-22 (ISO)', value: '3' }, { label: '22 Dec', value: '4' }, { label: 'Dec 22', value: '5' }, { label: '22/12/26', value: '6' },
  { label: '12/22/26', value: '7' }, { label: '22 Dec 2026', value: '8' }, { label: 'Tue 22', value: '9' },
  { label: 'Week number (W52)', value: '10' }, { label: 'Day of the year (D356)', value: '11' }]
  .concat(ITEM_OPTIONS.filter(function (option) { return +option.value > 4; }).map(function (option) { return { label: option.label, value: String(100 + +option.value) }; }));
var PRESET_OPTIONS = [1, 2, 3, 4].map(function (number) { return { label: 'Preset ' + number, value: String(number) }; });
var RULE_OPTIONS = [{ label: 'Off', value: '0' }, { label: 'Every day', value: '1' }, { label: 'Weekdays', value: '2' },
  { label: 'Weekends', value: '3' }, { label: 'When I\'m at work', value: '4' }, { label: 'When I\'m at home', value: '5' },
  { label: 'Within 1 km of the coast', value: '7' }, { label: 'Within 3 km of the coast', value: '6' },
  { label: 'Within 5 km of the coast', value: '8' }];
var APP_OPTIONS = [{ label: 'Empty', value: '' }];   // filled in from the phone's app list before the page opens
var PLACE_OPTIONS = ['1st', '2nd', '3rd', '4th', '5th', '6th', '7th'].map(function (label, i) { return { label: label, value: String(i) }; });
var TIME_ZONE_OPTIONS = require('./time_zones').options;
var TOP_LEFT_OPTIONS = [{ label: 'Watch battery', value: '0' }, { label: 'Watch battery time left', value: '1' },
  { label: 'Phone battery', value: '2' }, { label: 'Phone battery time left', value: '3' }];
var VIEW_OPTIONS = [
  { label: 'Nothing', value: '0' }, { label: 'World clocks (big map)', value: '3' }, { label: 'Calendar', value: '8' },
  { label: 'Last, this and next week', value: '1' }, { label: 'Sun and moon', value: '4' }, { label: 'Weather', value: '5' },
  { label: 'Health', value: '6' }, { label: 'Tides', value: '7' }, { label: 'Compass', value: '2' }, { label: 'Full-screen compass', value: '10' },
    { label: 'App grid (Last Light app only)', value: '9' }, { label: 'Sky (solar time, seasons, moon, fishing times)', value: '12' },
    { label: 'Sky map (tilt the watch to change the view)', value: '16' }, { label: 'Feel the time (buzzes hours, quarters, minutes)', value: '13' },
    { label: 'Stopwatch (Last Light app only)', value: '14' }, { label: 'Timer (Last Light app only)', value: '15' },
    { label: 'Rotate through all views', value: '11' }];
var CITY_OPTIONS = [{ label: 'None', value: '' }].concat(TIME_ZONE_OPTIONS.filter(function (option) { return option.value !== 'UTC'; }));

var CONFIG = [
  { type: 'heading', defaultValue: 'Last Light' },
  { type: 'heading', size: 4, defaultValue: 'On the face' },
  {
    type: 'section', id: 'layout',
    items: [
      { type: 'heading', defaultValue: 'Layout' },
      { type: 'select', messageKey: 'BIG_MAP', label: 'Map size', defaultValue: '0',
        options: [{ label: 'Normal (with the top-left items)', value: '0' }, { label: 'Big: full width (the last row makes way)', value: '1' },
          { label: 'Huge: the flat map with Antarctica, or Robinson at its true shape (the last two rows make way)', value: '2' },
          { label: 'Big Robinson at its true shape, on the right (room for pop-ups over the Pacific)', value: '3' }],
        description: 'With a big or huge map, rows below still choose what goes under it. For battery, Bluetooth and heart rate, pick that row or a custom row. Picking Big Robinson also switches the map to the Robinson projection.' },
      { type: 'toggle', messageKey: 'BIG_STATUS', label: 'Big and huge maps: show battery, Bluetooth and heart rate', defaultValue: true,
        description: 'They move from beside the map to the lowest row, unless a row already shows them. Turn off to keep that row as it is.' },
      { type: 'select', messageKey: 'POS_MAP', label: 'Map position (top to bottom)', defaultValue: '0', options: PLACE_OPTIONS },
      { type: 'select', messageKey: 'POS_TIME', label: 'Time position (top to bottom)', defaultValue: '2', options: PLACE_OPTIONS,
        description: 'The rows below fill the other places, in order.' },
      { type: 'select', messageKey: 'ROW1', label: 'Row 1', defaultValue: '1', options: ROW_OPTIONS },
      { type: 'select', messageKey: 'ROW2', label: 'Row 2', defaultValue: '3', options: ROW_OPTIONS },
      { type: 'select', messageKey: 'ROW3', label: 'Row 3', defaultValue: '2', options: ROW_OPTIONS },
      { type: 'select', messageKey: 'ROW4', label: 'Row 4', defaultValue: '4', options: ROW_OPTIONS },
      { type: 'select', messageKey: 'ROW5', label: 'Row 5 (only with a medium or small time)', defaultValue: '6', options: ROW_OPTIONS },
      { type: 'select', messageKey: 'TLA', label: 'Top-left first line', defaultValue: '0', options: TOP_LEFT_OPTIONS },
      { type: 'select', messageKey: 'TLB', label: 'Top-left second line', defaultValue: '1', options: TOP_LEFT_OPTIONS,
        description: 'Phone time left is the phone\'s own estimate where it gives one, otherwise worked out from how fast its battery has been dropping.' },
      { type: 'select', messageKey: 'SUN_MID', label: 'Middle of the sun row', defaultValue: '0',
        options: [{ label: 'Second time (globe)', value: '0' }, { label: 'Daylight left (DAY), or time to sunrise at night (NGT)', value: '1' }] },
      { type: 'select', messageKey: 'STATUS_X', label: 'Battery row: third item', defaultValue: '0',
        description: 'For the row with battery, Bluetooth and heart rate.',
        options: [{ label: 'The other battery (phone or watch; Android only for the phone)', value: '0' }, { label: 'Steps', value: '1' },
          { label: 'Second time (globe)', value: '2' }, { label: 'Temperature', value: '3' }, { label: 'Next sunrise or sunset', value: '4' },
          { label: 'Sunrise', value: '12' }, { label: 'Sunset', value: '13' }, { label: 'Daylight left (or time to sunrise)', value: '11' },
          { label: 'UV index', value: '6' }, { label: 'Wind', value: '7' }, { label: 'Chance of rain', value: '8' },
          { label: 'Next tide', value: '9' }, { label: 'Last night\'s sleep', value: '10' }, { label: 'Nothing', value: '5' }] },
      { type: 'toggle', messageKey: 'TIDE_GRAPH', label: 'Tide row: small tide curve instead of wave icons', defaultValue: true },
      { type: 'toggle', messageKey: 'TIDE_HTS', label: 'Tide row: show each tide\'s height', defaultValue: false,
        description: 'Shows the height after each time (in metres or feet) in place of the curve or icons, where the tide source gives heights. Open-Meteo and the Irish service measure from about mean sea level, so low tides can be below zero; the others use the zero of printed tide tables.' },
      { type: 'select', messageKey: 'ICON_STYLE', label: 'Icon style', defaultValue: '0',
        description: '3D icons are lit from where the sun is on the map.',
        options: [{ label: '3D', value: '0' }, { label: 'Flat', value: '1' }] },
      { type: 'toggle', messageKey: 'GREY_LBL', label: 'Grey labels', defaultValue: false,
        description: 'HI, LO, UV, the units and the small row icons in grey, so the numbers stand out.' },
    ]
  },
  {
    type: 'section', id: 'custom',
    items: [
      { type: 'heading', defaultValue: 'Custom rows' },
      { type: 'text', defaultValue: 'Build up to four rows of your own, then pick them as a row in Layout (or on the world clocks view). Each holds up to four items, spread across the row; if they don\'t all fit, the last ones are left out.' },
      { type: 'select', messageKey: 'CR11', label: 'Custom row 1: item 1', defaultValue: '1', options: ITEM_OPTIONS },
      { type: 'select', messageKey: 'CR12', label: 'Custom row 1: item 2', defaultValue: '5', options: ITEM_OPTIONS },
      { type: 'select', messageKey: 'CR13', label: 'Custom row 1: item 3', defaultValue: '7', options: ITEM_OPTIONS },
      { type: 'select', messageKey: 'CR14', label: 'Custom row 1: item 4', defaultValue: '6', options: ITEM_OPTIONS },
      { type: 'select', messageKey: 'CR21', label: 'Custom row 2: item 1', defaultValue: '9', options: ITEM_OPTIONS },
      { type: 'select', messageKey: 'CR22', label: 'Custom row 2: item 2', defaultValue: '10', options: ITEM_OPTIONS },
      { type: 'select', messageKey: 'CR23', label: 'Custom row 2: item 3', defaultValue: '11', options: ITEM_OPTIONS },
      { type: 'select', messageKey: 'CR24', label: 'Custom row 2: item 4', defaultValue: '12', options: ITEM_OPTIONS },
      { type: 'select', messageKey: 'CR31', label: 'Custom row 3: item 1', defaultValue: '13', options: ITEM_OPTIONS },
      { type: 'select', messageKey: 'CR32', label: 'Custom row 3: item 2', defaultValue: '17', options: ITEM_OPTIONS },
      { type: 'select', messageKey: 'CR33', label: 'Custom row 3: item 3', defaultValue: '14', options: ITEM_OPTIONS },
      { type: 'select', messageKey: 'CR34', label: 'Custom row 3: item 4', defaultValue: '0', options: ITEM_OPTIONS },
      { type: 'select', messageKey: 'CR41', label: 'Custom row 4: item 1', defaultValue: '18', options: ITEM_OPTIONS },
      { type: 'select', messageKey: 'CR42', label: 'Custom row 4: item 2', defaultValue: '8', options: ITEM_OPTIONS },
      { type: 'select', messageKey: 'CR43', label: 'Custom row 4: item 3', defaultValue: '16', options: ITEM_OPTIONS },
      { type: 'select', messageKey: 'CR44', label: 'Custom row 4: item 4', defaultValue: '0', options: ITEM_OPTIONS },
    ]
  },
  {
    type: 'section', id: 'map',
    items: [
      { type: 'heading', defaultValue: 'Map' },
      { type: 'select', messageKey: 'MAP_STYLE', label: 'Colours', defaultValue: '2',
        options: [{ label: 'Colour', value: '0' }, { label: 'Atlas: forests, deserts, sea depth, city lights', value: '2' },
          { label: 'Height colours: green lowlands, khaki hills, brown mountains', value: '3' }, { label: 'No colour', value: '1' }] },
      { type: 'select', messageKey: 'NIGHT', label: 'Night darkness', defaultValue: '4',
        options: [{ label: 'Lightest', value: '0' }, { label: 'Darker twilight', value: '1' }, { label: 'Black sea at night', value: '2' },
          { label: 'Darkest', value: '3' }, { label: 'Black sea, dark twilight (default)', value: '4' },
          { label: 'Navy twilight, black at night', value: '5' }] },
      { type: 'toggle', messageKey: 'CLOUDS', label: 'Cloud cover', description: 'Live clouds from Open-Meteo, updated every 6 hours.', defaultValue: false },
      { type: 'select', messageKey: 'CLOUD_STYLE', label: 'Cloud look', defaultValue: '0',
        options: [{ label: 'Dots', value: '0' }, { label: 'Light veil', value: '1' }, { label: 'See-through checks', value: '2' },
          { label: 'Soft, solid only where thick', value: '3' }] },
      { type: 'select', messageKey: 'MAP_PROJ', label: 'Projection', defaultValue: '0',
        options: [{ label: 'Flat', value: '0' }, { label: 'Robinson', value: '1' }] },
      { type: 'select', messageKey: 'CROSS', label: 'Your location on the map', defaultValue: '1',
        options: [{ label: 'Crosshair', value: '1' }, { label: 'Crosshair, straight up and down on Robinson', value: '2' },
          { label: 'Nothing', value: '0' }] },
      { type: 'select', messageKey: 'RELIEF', label: 'Mountains', defaultValue: '2',
        options: [{ label: 'Off', value: '0' }, { label: 'Height tint', value: '1' }, { label: 'Height tint and sun shading', value: '2' }] },
      { type: 'toggle', messageKey: 'SNOW', label: 'Seasonal snow', defaultValue: true },
      { type: 'toggle', messageKey: 'SEASONS', label: 'Seasons: sea ice, dry grass, autumn leaves', defaultValue: true, description: 'From satellite and ERA5 records, by month.' },
      { type: 'select', messageKey: 'TWILIGHT_LINE', label: 'Line through the middle of twilight', defaultValue: '1',
        options: [{ label: 'Only on the no-colour map', value: '2' }, { label: 'Always', value: '1' }, { label: 'Never', value: '0' }] },
      { type: 'select', messageKey: 'MAP_BORDER', label: 'Border', defaultValue: '0',
        options: [{ label: 'None', value: '0' }, { label: 'White', value: '1' }, { label: 'Grey', value: '2' }] },
      { type: 'toggle', messageKey: 'MAP_ROUND', label: 'Rounded corners', defaultValue: true }
    ]
  },
  {
    type: 'section', id: 'pops',
    items: [
      { type: 'heading', defaultValue: 'Map pop-ups' },
      { type: 'text', defaultValue: 'Items shown over the map, on the ocean and Antarctica. Each map size has fixed spaces along its edges; items fill them in the order below, and any item that fits nowhere is left out.' },
      { type: 'select', messageKey: 'MAP_ITEM1', label: 'Map pop-up 1', defaultValue: '0', options: ITEM_OPTIONS },
      { type: 'select', messageKey: 'MAP_ITEM2', label: 'Map pop-up 2', defaultValue: '0', options: ITEM_OPTIONS },
      { type: 'select', messageKey: 'MAP_ITEM3', label: 'Map pop-up 3', defaultValue: '0', options: ITEM_OPTIONS },
      { type: 'select', messageKey: 'MAP_ITEM4', label: 'Map pop-up 4', defaultValue: '0', options: ITEM_OPTIONS },
      { type: 'select', messageKey: 'MAP_ITEM5', label: 'Map pop-up 5', defaultValue: '0', options: ITEM_OPTIONS },
      { type: 'select', messageKey: 'MAP_ITEM6', label: 'Map pop-up 6', defaultValue: '0', options: ITEM_OPTIONS },
      { type: 'select', messageKey: 'MAP_ITEM7', label: 'Map pop-up 7', defaultValue: '0', options: ITEM_OPTIONS },
      { type: 'select', messageKey: 'MAP_ITEM8', label: 'Map pop-up 8', defaultValue: '0', options: ITEM_OPTIONS },
      { type: 'select', messageKey: 'POP_ORDER', label: 'Fill order', defaultValue: '4',
        description: 'Smart: one per line up the left side, widest at the bottom, then along the bottom, then up the right side. Up both sides: the wider half up the left, the rest up the right. Each item keeps room for its widest usual value, so nothing jumps when a number grows.',
        options: [{ label: 'Smart', value: '4' }, { label: 'Up both sides', value: '5' }, { label: 'Bottom to top, left to right', value: '0' },
          { label: 'Bottom to top, right to left', value: '1' }, { label: 'Left stack first, then the rest', value: '2' },
          { label: 'Right stack first, then the rest', value: '3' }] },
      { type: 'select', messageKey: 'POP_STYLE', label: 'Pop-up look', defaultValue: '1',
        options: [{ label: 'Black box', value: '0' }, { label: 'No box: white with a black outline', value: '1' },
          { label: 'No box: black with a white outline', value: '2' }] },
      { type: 'select', messageKey: 'POP_BOX', label: 'Box size (black box look)', defaultValue: '0',
        description: 'Joined boxes touch, so a stack becomes one black block.',
        options: [{ label: 'Roomy', value: '0' }, { label: 'Compact', value: '1' }, { label: 'Joined', value: '2' }] },
      { type: 'select', messageKey: 'POP_CORNER', label: 'Corner size', defaultValue: '0', description: 'For the boxes and the map\'s rounded corners.',
        options: [{ label: 'Round', value: '0' }, { label: 'Small', value: '1' }] },
    ]
  },
  {
    type: 'section', id: 'time',
    items: [
      { type: 'heading', defaultValue: 'Time, date and units' },
      { type: 'toggle', messageKey: 'CLOCK24', label: '24-hour time', defaultValue: true },
      { type: 'select', messageKey: 'TIME_SIZE', label: 'Size of the time', defaultValue: '0',
        options: [{ label: 'Large', value: '0' }, { label: 'Medium, with one more row', value: '1' }, { label: 'Small, with one more row', value: '2' }] },
      { type: 'select', messageKey: 'SECONDS', label: 'Seconds', defaultValue: '0',
        description: 'Always uses more battery: the watch then wakes up every second, not every minute.',
        options: [{ label: 'Off', value: '0' }, { label: 'On a flick or with the light', value: '1' }, { label: 'Always', value: '2' }] },
      { type: 'select', messageKey: 'SECONDS_SIZE', label: 'Size of the seconds', defaultValue: '2',
        options: [{ label: 'Small', value: '0' }, { label: 'Medium', value: '1' }, { label: 'Large', value: '2' }] },
      { type: 'toggle', messageKey: 'AMPM_RIGHT', label: 'AM/PM on the right of the time', defaultValue: false },
      { type: 'select', messageKey: 'BOX_COL', label: 'Time box colour', defaultValue: '0',
        options: [{ label: 'White', value: '0' }, { label: 'Pale yellow', value: '1' }, { label: 'Peach', value: '2' },
          { label: 'Mint green', value: '3' },
                  { label: 'LCD olive', value: '4' }, { label: 'Sky blue', value: '5' }, { label: 'Grey', value: '6' },
                    { label: 'Black', value: '7' }] },
      { type: 'select', messageKey: 'BOX_INK', label: 'Time box text colour', defaultValue: '0',
        options: [{ label: 'Automatic (black, or white on a black box)', value: '0' }, { label: 'Black', value: '1' }, { label: 'White', value: '2' },
          { label: 'Grey', value: '3' },
                  { label: 'Red', value: '4' }, { label: 'Blue', value: '5' }, { label: 'Green', value: '6' }, { label: 'Orange', value: '7' }],
        description: 'For white on black, pick a black box and white text. A text colour that matches the box switches to black or white.' },
      { type: 'select', messageKey: 'FACE_COL', label: 'Rows and top left: background', defaultValue: '0',
        options: [{ label: 'Black', value: '0' }, { label: 'Same as the time box', value: '1' }, { label: 'White', value: '2' },
          { label: 'Pale yellow', value: '3' }, { label: 'Peach', value: '4' },
                  { label: 'Mint', value: '5' }, { label: 'LCD olive', value: '6' }, { label: 'Sky blue', value: '7' },
                    { label: 'Grey', value: '8' }] },
      { type: 'select', messageKey: 'FACE_INK', label: 'Rows and top left: text colour', defaultValue: '0',
        options: [{ label: 'Automatic (white, or black on a light background)', value: '0' }, { label: 'Black', value: '1' },
          { label: 'White', value: '2' }, { label: 'Grey', value: '3' },
                  { label: 'Red', value: '4' }, { label: 'Blue', value: '5' }, { label: 'Green', value: '6' }, { label: 'Orange', value: '7' }],
        description: 'Icons keep their own colours. The map stays as it is.' },
      { type: 'toggle', messageKey: 'BOX_SUN', label: 'Time box follows the sun', defaultValue: false,
        description: 'Your colour by day, pale yellow in golden hour, black with white digits at night.' },
      { type: 'select', messageKey: 'DATE_L', label: 'Date row: left', defaultValue: '1', options: DATE_ROW_OPTIONS },
      { type: 'select', messageKey: 'DATE_R', label: 'Date row: right', defaultValue: '3', options: DATE_ROW_OPTIONS,
        description: 'Black on white under the time. If both don\'t fit, a full weekday shortens, then the left side is dropped.' },
      { type: 'select', messageKey: 'SECOND_TZ', label: 'Second time (globe)', defaultValue: 'UTC',
        description: 'Follows daylight saving for the city you pick.', options: TIME_ZONE_OPTIONS },
      { type: 'select', messageKey: 'UNITS', label: 'Units', defaultValue: '0', options: [{ label: 'Metric (°C, km/h, km, m)', value: '0' },
        { label: 'US (°F, mph, miles, feet)', value: '1' }] },
      { type: 'select', messageKey: 'DAY_FMT', label: 'Dates on the full-screen views', defaultValue: '0', description: 'For the sky view and other dates with a month (the date row under the time has its own setting above).', options: [{ label: 'Fri 9 Jan', value: '0' },
        { label: 'Fri Jan 9', value: '1' }, { label: 'Fri 9/1', value: '2' }, { label: 'Fri 1/9', value: '3' },
        { label: 'Fri 01-09', value: '4' }] },
      { type: 'select', messageKey: 'WIND_UNIT', label: 'Wind speed in', defaultValue: '0', options: [{ label: 'As Units above', value: '0' },
        { label: 'km/h', value: '1' }, { label: 'mph', value: '2' }, { label: 'Knots', value: '3' }, { label: 'm/s', value: '4' }] },
      { type: 'select', messageKey: 'PRESS_UNIT', label: 'Air pressure in', defaultValue: '0', options: [{ label: 'As Units above', value: '0' },
        { label: 'hPa (millibars)', value: '1' }, { label: 'inHg', value: '2' }, { label: 'mmHg', value: '3' }, { label: 'kPa', value: '4' }] },
      { type: 'select', messageKey: 'TEMP_UNIT', label: 'Temperature in', defaultValue: '0', options: [{ label: 'As Units above', value: '0' },
        { label: '°C', value: '1' }, { label: '°F', value: '2' }] },
      { type: 'toggle', messageKey: 'FEELS', label: 'Show feels-like temperature', defaultValue: false },
      { type: 'input', messageKey: 'CD_DATE', label: 'Countdown to a date', defaultValue: '', attributes: { type: 'date' },
        description: 'Pick "Countdown to a date" as a row item or pop-up to see the days left. The calendar marks the day in orange, and public holidays in red.' },
      { type: 'select', messageKey: 'HOL_MODE', label: 'Public holidays', defaultValue: '0',
        options: [{ label: 'For where you are', value: '0' }, { label: 'For the country below', value: '1' }, { label: 'None', value: '2' }],
        description: 'Holidays come from a list on GitHub for every country and its regions. The country is worked out on your phone from your location. With no list, Easter, Good Friday, Christmas and New Year are marked.' },
      { type: 'input', messageKey: 'HOL_PLACE', label: 'Country code for holidays', defaultValue: '', attributes: { maxlength: 6, placeholder: 'e.g. GB-SCT, FR, US-CA' },
        description: 'Two-letter country code, and a region after a dash where its holidays differ.' },
      { type: 'input', messageKey: 'CD_NAME', label: 'Countdown name (up to 7 letters)', defaultValue: 'DAYS', attributes: { maxlength: 7 } }
    ]
  },
  {
    type: 'section', id: 'health',
    items: [
      { type: 'heading', defaultValue: 'Health' },
      { type: 'select', messageKey: 'HEALTH_CHART', label: 'Health view: chart', defaultValue: '0', options: [{ label: 'Steps each hour', value: '0' },
        { label: 'Heart rate each hour', value: '1' }] },
      { type: 'slider', messageKey: 'STEP_GOAL', label: 'Steps target', defaultValue: 8000, min: 2000, max: 30000, step: 500 },
      { type: 'slider', messageKey: 'SLEEP_GOAL', label: 'Sleep target (hours)', defaultValue: 8, min: 4, max: 12, step: 0.25 }
    ]
  },
  { type: 'heading', size: 4, defaultValue: 'Full-screen views and how to open them' },
  {
    type: 'section', id: 'flick',
    items: [
      { type: 'heading', defaultValue: 'Wrist flick' },
      { type: 'select', messageKey: 'FLICK1', label: 'Flicking your wrist opens', defaultValue: '0',
        description: 'Flick again to close it. Set to Nothing to turn flicks off.', options: VIEW_OPTIONS },
      { type: 'select', messageKey: 'VIEW_SECS', label: 'Views stay open for', defaultValue: '60',
        description: 'On the face, flick again to close one sooner. In the app, Back or a swipe right closes it too.',
        options: [{ label: '15 seconds', value: '15' }, { label: '30 seconds', value: '30' }, { label: '1 minute', value: '60' },
          { label: '2 minutes', value: '120' }] },
      { type: 'toggle', messageKey: 'VIEW_LIGHT', label: 'Keep the backlight on while a view is open', defaultValue: true },
      { type: 'select', messageKey: 'COMPASS_SECS', label: 'Compass and week calendar stay for', defaultValue: '10',
        options: [{ label: '5 seconds', value: '5' }, { label: '10 seconds', value: '10' }, { label: '20 seconds', value: '20' },
          { label: '30 seconds', value: '30' }] }
    ]
  },
  {
    type: 'section', id: 'swipes',
    items: [
      { type: 'heading', defaultValue: 'Taps and swipes' },
      { type: 'text', defaultValue: 'In a view, swipe right to go back. The Back button closes the open view, then the app. On the world clocks, Up and Down step through the time zones and Select jumps to UTC.' },
      { type: 'text', defaultValue: 'Wear the Last Light watchface, and press Up or Down once to open this app on the compass. After 30 seconds it goes back to your watchface. To set it up on the watch: Settings > Quick Launch > Tap Up or Tap Down > Last Light App.' },
      { type: 'select', messageKey: 'APP_START', label: 'The app opens on', defaultValue: '2', description: 'These are the app\'s own settings. The watchface has its own page.',
        options: [{ label: 'The face', value: '0' }].concat(VIEW_OPTIONS.filter(function (a) { return a.value !== '0'; })) },
      { type: 'select', messageKey: 'APP_QUIT', label: 'Close the app after', defaultValue: '30',
        options: [{ label: '15 seconds', value: '15' }, { label: '30 seconds', value: '30' }, { label: '1 minute', value: '60' },
          { label: '2 minutes', value: '120' }, { label: '4 minutes', value: '240' }, { label: 'Never (uses more battery)', value: '0' }],
        description: 'Counted from your last touch, flick or button press. With Never you can also set how long views stay open.' },
      { type: 'select', messageKey: 'G_TAPMAP', label: 'Tap the map', defaultValue: '3', options: VIEW_OPTIONS },
      { type: 'select', messageKey: 'G_TAPTIME', label: 'Tap the time', defaultValue: '0', options: VIEW_OPTIONS },
      { type: 'toggle', messageKey: 'TAP_ROWS', label: 'Tap a row to open its full-screen view', defaultValue: true },
      { type: 'select', messageKey: 'G_UP', label: 'Swipe up', defaultValue: '1', options: VIEW_OPTIONS },
      { type: 'select', messageKey: 'G_DOWN', label: 'Swipe down', defaultValue: '4', options: VIEW_OPTIONS },
      { type: 'select', messageKey: 'G_LEFT', label: 'Swipe left', defaultValue: '11', options: VIEW_OPTIONS },
      { type: 'select', messageKey: 'G_RIGHT', label: 'Swipe right', defaultValue: '6', options: VIEW_OPTIONS }
    ]
  },
  {
    type: 'section', id: 'world',
    items: [
      { type: 'heading', defaultValue: 'World clocks' },
      { type: 'text', defaultValue: 'The first row under the clock always shows the city, its UTC offset and the difference from you.' },
      { type: 'select', messageKey: 'WROW2', label: 'World clocks: row 2', defaultValue: '23', options: WORLD_ROW_OPTIONS },
      { type: 'select', messageKey: 'WROW3', label: 'World clocks: row 3', defaultValue: '8', options: WORLD_ROW_OPTIONS },
      { type: 'select', messageKey: 'WZONE', label: 'Time zone on the map', defaultValue: '3',
        options: [{ label: 'Dotted outline and lit up', value: '3' }, { label: 'Dotted outline', value: '0' }, { label: 'Zone lit up', value: '1' },
          { label: 'Off', value: '2' }],
        description: 'When you step to another time zone, its real borders show on the map, including daylight saving on today\'s date.' },
      { type: 'select', messageKey: 'WORLD1', label: 'City 1', defaultValue: 'LON', options: CITY_OPTIONS },
      { type: 'select', messageKey: 'WORLD2', label: 'City 2', defaultValue: 'NYC', options: CITY_OPTIONS },
      { type: 'select', messageKey: 'WORLD3', label: 'City 3', defaultValue: 'LAX', options: CITY_OPTIONS },
      { type: 'select', messageKey: 'WORLD4', label: 'City 4', defaultValue: 'TYO', options: CITY_OPTIONS },
      { type: 'select', messageKey: 'WORLD5', label: 'City 5', defaultValue: 'SYD', options: CITY_OPTIONS },
      { type: 'select', messageKey: 'WORLD6', label: 'City 6', defaultValue: 'DXB', options: CITY_OPTIONS }
    ]
  },
  {
    type: 'section', id: 'grid',
    items: [
      { type: 'heading', defaultValue: 'App grid' },
      { type: 'text', defaultValue: 'Nine apps on one screen: tap one to open it. Pick a tap or swipe above to get to the grid. Leave all nine empty to show the first nine apps in the Pebble app\'s list. The list comes from the Pebble app, so open the Last Light app once if it\'s empty.' },
      { type: 'select', messageKey: 'APP1', label: 'App 1', defaultValue: '', options: APP_OPTIONS },
      { type: 'select', messageKey: 'APP2', label: 'App 2', defaultValue: '', options: APP_OPTIONS },
      { type: 'select', messageKey: 'APP3', label: 'App 3', defaultValue: '', options: APP_OPTIONS },
      { type: 'select', messageKey: 'APP4', label: 'App 4', defaultValue: '', options: APP_OPTIONS },
      { type: 'select', messageKey: 'APP5', label: 'App 5', defaultValue: '', options: APP_OPTIONS },
      { type: 'select', messageKey: 'APP6', label: 'App 6', defaultValue: '', options: APP_OPTIONS },
      { type: 'select', messageKey: 'APP7', label: 'App 7', defaultValue: '', options: APP_OPTIONS },
      { type: 'select', messageKey: 'APP8', label: 'App 8', defaultValue: '', options: APP_OPTIONS },
      { type: 'select', messageKey: 'APP9', label: 'App 9', defaultValue: '', options: APP_OPTIONS },
    ]
  },
  { type: 'heading', size: 4, defaultValue: 'Phone and presets' },
  {
    type: 'section', id: 'presets',
    items: [
      { type: 'heading', defaultValue: 'Preset names and schedule' },
      { type: 'text', defaultValue: 'Keep up to four sets of settings, for example for work, travel or the beach. Tap a name at the top of this page to see and change that preset. The watch uses the one that is selected when you press Save.' },
      { type: 'input', messageKey: 'PRESET_SNAPS', label: 'Other presets changed on this page (filled in by page.js)', defaultValue: '' },
      { type: 'select', messageKey: 'PRESET_ACTIVE', label: 'Preset in use', defaultValue: '1', options: PRESET_OPTIONS },
      { type: 'input', messageKey: 'PRESET_NAME1', label: 'Name of preset 1', defaultValue: 'Main' },
      { type: 'input', messageKey: 'PRESET_NAME2', label: 'Name of preset 2', defaultValue: 'Work' },
      { type: 'input', messageKey: 'PRESET_NAME3', label: 'Name of preset 3', defaultValue: 'Travel' },
      { type: 'input', messageKey: 'PRESET_NAME4', label: 'Name of preset 4', defaultValue: 'Beach' },
      { type: 'toggle', messageKey: 'SCHED_ON', label: 'Switch presets on a schedule', description: 'Checked every minute while your phone is connected. When a rule ends and no other matches, the preset from before it comes back. A preset you pick by hand stays until the schedule next changes.', defaultValue: false },
      { type: 'select', messageKey: 'R1_WHEN', label: 'Rule 1: when', defaultValue: '2', options: RULE_OPTIONS },
      { type: 'select', messageKey: 'R1_PRESET', label: 'Rule 1: use preset', defaultValue: '2', options: PRESET_OPTIONS },
      { type: 'input', messageKey: 'R1_FROM', label: 'Rule 1: from', defaultValue: '08:30', attributes: { type: 'time' } },
      { type: 'input', messageKey: 'R1_TO', label: 'Rule 1: until', defaultValue: '17:00', attributes: { type: 'time' } },
      { type: 'select', messageKey: 'R2_WHEN', label: 'Rule 2: when', defaultValue: '0', options: RULE_OPTIONS },
      { type: 'select', messageKey: 'R2_PRESET', label: 'Rule 2: use preset', defaultValue: '4', options: PRESET_OPTIONS },
      { type: 'input', messageKey: 'R2_FROM', label: 'Rule 2: from', defaultValue: '', attributes: { type: 'time' } },
      { type: 'input', messageKey: 'R2_TO', label: 'Rule 2: until', defaultValue: '', attributes: { type: 'time' } },
      { type: 'select', messageKey: 'R3_WHEN', label: 'Rule 3: when', defaultValue: '0', options: RULE_OPTIONS },
      { type: 'select', messageKey: 'R3_PRESET', label: 'Rule 3: use preset', defaultValue: '3', options: PRESET_OPTIONS },
      { type: 'input', messageKey: 'R3_FROM', label: 'Rule 3: from', defaultValue: '', attributes: { type: 'time' } },
      { type: 'input', messageKey: 'R3_TO', label: 'Rule 3: until', defaultValue: '', attributes: { type: 'time' } },
      { type: 'select', messageKey: 'R4_WHEN', label: 'Rule 4: when', defaultValue: '0', options: RULE_OPTIONS },
      { type: 'select', messageKey: 'R4_PRESET', label: 'Rule 4: use preset', defaultValue: '1', options: PRESET_OPTIONS },
      { type: 'input', messageKey: 'R4_FROM', label: 'Rule 4: from', defaultValue: '', attributes: { type: 'time' } },
      { type: 'input', messageKey: 'R4_TO', label: 'Rule 4: until', defaultValue: '', attributes: { type: 'time' } },
      { type: 'toggle', messageKey: 'SAVE_WORK', label: 'Save where I am now as work', description: 'Rules for work and home match within about 1 km.', defaultValue: false },
      { type: 'toggle', messageKey: 'SAVE_HOME', label: 'Save where I am now as home', defaultValue: false }
    ]
  },
  {
    type: 'section', id: 'location',
    items: [
      { type: 'heading', defaultValue: 'Location' },
      { type: 'select', messageKey: 'LOC_MODE', label: 'Where you are', defaultValue: '0',
        options: [{ label: 'Phone location', value: '0' }, { label: 'Manual', value: '1' }] },
      { type: 'input', messageKey: 'LOC_LAT', label: 'Manual latitude', defaultValue: '',
        attributes: { placeholder: 'e.g. 51.48', type: 'text' } },
      { type: 'input', messageKey: 'LOC_LON', label: 'Manual longitude', defaultValue: '',
        attributes: { placeholder: 'e.g. -0.01', type: 'text' },
        description: 'In degrees. South and west are negative, or add S or W. If either can\'t be read, the phone\'s location is used.' }
    ]
  },
  {
    type: 'section', id: 'vibes',
    items: [
      { type: 'heading', defaultValue: 'Vibrations' },
      { type: 'toggle', messageKey: 'VIBE_BT', label: 'Vibrate when the phone disconnects or reconnects', defaultValue: true },
      { type: 'select', messageKey: 'CHIME_TUNE', label: 'Chime tune (speaker)', defaultValue: '0', description: 'Plays on the watch speaker as well as, or instead of, the buzz. Silent when the watch is muted or in Quiet Time.',
        options: [{ label: 'Off', value: '0' }, { label: 'Westminster (Big Ben) on the hour, then the hours', value: '1' },
          { label: 'Westminster every quarter', value: '2' }, { label: 'Cuckoo, once for each hour', value: '3' },
          { label: 'Two beeps on the hour', value: '4' }] },
      { type: 'select', messageKey: 'CHIME_VOL', label: 'Chime tune volume', defaultValue: '50', options: [{ label: 'Quiet', value: '20' },
        { label: 'Medium', value: '50' }, { label: 'Loud', value: '80' }, { label: 'Loudest', value: '100' }] },
      { type: 'select', messageKey: 'BUZZ_LEN', label: 'Buzz strength', defaultValue: '0', description: 'For the chimes and feel the time. Stronger buzzes last longer (the watch can\'t buzz harder).', options: [{ label: 'Normal', value: '0' },
        { label: 'Strong', value: '1' }, { label: 'Gentle', value: '2' }] },
      { type: 'select', messageKey: 'BUZZ_SPEED', label: 'Buzz speed', defaultValue: '0', description: 'The gaps between buzzes, so they\'re easier to count.', options: [{ label: 'Normal', value: '0' },
        { label: 'Slow', value: '1' }, { label: 'Fast', value: '2' }] },
      { type: 'select', messageKey: 'MOVE_BUZZ', label: 'Time to move', description: 'A double buzz when you haven\'t walked about for this long, then again after each further stretch. Not while you sleep or in Quiet Time. The watchface only.', defaultValue: '0', options: [{ label: 'Off', value: '0' },
        { label: 'After 30 min', value: '1' }, { label: 'After 45 min', value: '2' }, { label: 'After 1 hour', value: '3' },
        { label: 'After 90 min', value: '4' }, { label: 'After 2 hours', value: '5' }] },
      { type: 'select', messageKey: 'HOUR_BUZZ', label: 'Chime (buzz)', description: 'Silent in Quiet Time. To feel the time whenever you like, pick "Feel the time" for a flick, tap or swipe: long buzzes for the hours, double for each quarter past, then short for the minutes left (4:37 is four long, two double, seven short).', defaultValue: '0',
        options: [{ label: 'Off', value: '0' }, { label: 'Short buzz on the hour', value: '1' }, { label: 'Double buzz on the hour', value: '2' },
          { label: 'One buzz for each hour (1 to 12)', value: '3' }, { label: 'Short buzz each quarter, double on the hour', value: '4' }] }
    ]
  },
  {
    type: 'section', id: 'about',
    items: [
      { type: 'heading', defaultValue: 'This page, privacy and sources' },
      { type: 'toggle', messageKey: 'PAGE_MINI', label: 'Keep a small watch at the top while scrolling', defaultValue: true },   // no longer shown or used; old settings and backup codes still have it
      { type: 'text', defaultValue: 'Privacy: there are no accounts and no analytics. Your location is rounded to a fixed grid about 1 km across before it is sent anywhere. About once an hour the phone asks Open-Meteo for the sea, air pressure, humidity, rain and air quality there. About once a day it gets tide times from the official tide service of the nearest station, or from Open-Meteo where there isn\'t one. If you turn cloud cover on, it asks for a grid of the whole world. Once a month it gets the public holiday list and looks for a newer compass model on GitHub; both are the same file for everyone and don\'t include your location. The compass correction and your elevation are worked out on your phone.' },
      { type: 'text', defaultValue: 'Weather comes from the Pebble app\'s weather settings; sea, pressure, rain timing and air quality from Open-Meteo. Tides: LINZ, NOAA, Canadian Hydrographic Service, Marine Institute and Kartverket where they cover you, otherwise Open-Meteo. Clouds: Open-Meteo. Compass: World Magnetic Model 2025 (NOAA/BGS). Atlas colours: Copernicus ERA5 land cover; city lights: Natural Earth. Snow and elevation: Copernicus ERA5. Land: Natural Earth.' },
      { type: 'toggle', messageKey: 'RESET', label: 'Reset everything to defaults', description: 'Turn on and press Save. Every setting goes back to its default.', defaultValue: false }
    ]
  },
  { type: 'submit', defaultValue: 'Save' }
];
// settings_page.js fills these two in before it opens the page: the presets' own names, and the apps on the phone
CONFIG.PRESETS = PRESET_OPTIONS;
CONFIG.APP_OPTIONS = APP_OPTIONS;
module.exports = CONFIG;
