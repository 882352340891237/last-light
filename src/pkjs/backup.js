// Backup codes: a whole setup (all four presets and the shared settings) as one short line of text.
//
// A code is "LL1-", then base64url of a small JSON text, then a 4-character check so a cut-off or mistyped
// code is refused. To keep it short it holds only what differs from the table below (and presets 2-4 only
// what differs from preset 1), with settings named by their place in the table.
//
// The table is what version 1 codes mean, so it must NEVER change, not even when a default in config.js does:
// old codes would then restore something else. A setting that isn't in the table travels by its own name.
//
// makeCodec() runs inside the settings page (see page.js), so the rules there apply: plain ES5, nothing from outside.
var TABLE = [
  ['BIG_MAP', '0'], ['BIG_STATUS', 1], ['POS_MAP', '0'], ['POS_TIME', '2'], ['ROW1', '1'], ['ROW2', '3'], ['ROW3', '2'],
  ['ROW4', '4'], ['TLA', '0'], ['TLB', '1'], ['SUN_MID', '0'], ['STATUS_X', '0'], ['TIDE_GRAPH', 1], ['TIDE_HTS', 0],
  ['ICON_STYLE', '0'], ['GREY_LBL', 0], ['CR11', '1'], ['CR12', '5'], ['CR13', '7'], ['CR14', '6'], ['CR21', '9'],
  ['CR22', '10'], ['CR23', '11'], ['CR24', '12'], ['CR31', '13'], ['CR32', '17'], ['CR33', '14'], ['CR34', '0'],
  ['CR41', '18'], ['CR42', '8'], ['CR43', '16'], ['CR44', '0'], ['MAP_STYLE', '2'], ['NIGHT', '4'], ['CLOUDS', 0],
  ['CLOUD_STYLE', '0'], ['MAP_PROJ', '0'], ['CROSS', '1'], ['RELIEF', '2'], ['SNOW', 1], ['SEASONS', 1],
  ['TWILIGHT_LINE', '1'], ['MAP_BORDER', '0'], ['MAP_ROUND', 1], ['MAP_ITEM1', '0'], ['MAP_ITEM2', '0'], ['MAP_ITEM3', '0'],
  ['MAP_ITEM4', '0'], ['MAP_ITEM5', '0'], ['MAP_ITEM6', '0'], ['MAP_ITEM7', '0'], ['MAP_ITEM8', '0'], ['POP_ORDER', '4'],
  ['POP_STYLE', '1'], ['POP_BOX', '0'], ['POP_CORNER', '0'], ['CLOCK24', 1], ['BOX_COL', '0'], ['BOX_INK', '0'],
  ['FACE_COL', '0'], ['FACE_INK', '0'], ['BOX_SUN', 0], ['DATE_L', '1'], ['DATE_R', '3'], ['SECOND_TZ', 'UTC'],
  ['UNITS', '0'], ['DAY_FMT', '0'], ['WIND_UNIT', '0'], ['PRESS_UNIT', '0'], ['FEELS', 0], ['CD_DATE', ''],
  ['HOL_MODE', '0'], ['HOL_PLACE', ''], ['CD_NAME', 'DAYS'], ['HEALTH_CHART', '0'], ['STEP_GOAL', 8000], ['SLEEP_GOAL', 8],
  ['FLICK1', '0'], ['VIEW_SECS', '60'], ['VIEW_LIGHT', 1], ['COMPASS_SECS', '10'], ['APP_START', '2'], ['APP_QUIT', '30'],
  ['G_TAPMAP', '3'], ['G_TAPTIME', '0'], ['TAP_ROWS', 1], ['G_UP', '1'], ['G_DOWN', '4'], ['G_LEFT', '11'], ['G_RIGHT', '6'],
  ['WROW2', '23'], ['WROW3', '8'], ['WZONE', '3'], ['WORLD1', 'LON'], ['WORLD2', 'NYC'], ['WORLD3', 'LAX'],
  ['WORLD4', 'TYO'], ['WORLD5', 'SYD'], ['WORLD6', 'DXB'], ['APP1', ''], ['APP2', ''], ['APP3', ''], ['APP4', ''],
  ['APP5', ''], ['APP6', ''], ['APP7', ''], ['APP8', ''], ['APP9', ''], ['PRESET_NAME1', 'Main'], ['PRESET_NAME2', 'Work'],
  ['PRESET_NAME3', 'Travel'], ['PRESET_NAME4', 'Beach'], ['SCHED_ON', 0], ['R1_WHEN', '2'], ['R1_PRESET', '2'],
  ['R1_FROM', '08:30'], ['R1_TO', '17:00'], ['R2_WHEN', '0'], ['R2_PRESET', '4'], ['R2_FROM', ''], ['R2_TO', ''],
  ['R3_WHEN', '0'], ['R3_PRESET', '3'], ['R3_FROM', ''], ['R3_TO', ''], ['R4_WHEN', '0'], ['R4_PRESET', '1'],
  ['R4_FROM', ''], ['R4_TO', ''], ['LOC_MODE', '0'], ['VIBE_BT', 1], ['CHIME_TUNE', '0'], ['CHIME_VOL', '50'],
  ['BUZZ_LEN', '0'], ['BUZZ_SPEED', '0'], ['HOUR_BUZZ', '0'], ['PAGE_MINI', 1]
];

function makeCodec(table) {
  var place = {}, original = {};
  table.forEach(function (pair, i) { place[pair[0]] = i.toString(36); original[pair[0]] = pair[1]; });

  function plain(value) { return value === true ? 1 : value === false ? 0 : value; }
  // What differs from another set of values. Settings the other set doesn't know are always included.
  function difference(values, from) {
    var out = {};
    Object.keys(values).forEach(function (key) {
      if (from[key] !== undefined && String(plain(values[key])) === String(plain(from[key]))) return;
      out[place[key] || key] = plain(values[key]);
    });
    return out;
  }
  function addDifference(from, changes) {
    var out = {};
    Object.keys(from).forEach(function (key) { out[key] = from[key]; });
    Object.keys(changes || {}).forEach(function (name) {
      // Places are lower case, setting names are upper case.
      var pair = /^[0-9a-z]+$/.test(name) ? table[parseInt(name, 36)] : [name];
      if (pair) out[pair[0]] = changes[name];
    });
    return out;
  }
  function check(text) {   // FNV-1a, as 4 base64url characters
    var hash = 2166136261, letters = 'ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_', out = '', i;
    for (i = 0; i < text.length; i++) {
      hash ^= text.charCodeAt(i);
      hash = (hash + (hash << 1) + (hash << 4) + (hash << 7) + (hash << 8) + (hash << 24)) >>> 0;
    }
    for (i = 0; i < 4; i++) out += letters.charAt((hash >>> (6 * i)) & 63);
    return out;
  }

  return {
    // setup: { active: 1-4, shared: {...}, presets: { 1: {...}, 2: {...} } }; a preset never used is left out.
    // setup.plugins: { id: name } of the plugin readings in use, whose ids differ from phone to phone.
    encode: function (setup) {
      var first = setup.presets[1], data = { a: +setup.active, s: difference(setup.shared, original), p: [difference(first, original)] }, n;
      for (n = 2; n <= 4; n++) data.p.push(setup.presets[n] ? difference(setup.presets[n], first) : 0);
      if (setup.plugins && Object.keys(setup.plugins).length) data.g = setup.plugins;
      var body = btoa(unescape(encodeURIComponent(JSON.stringify(data)))).replace(/\+/g, '-').replace(/\//g, '_').replace(/=/g, '');
      return 'LL1-' + body + check(body);
    },
    // The same setup back, or null when the text holds no complete code. Text around the code and line breaks in it are fine.
    decode: function (text) {
      var found = null;
      [String(text), String(text).replace(/\s+/g, '')].forEach(function (t) {
        var m = /LL1-([\w-]+)([\w-]{4})/.exec(t), data, presets = {}, n;
        if (found || !m || check(m[1]) !== m[2]) return;
        try { data = JSON.parse(decodeURIComponent(escape(atob(m[1].replace(/-/g, '+').replace(/_/g, '/'))))); } catch (e) { return; }
        if (!data || !data.p || !data.p[0]) return;
        presets[1] = addDifference(original, data.p[0]);
        for (n = 2; n <= 4; n++) if (data.p[n - 1]) presets[n] = addDifference(presets[1], data.p[n - 1]);
        found = { active: data.a >= 1 && data.a <= 4 ? data.a : 1, shared: addDifference(original, data.s), presets: presets, plugins: data.g || {} };
      });
      return found;
    }
  };
}

module.exports = { table: TABLE, makeCodec: makeCodec };
