// Whether page_face.js still says the same as the watch (face.c) about what each row shows and where, for every kind of
// map and place. It asks the watch program in preview.js, so it needs no browser.
'use strict';
const assert = require('assert');
const zlib = require('zlib');
const ROW_HEIGHT = 17, TALL_GRAPH_ROW = 10;

function startWatch() {
  const wasm = new WebAssembly.Module(zlib.inflateRawSync(Buffer.from(require('../../src/pkjs/preview'), 'base64url')));
  const imports = {};   // what it could ask of a computer, and never needs
  WebAssembly.Module.imports(wasm).forEach(({ module, name }) => { (imports[module] = imports[module] || {})[name] = () => 0; });
  const watch = new WebAssembly.Instance(wasm, imports).exports;
  if (watch._initialize) watch._initialize();
  return watch;
}

function rowsOnWatch(watch, settings, heights) {   // the kind of row drawn at each of these heights
  const text = Object.keys(settings).map((key) => key + '=' + settings[key]).join(' ') + '\0';
  Buffer.from(watch.memory.buffer).write(text, watch.line(), 'latin1');
  watch.draw_face();
  return heights.map((y) => watch.row_kind_at(y));
}

function rowsOnPage(settings) {   // [{y, kind}], from top to bottom
  const page = {
    number: (key) => settings[key] || 0, value: (key) => settings[key],
    range: (from, to) => Array.from({ length: to - from + 1 }, (_, i) => from + i)
  };
  require('../../src/pkjs/page_face')(page);
  const rows = page.faceRows(), shown = [];
  let y = 0;
  page.faceOrder().forEach((part) => {
    if (part === 'M') y += page.mapHeight(page.mapMode());
    else if (part === 'T') y += page.timeHeight();
    else if (!rows[part].isOff) {
      shown.push({ y: y + ROW_HEIGHT / 2 | 0, kind: rows[part].kind });
      if (rows[part].isTall) shown.push({ y: y + ROW_HEIGHT * 3 / 2 | 0, kind: TALL_GRAPH_ROW });
      y += rows[part].isTall ? 2 * ROW_HEIGHT : ROW_HEIGHT;
    }
  });
  return shown;
}

module.exports = function () {
  const watch = startWatch();
  const PICKS = [[1, 3, 2, 4, 6], [10, 8, 2, 4, 1], [10, 10, 2, 8, 8], [3, 10, 8, 2, 10], [1, 2, 3, 10, 9], [1, 2, 8, 3, 4], [8, 10, 10, 10, 2], [1, 2, 3, 4, 8]];
  let count = 0;
  PICKS.forEach((picks) => [0, 1, 2].forEach((timeSize) => [0, 1, 2, 3].forEach((size) => [0, 1].forEach((projection) => [0, 1].forEach((battery) => {
    [[0, 2], [0, 0], [5, 0], [2, 4], [1, 5], [6, 2], [0, 6]].forEach(([mapPlace, timePlace]) => {
      const settings = { BIG_MAP: size, MAP_PROJ: projection, BIG_STATUS: battery, POS_MAP: mapPlace, POS_TIME: timePlace, TIME_SIZE: timeSize };
      picks.forEach((kind, i) => { settings['ROW' + (i + 1)] = kind; });
      const rows = rowsOnPage(settings);
      assert.deepStrictEqual(rows.map((row) => row.kind), rowsOnWatch(watch, settings, rows.map((row) => row.y)), JSON.stringify(settings));
      count++;
    });
  })))));
  return count;
};
