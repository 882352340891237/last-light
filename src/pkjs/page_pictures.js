// A part of the settings page (see page.js): pictures of the watch, drawn by the watch's own code. preview.js holds
// that as WebAssembly (tools/preview builds it), and gets the settings as the message that the watch would get, so a
// picture can't differ from the watch.
module.exports = function (page) {
  var data = page.data;
  var WIDTH = 200;   // of the watch's screen
  var CLEAR = 192;   // opaque black: what an item is drawn on
  // The watch's 64 colours as its screen shows them, two hex digits for each of red, green and blue.
  var SCREEN_COLOURS = '000000001e410043870068ca2b4a2c27514f16638d007dce5e98605c9b7257a5a24cb4db8ee3918ee69e8aebc084f5f14a161b48274840488a2f6bcc564e365454544f67904180d0759a64759d7671a6a469b5dd9ee5949de7a09becc295f6f299353f983e5a9556948f74d29d5b4d9d60649a70999587d5afa072aea382abababa7bae2c9e89dc9eaa7c7f0c8c3f9f7e35462e25874e16aa3de83dce66e6be6727ce37fa7e194dff1aa86f1ad93efb5b8ecc3ebffeeabfff1b5fff6d3ffffff';
  var MOST_PICTURES = 400;

  var watch = null;   // the exports of tools/preview/preview.c, once loaded
  var pictures = {}, pictureCount = 0;

  // ---- Unpacking (a deflate stream, RFC 1951, in base64 with - and _). Older web views have no DecompressionStream.

  function inflate(text) {
    var MOST_BYTES = 1 << 19, END = 256;
    var LENGTHS = [3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258];
    var LENGTH_BITS = [0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0];
    var CODE_ORDER = [16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15];
    var binary = atob(text.replace(/-/g, '+').replace(/_/g, '/')), input = new Uint8Array(binary.length), i;
    for (i = 0; i < binary.length; i++) input[i] = binary.charCodeAt(i);
    var output = new Uint8Array(MOST_BYTES), size = 0, next = 0, held = 0, heldBits = 0;

    function bits(count) {
      while (heldBits < count) {
        held |= input[next++] << heldBits;
        heldBits += 8;
      }
      var value = held & ((1 << count) - 1);
      held >>>= count;
      heldBits -= count;
      return value;
    }
    function repeat(count, value) {
      var list = [];
      while (count--) list.push(value);
      return list;
    }
    function toTable(lengths) {   // a Huffman code from the length of each symbol's code
      var counts = repeat(16, 0), offsets = [0, 0], symbols = [], k;
      for (k = 0; k < lengths.length; k++) counts[lengths[k]]++;
      counts[0] = 0;
      for (k = 1; k < 15; k++) offsets[k + 1] = offsets[k] + counts[k];
      for (k = 0; k < lengths.length; k++) if (lengths[k]) symbols[offsets[lengths[k]]++] = k;
      return { counts: counts, symbols: symbols };
    }
    function symbol(table) {
      var code = 0, first = 0, index = 0;
      for (var length = 1; ; length++) {
        code |= bits(1);
        var count = table.counts[length];
        if (code - count < first) return table.symbols[index + code - first];
        index += count;
        first = (first + count) << 1;
        code <<= 1;
      }
    }
    function readTables() {   // the two tables that a block brings along
      var literalCount = bits(5) + 257, distanceCount = bits(5) + 1, codeCount = bits(4) + 4, codeLengths = repeat(19, 0), lengths = [];
      for (var k = 0; k < codeCount; k++) codeLengths[CODE_ORDER[k]] = bits(3);
      var codes = toTable(codeLengths);
      while (lengths.length < literalCount + distanceCount) {
        var code = symbol(codes);
        if (code < 16) lengths.push(code);
        else if (code === 16) lengths = lengths.concat(repeat(3 + bits(2), lengths[lengths.length - 1]));
        else lengths = lengths.concat(repeat(code === 17 ? 3 + bits(3) : 11 + bits(7), 0));
      }
      return { literals: toTable(lengths.slice(0, literalCount)), distances: toTable(lengths.slice(literalCount)) };
    }
    function fixedTables() {
      return { literals: toTable(repeat(144, 8).concat(repeat(112, 9), repeat(24, 7), repeat(8, 8))), distances: toTable(repeat(30, 5)) };
    }
    function copyStored() {
      held = heldBits = 0;   // it starts at a whole byte
      var length = input[next] | input[next + 1] << 8;
      next += 4;
      while (length--) output[size++] = input[next++];
    }
    function decode(tables) {
      var code;
      while ((code = symbol(tables.literals)) !== END) {
        if (code < END) {
          output[size++] = code;
          continue;
        }
        var length = LENGTHS[code - 257] + bits(LENGTH_BITS[code - 257]), step = symbol(tables.distances);
        var distance = step < 4 ? step + 1 : ((2 + (step & 1)) << ((step >> 1) - 1)) + 1 + bits((step >> 1) - 1);
        while (length--) {
          output[size] = output[size - distance];
          size++;
        }
      }
    }
    var isLast;
    do {
      isLast = bits(1);
      var type = bits(2);
      if (type === 0) copyStored();
      else decode(type === 1 ? fixedTables() : readTables());
    } while (!isLast);
    return output.subarray(0, size);
  }

  page.loadPictures = function () {
    if (!window.WebAssembly) return;
    function report(error) { console.log('preview: ' + error); }
    try {
      WebAssembly.compile(inflate(data.watch)).then(function (module) {
        var imports = {};   // it lists some system calls, but never makes them
        WebAssembly.Module.imports(module).forEach(function (each) {
          imports[each.module] = imports[each.module] || {};
          imports[each.module][each.name] = function () { return 0; };
        });
        return WebAssembly.instantiate(module, imports);
      }).then(function (instance) {
        watch = instance.exports;
        if (watch._initialize) watch._initialize();
        page.toggleClass(document.documentElement, 'll-live', true);   // shows the watch in the header
        page.redraw();
      }).catch(report);
    } catch (error) { report(error); }
  };

  // ---- The settings as the watch gets them (watch_settings.js), as KEY=value words

  // changes: values to use instead of the page's own. item: an item to draw, whose reading may not be in the settings.
  function settingsText(changes, item) {
    var words = [], configs = page.configs;
    function value(key) { return changes && changes[key] !== undefined ? changes[key] : page.value(key); }
    function addBytes(key, bytes) { words.push(key + '=b' + bytes.join()); }
    function toWhole(key) { return parseInt(value(key), 10) || 0; }

    Object.keys(configs).forEach(function (key) {
      var setting = value(key);
      if (key === 'RESET' || !/^[A-Z0-9_]+$/.test(key)) return;
      if (key === 'CD_NAME') {
        var name = String(setting || '').trim().toUpperCase().replace(/[^ -~]/g, '').slice(0, 7) || 'DAYS';
        words.push(key + '=c' + name.split('').map(function (letter) { return letter.charCodeAt(0); }).join());
        return;
      }
      if (key === 'CD_DATE') setting = String(setting || 0).replace(/-/g, '');   // yyyymmdd
      if (typeof setting === 'boolean') setting = setting ? 1 : 0;
      if (!/^-?\d+(\.\d+)?$/.test(String(setting))) return;
      words.push(key + '=' + (key === 'SLEEP_GOAL' ? Math.round(setting * 60) : parseInt(setting, 10)));
    });
    addBytes('CUSTOM', page.range(0, 15).map(function (i) { return toWhole('CR' + ((i >> 2) + 1) + ((i & 3) + 1)); }));
    addBytes('MAP_ITEMS', page.range(1, 8).map(function (i) { return toWhole('MAP_ITEM' + i); }));

    var shown = {}, readings = [];
    if (item !== undefined) shown[item] = true;
    else Object.keys(configs).filter(page.holdsItem).forEach(function (key) { shown[value(key)] = true; });
    Object.keys(shown).filter(function (id) { return page.plugins[id]; }).slice(0, 12).forEach(function (id) {
      readings = readings.concat(readingBytes(id, page.plugins[id]));
    });
    if (readings.length) addBytes('PLUGS', readings);

    var zone = page.options('SECOND_TZ').map(function (option) { return option.value; }).indexOf(value('SECOND_TZ'));
    var offset = data.offs[zone] || 0;
    words.push('SECOND_OFF=' + offset, 'SECOND_OFF2=' + offset, 'SECOND_NEXT=0');
    words.push('DOY=' + dayOfYear(new Date()));   // the map shows today's snow and seasons
    return words.join(' ');
  }

  function dayOfYear(date) {   // from 0
    var DAY = 24 * 3600 * 1000;
    return Math.round((Date.UTC(date.getFullYear(), date.getMonth(), date.getDate()) - Date.UTC(date.getFullYear(), 0, 1)) / DAY);
  }

  function readingBytes(id, reading) {   // as toBytes() in plugins.js
    function fixed(text, size) {
      var utf8 = unescape(encodeURIComponent(text)), bytes = [];
      for (var i = 0; i < size; i++) bytes.push(i < utf8.length ? utf8.charCodeAt(i) : 0);
      return bytes;
    }
    return [+id].concat(fixed(reading.state === 'denied' ? 'PERM' : reading.mark || 'PLUG', 5), fixed(reading.sample || '--', 11), 0, 0);
  }

  // ---- Pictures

  function pixelAt(memory, screen, x, y) { return memory[screen + y * WIDTH + x]; }

  function trim(memory, screen, area) {   // to the columns that an item uses
    var left = WIDTH, right = 0;
    for (var y = 0; y < area.height; y++) {
      for (var x = 0; x < WIDTH; x++) {
        if (pixelAt(memory, screen, x, area.top + y) === CLEAR) continue;
        left = Math.min(left, x);
        right = Math.max(right, x);
      }
    }
    if (left === WIDTH) return { left: 0, top: area.top, width: 1, height: area.height };   // nothing there
    return { left: left, top: area.top, width: Math.max(1, right - left + 1), height: area.height };
  }

  function toImage(memory, screen, area, isOnClear) {   // a picture's address
    var canvas = document.createElement('canvas'), context = canvas.getContext('2d'), at = 0;
    canvas.width = area.width;
    canvas.height = area.height;
    var image = context.createImageData(area.width, area.height);
    for (var y = 0; y < area.height; y++) {
      for (var x = 0; x < area.width; x++, at += 4) {
        var pixel = pixelAt(memory, screen, area.left + x, area.top + y), colour = parseInt(SCREEN_COLOURS.substr((pixel & 63) * 6, 6), 16);
        image.data[at] = colour >> 16;
        image.data[at + 1] = colour >> 8 & 255;
        image.data[at + 2] = colour & 255;
        image.data[at + 3] = isOnClear && pixel === CLEAR ? 0 : 255;
      }
    }
    context.putImageData(image, 0, 0);
    return canvas.toDataURL();
  }

  function readPopups(memory) {   // where the pop-ups are: [{item, left, top, width}]
    var at = watch.pops();
    return page.range(0, watch.npops() - 1).map(function (i) {
      var popup = memory.subarray(at + 4 * i, at + 4 * i + 4);
      return { item: popup[0], left: popup[1], top: popup[2], width: popup[3] };
    });
  }

  // Has the watch code draw something and cuts a rectangle out: {source, width, height, popups}, or null while (or if) it
  // isn't there. what: draw_face, draw_one_row or draw_one_item.
  function draw(what, number, changes, area) {
    if (!watch) return null;
    var isItem = what === 'draw_one_item', text = settingsText(changes, isItem ? number : undefined);
    var key = [what, number, area.left, area.top, area.width, area.height, text].join('|');
    if (pictures[key]) return pictures[key];
    if (pictureCount++ > MOST_PICTURES) {
      pictures = {};
      pictureCount = 1;
    }
    var memory = new Uint8Array(watch.memory.buffer), line = watch.line();
    for (var i = 0; i < text.length; i++) memory[line + i] = text.charCodeAt(i);
    memory[line + text.length] = 0;
    watch[what](number);
    memory = new Uint8Array(watch.memory.buffer);   // drawing may have moved it
    var screen = watch.fb();
    if (isItem) area = trim(memory, screen, area);
    var picture = { source: toImage(memory, screen, area, isItem), width: area.width, height: area.height };
    if (what === 'draw_face') picture.popups = readPopups(memory);
    pictures[key] = picture;
    return picture;
  }

  page.facePicture = function (changes, left, top, width, height) {
    return draw('draw_face', 0, changes, { left: left, top: top, width: width, height: height });
  };
  page.rowPicture = function (row, changes, height) { return draw('draw_one_row', +row, changes, { left: 0, top: 0, width: WIDTH, height: height || 17 }); };

  page.imageHtml = function (picture, hasSize) {
    if (!picture) return '';
    return '<img alt="" src="' + picture.source + '"' + (hasSize ? ' width="' + picture.width + '" height="' + picture.height + '"' : '') + '>';
  };
  page.itemHtml = function (item) {
    var picture = draw('draw_one_item', +item, null, { left: 0, top: 0, width: WIDTH, height: 16 });
    return picture ? page.imageHtml(picture, true) : '<b class="no-picture">' + page.escape(page.itemLabel(item)) + '</b>';
  };
  page.rowHtml = function (row) {
    var TALL_GRAPH = 10;
    return page.imageHtml(page.rowPicture(row, null, +row === TALL_GRAPH ? 34 : 17), true);
  };
};
