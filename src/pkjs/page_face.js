// A part of the settings page (see page.js): what the face will show, by the same rules as the watch (face.c), and the
// watch in the header that you can tap.
module.exports = function (page) {
  var ROWS = 5, LAST_ROW = ROWS - 1;   // the last one only with a smaller time
  var BATTERY_ROW = 8, TALL_GRAPH_ROW = 10;
  var BIG = 1, HUGE = 2;   // map modes: 0 is small, 1 full width, 2 huge, 3 full-width Robinson

  page.mapMode = function (changes) {
    function value(key) { return changes && changes[key] !== undefined ? +changes[key] : page.number(key); }
    var size = value('BIG_MAP');
    return size > HUGE && !value('MAP_PROJ') ? BIG : size;
  };
  page.isSmallMap = function (mode) { return mode % 3 === 0; };   // with room beside it
  page.mapHeight = function (mode) { return [70, 87, 104, 87][mode]; };   // with the line or two under it
  page.isTimeLarge = function (changes) { return !+(changes && changes.TIME_SIZE !== undefined ? changes.TIME_SIZE : page.number('TIME_SIZE')); };
  page.timeHeight = function (changes) { return page.isTimeLarge(changes) ? 90 : 73; };
  page.popups = function () { return page.range(1, 8).map(function (i) { return page.number('MAP_ITEM' + i); }).filter(Boolean); };

  // From top to bottom: 'M' for the map, 'T' for the time and '0' to '4' for the rows.
  page.faceOrder = function () {
    var places = page.range(0, ROWS + 1).map(function () { return null; }), time = page.number('POS_TIME'), row = 0;
    places[page.number('POS_MAP')] = 'M';
    while (places[time] !== null) time = (time + 1) % places.length;
    places[time] = 'T';
    return places.map(function (part) { return part === null ? String(row++) : part; });
  };

  function isRow(part) { return part !== undefined && part !== 'M' && part !== 'T'; }

  // What each row really shows: {kind, note: why that isn't what was picked, isOff, isAbsent, isForced, isPicked, isTall}.
  page.faceRows = function () {
    var mode = page.mapMode(), rowsForMap = mode === HUGE ? 2 : mode > 0 ? 1 : 0, rowsShown = ROWS - rowsForMap - (page.isTimeLarge() ? 1 : 0);
    var order = page.faceOrder(), rows = [], lowest = null, hasBattery = false, hasLostBattery = false, isTaken = false;
    order.filter(isRow).forEach(function (part) {
      var number = +part, row = rows[number] = { kind: page.number('ROW' + (number + 1)), note: '' };
      row.isOff = number >= rowsShown;
      row.isAbsent = number === LAST_ROW && page.isTimeLarge();   // not even offered
      if (row.isOff) {
        if (row.kind === BATTERY_ROW && !row.isAbsent) hasLostBattery = true;
        row.note = 'No room with this map';
        return;
      }
      lowest = row;
      if (row.kind === BATTERY_ROW) hasBattery = true;
    });
    if ((hasLostBattery || (!page.isSmallMap(mode) && page.value('BIG_STATUS'))) && !hasBattery && lowest) {
      lowest.kind = BATTERY_ROW;
      lowest.note = 'Here with a big map';
      lowest.isForced = true;
      lowest.isPicked = hasLostBattery;   // for a row that the map has taken, so the setting doesn't change it
    }
    order.forEach(function (part, i) {
      if (!isRow(part)) {
        isTaken = false;
        return;
      }
      var row = rows[part], next = order[i + 1];
      if (row.isOff) return;
      if (isTaken) {
        row.isOff = true;
        row.note = 'Taken by the tall graph above';
        isTaken = false;
      } else if (row.kind === TALL_GRAPH_ROW && isRow(next) && !rows[next].isOff && rows[next].kind !== BATTERY_ROW) {
        row.isTall = isTaken = true;
      }
    });
    return rows;
  };
  page.isRowUsed = function (kind) { return page.faceRows().some(function (row) { return !row.isOff && row.kind === kind; }); };

  // The whole face, with clear places over it to tap.
  page.faceHtml = function () {
    var ROW_HEIGHT = 17, WIDTH = 200;
    var picture = page.facePicture(null, 0, 0, WIDTH, 228), html = page.imageHtml(picture, true), rows = page.faceRows(), y = 0;
    if (!picture) return '';
    function addTapArea(target, left, top, width, height) {
      html += '<i class="tap-area" data-a="go" data-v="' + target + '" style="left:' + left + 'px;top:' + top + 'px;width:' + width + 'px;height:' + height + 'px"></i>';
    }
    page.faceOrder().forEach(function (part) {
      var height;
      if (part === 'M') {
        height = page.mapHeight(page.mapMode());
        addTapArea('M', 0, y, WIDTH, height);
        if (page.isSmallMap(page.mapMode())) addTapArea('M:ll-beside', 0, y, 34, 69);
      } else if (part === 'T') {
        height = page.timeHeight();
        addTapArea('T', 0, y, WIDTH, height);
      } else {
        height = rows[part].isOff ? 0 : rows[part].isTall ? 2 * ROW_HEIGHT : ROW_HEIGHT;
        if (height) addTapArea(part, 0, y, WIDTH, height);
      }
      y += height;
    });
    picture.popups.forEach(function (popup) { addTapArea('M:ll-pops', popup.left - 5, popup.top - 3, popup.width + 10, 18); });
    return html;
  };
};
