// The settings page's own look and behaviour, on top of Clay. This function runs INSIDE the page: Clay
// turns it into text, so it must not use anything from outside itself, and must be plain ES5. Never write
// a dollar sign followed by an ampersand, quote, backtick or another dollar sign: Clay's text replacement eats them.
//
// Clay still builds every control in config.js and still owns the values: this file only reads and sets
// Clay items (V and S below), so message keys, stored values and defaults are exactly Clay's. A setting
// this file doesn't know about simply shows as a normal Clay control in its section. If anything here
// fails, the plain Clay page is what's left.
//
// The watch pictures are drawn by the watch's own C code (preview.js, WebAssembly from tools/preview): the
// page hands it the settings as the message the watch would get, so the preview can't differ from the watch.
//
// From index.js, in clay.meta.userData: lists (option lists, sent once each), watch (preview.js), offs (the
// second time's offset for each zone), pics (pics.js, the full screens), snaps (the saved presets), starts
// (starting looks of new presets), names, backup (backup.js), isApp.
module.exports = function () {
  var clay = this, U = clay.meta.userData || {}, P = U.pics || {};
  clay.config.forEach(function (sec) {
    (sec.items || []).forEach(function (i) {
      if (typeof i.options === 'number') i.options = U.lists[i.options];
      // Readings of other Pebble plugins (plugins.js) are only known on the phone, so they aren't in config.js
      if (/^(CR\d\d|MAP_ITEM\d)$/.test(i.messageKey)) i.options = i.options.concat((U.plugins || []).map(function (p) { return { label: p.label, value: p.value }; }));
    });
  });

  function start() {
    var form = document.getElementById('main-form');
    var conf = {}, box = {}, secs = {}, secOf = {}, widgets = [], openId = '';

    // ------------------------------------------------------------ values
    function V(k) { var i = clay.getItemByMessageKey(k); return i ? i.get() : undefined; }
    function N(k) { return parseInt(V(k), 10) || 0; }
    function S(k, v) { var i = clay.getItemByMessageKey(k); if (i) i.set(typeof v === 'boolean' ? v : String(v)); refresh(); }
    function esc(s) { return String(s).replace(/[&<>"']/g, function (c) { return '&#' + c.charCodeAt(0) + ';'; }); }
    function options(k) { return (conf[k] && conf[k].options) || []; }
    function labelIn(k, v) { var o = options(k).filter(function (x) { return x.value === String(v); })[0]; return o ? o.label : ''; }
    var PLUGIN = 200, plug = {};   // plugin readings by item id: ids from PLUGIN up, Pebble favourites from 240
    (U.plugins || []).forEach(function (p) { plug[p.value] = p; });
    function itemLabel(id) { var s = labelIn('MAP_ITEM1', id); return +id >= PLUGIN && +id < 240 ? s : short(s); }
    function short(s) { return s.replace(/ \(.*$/, '').replace(/:.*$/, ''); }
    function range(a, b) { var r = []; while (a <= b) r.push(a++); return r; }

    function el(cls, html) { var d = document.createElement('div'); d.className = cls; d.innerHTML = html || ''; return d; }
    // Replace a widget's contents only when they changed, keeping the keyboard focus where it was.
    function put(e, html) {
      if (e.llHtml === html) return;
      var a = document.activeElement, id = a && e.contains(a) ? a.getAttribute('data-f') : null;
      e.llHtml = html; e.innerHTML = html;
      if (id) { var n = e.querySelector('[data-f="' + id + '"]'); if (n) n.focus(); }
    }
    function btn(act, arg, cls, html, label) {
      return '<button type="button" class="' + cls + '" data-a="' + act + '" data-v="' + esc(arg) + '" data-f="' + act + esc(arg) + '"' + (label ? ' aria-label="' + esc(label) + '"' : '') + '>' + html + '</button>';
    }

    clay.config.filter(function (c) { return c.type === 'section'; }).forEach(function (c, i) {
      secs[c.id] = { conf: c, el: form.querySelectorAll('.section')[i] };
      c.items.forEach(function (it) { if (it.messageKey) { conf[it.messageKey] = it; secOf[it.messageKey] = c.id; box[it.messageKey] = clay.getItemByMessageKey(it.messageKey).$element[0]; } });
    });

    // Shorter names for places where the heading already says the rest. The controls and values stay the same.
    var LABELS = { SUN_MID: 'In the middle', TIDE_GRAPH: 'Small tide curve', TIDE_HTS: 'Height of each tide', STATUS_X: 'Third item', BIG_STATUS: 'Battery, Bluetooth and heart rate in the last row', BIG_MAP: 'Size', MAP_PROJ: 'Shape', MAP_STYLE: 'Colours',
      DATE_L: 'Left of the date line', DATE_R: 'Right of the date line', FACE_COL: 'Rows: background', FACE_INK: 'Rows: text colour' };
    var SIZES = ['Normal', 'Big', 'Huge', 'Big Robinson'];
    Object.keys(LABELS).forEach(function (k) {
      if (!conf[k]) return;
      conf[k].label = LABELS[k];
      var e = box[k].querySelector('.label'); if (e) e.textContent = LABELS[k];
    });
    options('BIG_MAP').forEach(function (o) { o.label = SIZES[o.value] || o.label; });
    ['BIG_MAP', 'STATUS_X'].forEach(function (k) { if (box[k]) box[k].className += ' brief'; });   // their descriptions are about config.js's own order
    if (box.DAY_FMT && box.DAY_FMT.querySelector('.description')) box.DAY_FMT.querySelector('.description').textContent = 'For the sky view and other dates with a month. The date under the time is set in Time and date.';
    secs.about.el.querySelector('h4').textContent = 'Privacy and sources';
    [].forEach.call(secs.presets.el.querySelectorAll('.component-text'), function (e) { e.innerHTML = e.innerHTML.replace('is selected when you press Save', 'is selected'); });

    // ------------------------------------------------------------ pictures, drawn by the watch's own code
    var W = null, urls = {}, nUrls = 0;
    // The screen's 64 colours as they look on the watch (as pebble-tool's screenshots show them).
    var LOOK = '000000001e410043870068ca2b4a2c27514f16638d007dce5e98605c9b7257a5a24cb4db8ee3918ee69e8aebc084f5f14a161b48274840488a2f6bcc564e365454544f67904180d0759a64759d7671a6a469b5dd9ee5949de7a09becc295f6f299353f983e5a9556948f74d29d5b4d9d60649a70999587d5afa072aea382abababa7bae2c9e89dc9eaa7c7f0c8c3f9f7e35462e25874e16aa3de83dce66e6be6727ce37fa7e194dff1aa86f1ad93efb5b8ecc3ebffeeabfff1b5fff6d3ffffff';
    function unpack(text) {   // base64 (with - and _), then inflate (RFC 1951)
      var b = atob(text.replace(/-/g, '+').replace(/_/g, '/')), src = new Uint8Array(b.length), i, at = 0, hold = 0, have = 0;
      for (i = 0; i < b.length; i++) src[i] = b.charCodeAt(i);
      var out = new Uint8Array(1 << 19), n = 0;
      function bits(k) { while (have < k) { hold |= src[at++] << have; have += 8; } var v = hold & ((1 << k) - 1); hold >>>= k; have -= k; return v; }
      function table(lens) {
        var count = [], offs = [0, 0], syms = [], k;
        for (k = 0; k < 16; k++) count[k] = 0;
        for (k = 0; k < lens.length; k++) count[lens[k]]++;
        count[0] = 0;
        for (k = 1; k < 15; k++) offs[k + 1] = offs[k] + count[k];
        for (k = 0; k < lens.length; k++) if (lens[k]) syms[offs[lens[k]]++] = k;
        return { c: count, s: syms };
      }
      function sym(t) { var code = 0, first = 0, index = 0, len = 1, c; for (;; len++) { code |= bits(1); c = t.c[len]; if (code - c < first) return t.s[index + code - first]; index += c; first = (first + c) << 1; code <<= 1; } }
      function fill(k, v) { var a = []; while (k--) a.push(v); return a; }
      var LB = [3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258], LX = [0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0];
      var ORDER = [16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15], last, type, lt, dt, s, len, dist, lens, nl, nd, nc;
      do {
        last = bits(1); type = bits(2);
        if (type === 0) {
          hold = have = 0; len = src[at] | src[at + 1] << 8; at += 4;
          while (len--) out[n++] = src[at++];
          continue;
        }
        if (type === 1) { lt = table(fill(144, 8).concat(fill(112, 9), fill(24, 7), fill(8, 8))); dt = table(fill(30, 5)); } else {
          nl = bits(5) + 257; nd = bits(5) + 1; nc = bits(4) + 4; lens = fill(19, 0);
          for (i = 0; i < nc; i++) lens[ORDER[i]] = bits(3);
          lt = table(lens); lens = [];
          while (lens.length < nl + nd) {
            s = sym(lt);
            if (s < 16) lens.push(s); else { len = s === 16 ? 3 + bits(2) : s === 17 ? 3 + bits(3) : 11 + bits(7); lens = lens.concat(fill(len, s === 16 ? lens[lens.length - 1] : 0)); }
          }
          lt = table(lens.slice(0, nl)); dt = table(lens.slice(nl));
        }
        while ((s = sym(lt)) !== 256) {
          if (s < 256) { out[n++] = s; continue; }
          len = LB[s - 257] + bits(LX[s - 257]); s = sym(dt);
          dist = s < 4 ? s + 1 : ((2 + (s & 1)) << ((s >> 1) - 1)) + 1 + bits((s >> 1) - 1);
          while (len--) { out[n] = out[n - dist]; n++; }
        }
      } while (!last);
      return out.subarray(0, n);
    }
    function loadWatch() {
      if (!U.watch || !window.WebAssembly) return;
      try {
        WebAssembly.compile(unpack(U.watch)).then(function (mod) {
          var imp = {};
          WebAssembly.Module.imports(mod).forEach(function (x) { (imp[x.module] = imp[x.module] || {})[x.name] = function () { return 0; }; });   // it never needs the system
          return WebAssembly.instantiate(mod, imp);
        }).then(function (inst) {
          W = inst.exports;
          if (W._initialize) W._initialize();
          document.documentElement.className += ' ll-live';
          refresh();
        }).catch(function (e) { console.log('preview: ' + e); });
      } catch (e) { console.log('preview: ' + e); }
    }
    // The settings as the watch receives them (sendSettings() in index.js); over: values to try instead.
    function message(over, item) {
      var out = [], get = function (k) { return over && over[k] !== undefined ? over[k] : V(k); };
      Object.keys(conf).forEach(function (k) {
        var v = get(k);
        if (k === 'RESET' || !/^[A-Z0-9_]+$/.test(k)) return;
        if (typeof v === 'boolean') v = v ? 1 : 0;
        if (k === 'CD_DATE') v = String(v || 0).replace(/-/g, '');   // yyyymmdd
        if (k === 'CD_NAME') { v = String(v || '').trim().toUpperCase().replace(/[^ -~]/g, '').slice(0, 7) || 'DAYS'; out.push(k + '=c' + v.split('').map(function (c) { return c.charCodeAt(0); }).join()); return; }
        if (!/^-?\d+(\.\d+)?$/.test(String(v))) return;
        out.push(k + '=' + (k === 'SLEEP_GOAL' ? Math.round(v * 60) : parseInt(v, 10)));
      });
      function bytes(name, keys) { out.push(name + '=' + keys.map(function (k, i) { return (i ? ',' : 'b') + (parseInt(get(k), 10) || 0); }).join('')); }
      bytes('CUSTOM', range(0, 15).map(function (i) { return 'CR' + ((i >> 2) + 1) + ((i & 3) + 1); }));
      bytes('MAP_ITEMS', range(1, 8).map(function (i) { return 'MAP_ITEM' + i; }));
      // Plugin readings as plugins.js sends them: id, label (5 bytes), text (11 bytes), then 0s
      var chosen = {}, plugs = [];
      if (item !== undefined) chosen[item] = 1;
      else Object.keys(conf).forEach(function (k) { if (/^(CR\d\d|MAP_ITEM\d)$/.test(k)) chosen[get(k)] = 1; });
      Object.keys(chosen).filter(function (id) { return plug[id]; }).slice(0, 12).forEach(function (id) {
        var p = plug[id], a = [+id];
        function text(s, n) { s = unescape(encodeURIComponent(s)); for (var i = 0; i < n; i++) a.push(i < s.length ? s.charCodeAt(i) : 0); }
        text(p.state === 'denied' ? 'PERM' : p.mark || 'PLUG', 5); text(p.sample || '--', 11); a.push(0, 0);
        plugs = plugs.concat(a);
      });
      if (plugs.length) out.push('PLUGS=b' + plugs.join());
      var z = options('SECOND_TZ').map(function (o) { return o.value; }).indexOf(get('SECOND_TZ')), off = (U.offs || [])[z] || 0;
      out.push('SECOND_OFF=' + off, 'SECOND_OFF2=' + off, 'SECOND_NEXT=0');
      var d = new Date();   // the map's snow and seasons are today's: day of the year from 0, on the local calendar
      out.push('DOY=' + Math.round((Date.UTC(d.getFullYear(), d.getMonth(), d.getDate()) - Date.UTC(d.getFullYear(), 0, 1)) / 864e5));
      return out.join(' ');
    }
    // Draws and cuts out a rectangle: a picture's address. fn: draw_face, draw_one_row or draw_one_item. An item is trimmed
    // to its ink on a clear background. Returns { src, w, h }, or null while (or if) the drawing code isn't there.
    function shot(fn, arg, over, x, y, w, h) {
      if (!W) return null;
      var line = message(over, fn === 'draw_one_item' ? arg : undefined), key = [fn, arg, x, y, w, h, line].join('|'), i, j, c, d;
      if (urls[key]) return urls[key];
      if (nUrls++ > 400) { urls = {}; nUrls = 1; }
      var mem = new Uint8Array(W.memory.buffer), at = W.line();
      for (i = 0; i < line.length; i++) mem[at + i] = line.charCodeAt(i);
      mem[at + i] = 0;
      W[fn](arg);
      mem = new Uint8Array(W.memory.buffer); at = W.fb();
      if (fn === 'draw_one_item') {
        for (i = 0, x = 200, w = 0; i < h; i++) for (j = 0; j < 200; j++) if (mem[at + (y + i) * 200 + j] !== 192) { x = Math.min(x, j); w = Math.max(w, j); }
        w = Math.max(1, w - x + 1);
        if (x === 200) x = 0;
      }
      var cv = document.createElement('canvas'), g = cv.getContext('2d'), im;
      cv.width = w; cv.height = h; im = g.createImageData(w, h);
      for (i = d = 0; i < h; i++) for (j = 0; j < w; j++, d += 4) {
        c = mem[at + (y + i) * 200 + x + j];
        var rgb = parseInt(LOOK.substr((c & 63) * 6, 6), 16);
        im.data[d] = rgb >> 16; im.data[d + 1] = rgb >> 8 & 255; im.data[d + 2] = rgb & 255; im.data[d + 3] = c === 192 && fn === 'draw_one_item' ? 0 : 255;
      }
      g.putImageData(im, 0, 0);
      urls[key] = { src: cv.toDataURL(), w: w, h: h };
      if (fn === 'draw_face') {
        mem = new Uint8Array(W.memory.buffer); at = W.pops(); d = urls[key].pops = [];
        for (i = 0; i < W.npops(); i++) d.push([mem[at + 4 * i], mem[at + 4 * i + 1], mem[at + 4 * i + 2], mem[at + 4 * i + 3]]);
      }
      return urls[key];
    }
    function img(p, sized) { return p ? '<img alt="" src="' + p.src + '"' + (sized ? ' width="' + p.w + '" height="' + p.h + '"' : '') + '>' : ''; }
    function itemPic(i, over) { return img(shot('draw_one_item', +i, over, 0, 0, 200, 16), true) || '<b class="tx">' + esc(itemLabel(i)) + '</b>'; }
    function rowPic(r, over) { return img(shot('draw_one_row', +r, over, 0, 0, 200, +r === 10 ? 34 : 17), true); }
    var ROW_SHORT = ['Empty', 'Sun', 'Weather', 'Tides', 'Health', 'Last week', 'This week', 'Next week', 'Battery', 'Weather graph', 'Tall weather graph', 'Custom 1', 'Custom 2', 'Custom 3', 'Custom 4'];
    function rowName(v) { return ROW_SHORT[+v] || labelIn('ROW1', v); }

    // ------------------------------------------------------------ the face as it will look
    function mapMode() { var big = N('BIG_MAP'), rob = N('MAP_PROJ'); return rob && big >= 2 ? big : big ? 1 : 0; }   // big_mode() in main.c
    // Top to bottom: 'M' map, 'T' time, 0-3 rows. The same filling order as the watch.
    function stack() {
      var a = [null, null, null, null, null, null], p = N('POS_TIME'), k = 0;
      a[N('POS_MAP')] = 'M';
      while (a[p] !== null) p = (p + 1) % 6;
      a[p] = 'T';
      return a.map(function (x) { return x === null ? k++ : x; });
    }
    function rowState() {   // what each of the four rows really shows, and why when it isn't what was picked
      var m = mapMode(), st = stack(), out = {}, last = -1, has = false, skip = false;
      st.forEach(function (x) {
        if (typeof x !== 'number') return;
        out[x] = { r: N('ROW' + (x + 1)), note: '', off: (m && x === 3) || (m === 2 && x === 2) };
        if (out[x].off) out[x].note = 'No room with this map';
        else { last = x; if (out[x].r === 8) has = true; }
      });
      if (m && V('BIG_STATUS') && !has && last >= 0) { out[last].r = 8; out[last].note = 'Here with a big map'; out[last].auto = true; }
      st.forEach(function (x, i) {
        if (typeof x !== 'number') { skip = false; return; }
        if (out[x].off) return;
        if (skip) { skip = false; out[x].off = true; out[x].note = 'Taken by the tall graph above'; return; }
        if (out[x].r === 10) { var nx = st[i + 1]; if (typeof nx === 'number' && !out[nx].off) skip = out[x].tall = true; }
      });
      return out;
    }
    function popItems() { return range(1, 8).map(function (i) { return N('MAP_ITEM' + i); }).filter(Boolean); }

    function mapHeight(m) { return [70, 87, 104, 87][m]; }   // with the 1 or 2 px gap under it
    // The whole face, with clear places to tap over it.
    function face() {
      var m = mapMode(), rs = rowState(), p = shot('draw_face', 0, null, 0, 0, 200, 228), h = img(p, true), y = 0;
      function spot(act, arg, x, top, w, hh) { h += '<i class="hit" data-a="' + act + '" data-v="' + arg + '" style="left:' + x + 'px;top:' + top + 'px;width:' + w + 'px;height:' + hh + 'px"></i>'; }
      if (!p) return '';
      stack().forEach(function (x) {
        var hh = x === 'M' ? mapHeight(m) : x === 'T' ? 90 : rs[x].off ? 0 : rs[x].tall ? 34 : 17;
        if (x === 'M') { spot('go', 'M', 0, y, 200, hh); if (m % 3 === 0) spot('go', 'M:ll-beside', 0, y, 34, 69); }
        else if (x === 'T') spot('go', 'T', 0, y, 200, hh);
        else if (hh) spot('go', x, 0, y, 200, hh);
        y += hh;
      });
      p.pops.forEach(function (q) { spot('go', 'M:ll-pops', q[1] - 5, q[2] - 3, q[3] + 10, 18); });
      return h;
    }

    // ------------------------------------------------------------ presets
    var OWN = /^(PRESET_|SCHED_|R[1-4]_|SAVE_WORK|SAVE_HOME|RESET$|PAGE_MINI$)/;   // shared by all presets: GLOBAL in presets.js
    var snaps = U.snaps || {};    // the presets as the phone had them when the page opened
    var held = {};                // this page's values of the presets that aren't showing
    var base = {}, base0;         // what the phone has now: per preset (only those opened here), and the shared settings
    var savedPreset = '';         // the preset the phone has in use
    function set(k, v) { clay.getItemByMessageKey(k).set(v); }
    function collect() { var o = {}; Object.keys(conf).forEach(function (k) { if (!OWN.test(k)) o[k] = V(k); }); return o; }
    function shared() { var o = {}; Object.keys(conf).forEach(function (k) { if (OWN.test(k) && k !== 'PRESET_SNAPS' && k !== 'PRESET_ACTIVE') o[k] = V(k); }); return o; }
    function differs(a, b) { return Object.keys(a).filter(function (k) { return String(a[k]) !== String(b[k]); }); }
    function presetName(n) { return String(V('PRESET_NAME' + n) || '').trim() || (U.names || [])[n - 1] || 'Preset ' + n; }
    // A stored preset can miss settings that are newer than it: those get their defaults.
    function complete(from) {
      var o = {};
      Object.keys(conf).forEach(function (k) {
        if (OWN.test(k)) return;
        var v = from[k] === undefined ? conf[k].defaultValue : from[k];
        o[k] = conf[k].type === 'toggle' ? v === true || v === 'true' || +v === 1 : v;
      });
      return o;
    }
    function startLook(n) {   // never opened: a copy of preset 1 plus its own starting look, as in presets.js
      var o = {}, first = n === '1' ? collect() : presetValues('1'), st = (U.starts || {})[n] || {}, k;
      for (k in first) o[k] = first[k];
      for (k in st) o[k] = st[k];
      return o;
    }
    function presetValues(n) { return n === V('PRESET_ACTIVE') ? collect() : held[n] || (snaps[n] ? complete(snaps[n]) : startLook(n)); }
    function changedPresets() { return ['1', '2', '3', '4'].filter(function (n) { return base[n] && differs(presetValues(n), base[n]).length; }); }
    function keep() {   // hand the other presets changed on this page to presets.js
      var cur = V('PRESET_ACTIVE'), o = {};
      if (savedPreset && cur !== savedPreset) o[savedPreset] = presetValues(savedPreset);   // it may never have been stored as a preset, so without this its settings would be lost
      changedPresets().forEach(function (n) { if (n !== cur) o[n] = presetValues(n); });
      set('PRESET_SNAPS', JSON.stringify(o));
    }
    function show(n, values) {   // puts a preset on the page
      Object.keys(values).forEach(function (k) { if (conf[k]) set(k, values[k]); });
      set('PRESET_ACTIVE', n);
      delete held[n];
      if (!base[n]) base[n] = collect();
    }
    function usePreset(n) {
      var cur = V('PRESET_ACTIVE'), next = presetValues(n);
      if (n === cur) return;
      record();
      held[cur] = collect();
      show(n, next);
      keep(); refresh();
    }

    // ------------------------------------------------------------ undo and redo
    // Every settled change adds the whole setup to a list, and undo steps back through it. Looking at another
    // preset isn't a change, but each step remembers which one was showing, so undo goes to where the change was.
    var steps = [], at = -1, typing = false, note = '', noteTimer = 0;
    function setup() {
      var s = { active: V('PRESET_ACTIVE'), presets: {}, shared: shared() }, n;
      ['SAVE_WORK', 'SAVE_HOME', 'RESET'].forEach(function (k) { delete s.shared[k]; });   // these do something once, so there's nothing to undo
      for (n in held) s.presets[n] = held[n];
      s.presets[s.active] = collect();
      return s;
    }
    // The settings that differ. A preset only one of them holds was opened in between, not changed.
    function changesBetween(a, b) {
      var out = differs(a.shared, b.shared), n;
      for (n in a.presets) if (b.presets[n]) out = out.concat(differs(a.presets[n], b.presets[n]));
      return out;
    }
    function record() {
      if (typing) return;   // a field being typed in counts once, when it's left
      var s = setup();
      if (at >= 0 && !changesBetween(s, steps[at]).length) { s.from = steps[at].from; steps[at] = s; return; }
      s.from = s.active;
      steps = steps.slice(Math.max(0, at - 99), at + 1); steps.push(s); at = steps.length - 1;
    }
    function apply(s, active) {
      var n, was = V('PRESET_ACTIVE');
      held[was] = collect();
      for (n in s.presets) held[n] = s.presets[n];
      Object.keys(s.shared).forEach(function (k) { if (conf[k]) set(k, s.shared[k]); });
      show(active, held[active] || presetValues(active));
      s.active = active; s.presets[active] = collect();
      keep(); refresh();
    }
    function say(text) { note = text; clearTimeout(noteTimer); noteTimer = setTimeout(function () { note = ''; refresh(); }, 4000); refresh(); }
    function travel(by) {
      typing = false; record();
      var a = steps[at], b = steps[at + by], where = {}, names;
      if (!b) return;
      changesBetween(a, b).forEach(function (k) { where[secOf[k]] = 1; });
      names = Object.keys(where);
      at += by;
      apply(b, by < 0 ? b.active : b.from);
      say((by < 0 ? 'Undone' : 'Redone') + (names.length === 1 ? ': ' + secs[names[0]].title : ''));
    }

    // ------------------------------------------------------------ live changes
    // Newer Pebble apps give the page a way to talk to index.js while it's open (window.Pebble.sendMessage). Then
    // every change is stored and sent straight away and Save becomes Done. Without it, or if the phone's
    // script stops answering, Save does the work as before.
    var live = false, sending = false, sendTimer = 0, lastSend = 0, watchState = '';
    function ask(msg) {
      return window.Pebble.sendMessage('pkjs', msg).then(function (r) { if (!r || r.error || !r.ok) throw new Error(r && r.error || 'no answer'); return r; });
    }
    function goLive() {   // again every 20 seconds, which also tells index.js that the page is still open
      if (!window.Pebble || !window.Pebble.sendMessage || !window.Promise || document.hidden) return;
      ask({ type: 'open' }).then(function (r) {
        var news = false;
        (r.plugins || []).forEach(function (p) {   // readings that arrived since
          var was = plug[p.value];
          if (!was || was.sample === p.sample && was.state === p.state && was.label === p.label) return;
          was.sample = p.sample; was.state = p.state; was.mark = p.mark; was.label = p.label; news = true;
          Object.keys(conf).forEach(function (k) { if (/^(CR\d\d|MAP_ITEM\d)$/.test(k)) options(k).forEach(function (o) { if (o.value === p.value) o.label = p.label; }); });
        });
        if (!live || news) { live = true; refresh(); }
      }, function () { if (live) { live = false; refresh(); } });
    }
    function unsaved() { return V('PRESET_ACTIVE') !== savedPreset || differs(shared(), base0).length || changedPresets().length; }
    function sendLive() {
      clearTimeout(sendTimer);
      if (!live || sending || !unsaved()) return;
      keep();
      var sent = { active: V('PRESET_ACTIVE'), shared: shared(), presets: {} };
      changedPresets().concat(sent.active, savedPreset).forEach(function (n) { sent.presets[n] = presetValues(n); });
      sending = true; lastSend = Date.now(); watchState = 'sending';
      ask({ type: 'settings', response: JSON.stringify(clay.serialize()) }).then(function (r) {
        var n;
        sending = false;
        for (n in sent.presets) base[n] = sent.presets[n];
        base0 = sent.shared; savedPreset = sent.active;
        ['SAVE_WORK', 'SAVE_HOME'].forEach(function (k) { base0[k] = false; if (V(k)) set(k, false); });
        if (Object.keys(sent.presets[sent.active]).some(function (k) { return /^(CR\d\d|MAP_ITEM\d)$/.test(k) && +sent.presets[sent.active][k] >= PLUGIN; })) setTimeout(goLive, 2500);   // for a newly picked reading's value
        if (r.placeAsked) toast(r.placeKnown ? 'This place is saved' : 'Not saved: your location isn\'t known yet');
        refresh();
      }, function () { sending = live = false; refresh(); });   // Save is back, with everything not yet stored
    }
    // The first change goes at once, because the page may be closed right after it. Quick ones after it are sent together.
    function sendSoon() {
      clearTimeout(sendTimer);
      if (live && !sending && !typing && unsaved()) sendTimer = setTimeout(sendLive, Date.now() - lastSend > 1000 ? 0 : 400);
    }
    function stateText() {
      var ok = watchState !== 'failed' && watchState !== 'sending';
      if (note) return esc(note);
      return !live ? '' : '<i' + (ok ? '' : ' class="wait"') + '></i>' + (watchState === 'sending' ? 'Sending to your watch' : ok ? 'Live on your watch' : 'Saved. Watch not connected');
    }
    function startLive() {
      if (!window.Pebble || !window.Pebble.sendMessage) return;
      window.Pebble.addEventListener('message', function (e) {
        if (e.data && e.data.type === 'watch') { watchState = e.data.ok ? 'ok' : 'failed'; refresh(); }
      });
      window.Pebble.addEventListener('ready', goLive);
      goLive();
      setInterval(goLive, 20000);
      document.addEventListener('visibilitychange', function () { if (document.hidden) { typing = false; sendLive(); } else goLive(); });
      window.addEventListener('pagehide', function () {
        typing = false;
        if (!live) return;
        sendLive(); ask({ type: 'closed' }).then(null, function () {});
        live = false;
      });
    }

    // ------------------------------------------------------------ backup codes
    // The code itself is made and read by backup.js. Saved places and typed coordinates stay out of it.
    var codec = U.backup && U.backup.makeCodec(U.backup.table), PRIVATE = /^(LOC_LAT|LOC_LON)$/;
    function backupCode() {
      var s = setup(), o = { active: s.active, shared: s.shared, presets: {} };
      ['1', '2', '3', '4'].forEach(function (n) {
        if (n !== '1' && !s.presets[n] && !snaps[n]) return;   // never used
        var v = presetValues(n), k;
        o.presets[n] = {};
        for (k in v) if (!PRIVATE.test(k)) o.presets[n][k] = v[k];
      });
      // A plugin reading's id only means something on this phone, so the code names the ones in use.
      o.plugins = {};
      Object.keys(o.presets).forEach(function (n) {
        Object.keys(o.presets[n]).forEach(function (k) {
          var p = /^(CR\d\d|MAP_ITEM\d)$/.test(k) && +o.presets[n][k] < 240 && plug[o.presets[n][k]];
          if (p) o.plugins[p.value] = p.group + ': ' + p.label;
        });
      });
      return codec.encode(o);
    }
    // One value from a code, made safe: from another version or phone it may not fit this page.
    function checked(k, v) {
      var c = conf[k], known;
      if (v === undefined || v === null) return c.defaultValue;
      if (c.type === 'toggle') return v === true || +v === 1;
      if (c.type === 'slider') return isFinite(parseFloat(v)) ? Math.min(c.max, Math.max(c.min, parseFloat(v))) : c.defaultValue;
      if (c.type !== 'select') return String(v).slice(0, 40);
      known = options(k).some(function (o) { return o.value === String(v); });
      return known ? String(v) : /^(CR\d\d|MAP_ITEM\d)$/.test(k) ? '0' : /^APP\d$/.test(k) ? '' : c.defaultValue;
    }
    function restore(text) {
      var from = codec.decode(text), next, now;
      if (!from) return false;
      // Plugin readings by name: the same one has another id here, or isn't installed and leaves its place empty.
      Object.keys(from.presets).forEach(function (n) {
        var v = from.presets[n];
        Object.keys(v).forEach(function (k) {
          if (!/^(CR\d\d|MAP_ITEM\d)$/.test(k) || +v[k] < PLUGIN || +v[k] >= 240) return;
          var name = from.plugins[v[k]], same = (U.plugins || []).filter(function (p) { return p.group + ': ' + p.label === name; })[0];
          v[k] = same ? same.value : '0';
        });
      });
      typing = false;
      // Hold all four presets first, so that undo brings each of them back.
      ['1', '2', '3', '4'].forEach(function (n) {
        if (n === V('PRESET_ACTIVE')) return;
        held[n] = presetValues(n);
        if (!base[n]) base[n] = held[n];
      });
      record();
      now = setup(); next = { active: String(from.active), presets: {}, shared: {} };
      Object.keys(now.shared).forEach(function (k) { next.shared[k] = checked(k, from.shared[k]); });
      ['1', '2', '3', '4'].forEach(function (n) {
        var v = from.presets[n], st = (U.starts || {})[n] || {}, o = next.presets[n] = {};
        Object.keys(now.presets[n]).forEach(function (k) {
          o[k] = PRIVATE.test(k) ? now.presets[n][k] : v ? checked(k, v[k]) : st[k] !== undefined ? st[k] : next.presets[1][k];
        });
      });
      apply(next, next.active);
      return true;
    }

    // ------------------------------------------------------------ page furniture
    // Clay's extra iPhone rules (button padding) are stronger than the ones here: leave them out.
    [document.documentElement, document.body].forEach(function (e) { e.className = e.className.replace(/platform-ios/, ''); });
    var css = document.createElement('style');
    css.textContent = 'html body{background:#0b0d10;padding:0 10px;overflow-x:hidden;font-size:15px;line-height:1.35}form.inputs{max-width:560px;margin:0 auto}' +
      // Clay's own buttons are at least 12rem wide, in capitals and with a margin. In the real Pebble app its style
      // sheet comes after this one, so these must win whatever the order (else the page is wider than the phone).
      'button[data-a]{min-width:0!important;max-width:100%;margin:0!important;text-transform:none!important;font-family:inherit!important;letter-spacing:normal!important;box-shadow:none}' +
      'button{font:inherit;color:inherit}' +
      '[data-a]{cursor:pointer;-webkit-tap-highlight-color:rgba(255,255,255,.15)}button:focus-visible,[tabindex]:focus-visible{outline:3px solid #ffeaa8;outline-offset:2px}' +
      '#main-form .hide,.ll-hide,.ll-off,.component-submit{display:none!important}' +
      '.ll-tabs button{min-height:36px;padding:3px;border:0;border-radius:6px;background:#2d343d;font-size:15px!important;line-height:1.2!important;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}' +
      '.ll-tabs button[aria-pressed=true],.seg button[aria-pressed=true],.pix button[aria-pressed=true]{background:#fff;color:#000}' +
      '.f{width:200px;height:228px;background:#000;-webkit-transform-origin:0 0;transform-origin:0 0;position:relative;overflow:hidden;text-align:left;font-size:15px;line-height:17px}' +
      '.f img,.strip img,.pix img,.sheet img{image-rendering:pixelated;display:block;max-width:none}' +
      '.tx{color:#fff;font-weight:normal;font-size:15px;line-height:15px;white-space:nowrap}' +
      '.hit{position:absolute}html:not(.ll-live) .ll-watch .v{display:none}' +
      // sections: one line each, with what is set now on the right
      '.section{background:#1a1e23!important;border-radius:7px!important;margin:0 0 4px!important;overflow:visible!important;box-shadow:none!important}.section .component{padding:0!important;margin:0!important}.section>.component:after{background:#343b44!important}' +
      '#main-form>.component-heading{padding:12px 12px 4px}#main-form>.component-heading h4{font-family:inherit;font-weight:normal;letter-spacing:normal;font-size:14px;line-height:1.3;text-transform:none;color:#b4bcc6;margin:0}' +
      '.section>.component-heading:first-child{background:none!important;border:0!important;height:auto!important}.ll-head{display:-webkit-flex;display:flex;-webkit-align-items:center;align-items:center;gap:10px;width:100%;min-height:44px;padding:6px 34px 6px 12px;border:0;background:none;text-align:left;position:relative;line-height:1.25;font-size:16px;border-radius:7px}' +
      '.ll-head small{-webkit-flex:1 1 0;flex:1 1 0;min-width:0;text-align:right;color:#b4bcc6;font-size:13px;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}.ll-head:after{content:"";position:absolute;right:14px;top:50%;margin-top:-6px;width:8px;height:8px;border:solid #ff4700;border-width:0 2px 2px 0;-webkit-transform:rotate(45deg);transform:rotate(45deg)}.ll-open .ll-head:after{margin-top:-2px;-webkit-transform:rotate(-135deg);transform:rotate(-135deg)}' +
      '.section:not(.ll-open)>*:not(:first-child){display:none!important}' +
      // Clay's own controls, closer together
      '.section .component label{padding:7px 12px;min-height:40px;font-size:15px;line-height:1.3}.section .component .description{padding:0 12px 8px;font-size:13px;line-height:1.35;color:#b4bcc6}.section .component-text{padding:8px 12px!important;font-size:13px;line-height:1.4;color:#b4bcc6}.section .component-text p{font-size:13px;line-height:1.4}' +
      '.section .component-input label{display:-webkit-flex;display:flex}.section .component-input .label{padding:0;-webkit-flex:1;flex:1}.section .component-input .input{margin:0 0 0 10px;width:55%;max-width:55%;min-width:0;height:auto}.section .component-input input{min-height:34px;padding:4px 8px}' +
      // this page's own controls
      '.w{padding:8px 12px;border-bottom:1px solid #343b44}.w h5{font-size:15px;font-weight:normal;margin:0 0 6px;text-transform:none;line-height:1.3}.w p{color:#b4bcc6;font-size:13px;line-height:1.35;margin:6px 0 0}.component .w{border:0}' +
      '.w.in{display:-webkit-flex;display:flex;-webkit-flex-wrap:wrap;flex-wrap:wrap;-webkit-align-items:center;align-items:center;-webkit-justify-content:space-between;justify-content:space-between;gap:6px 10px}.w.in h5{margin:0}' +
      '.w.in .pick{width:auto;-webkit-flex:0 1 auto;flex:0 1 auto}' +
      '.seg{display:-webkit-flex;display:flex;-webkit-flex-wrap:wrap;flex-wrap:wrap;gap:5px}.seg button,.plain{min-height:36px;padding:4px 10px;border:0;border-radius:6px;background:#2d343d;font-size:14px;line-height:1.2}' +
      '.seg.two{display:grid;grid-template-columns:1fr 1fr;width:100%}.num{display:-webkit-flex;display:flex;-webkit-align-items:center;align-items:center;gap:4px}.num b{font-weight:normal;min-width:62px;text-align:center;font-size:16px}.num .mv{height:36px}' +
      '.pix{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:6px}.pix.c3{grid-template-columns:repeat(3,minmax(0,1fr))}.pix.c4{grid-template-columns:repeat(4,minmax(0,1fr))}.pix button{display:-webkit-flex;display:flex;-webkit-flex-direction:column;flex-direction:column;-webkit-justify-content:flex-start;justify-content:flex-start;padding:4px 4px 6px;border:0;border-radius:6px;background:#2d343d;text-align:left;line-height:1.2;font-size:13px;overflow:hidden}' +
      '.pix .im:empty{display:none}.pix .im{display:block;width:100%;-webkit-flex:none;flex:none;background:#000;border-radius:3px;overflow:hidden;position:relative;margin-bottom:4px}.pix .im img{width:100%;height:auto;image-rendering:auto}' +
      '.mv{-webkit-flex:none;flex:none;width:42px;border:0;border-radius:6px;background:#2d343d;font-size:18px;padding:0}.mv[disabled]{opacity:.25}' +
      '.strip{display:block;width:200px;max-width:100%;overflow:hidden;background:#000;margin-top:3px;padding:1px 0;border-radius:2px}.strip>img{max-width:100%;height:auto}' +
      '.cross{display:grid;grid-template-columns:minmax(0,1fr) minmax(0,1.15fr) minmax(0,1fr);gap:4px}.cross button{border:0;border-radius:6px;background:#2d343d;min-height:52px;padding:4px;font-size:14px;line-height:1.2;overflow-wrap:break-word}.cross small{display:block;color:#b4bcc6;font-size:12px;margin-bottom:2px}.cross .mid{display:grid;gap:4px}.cross .mid button{min-height:46px}.cross .mid button+button{background:#fff;color:#000}.cross .mid button+button small{color:#444}.cross .mid button:first-child{background:#00468c}.cross .mid button:first-child small{color:#d5e6fa}' +
      '.nine{display:grid;grid-template-columns:repeat(3,minmax(0,1fr));gap:4px}.nine button{min-height:46px;border:0;border-radius:6px;background:#2d343d;padding:4px;font-size:14px;line-height:1.2;overflow:hidden}.pick{width:100%;min-height:38px;padding:5px 10px;border:0;border-radius:6px;background:#2d343d;text-align:left;font-size:14px;line-height:1.25}' +
      '.ll-bar{position:fixed;left:0;right:0;bottom:0;z-index:20;background:#0b0d10;border-top:1px solid #343b44;padding:6px 12px;padding-bottom:calc(6px + env(safe-area-inset-bottom,0px));display:-webkit-flex;display:flex;-webkit-align-items:center;align-items:center;gap:4px}.ll-bar span{-webkit-flex:1;flex:1;font-size:14px;line-height:1.25}' +
      'button.go{min-height:42px;padding:6px 22px;border:0;border-radius:6px;background:#ff4700;color:#000;font-size:17px}' +
      // the header that stays at the top: the watch, the presets, undo and the menu. Smaller on short screens, and it scrolls away when there's no room
      '.ll-watch{position:-webkit-sticky;position:sticky;top:0;z-index:15;background:#0b0d10;border-bottom:1px solid #343b44;margin:0 -10px;padding:8px 12px;display:-webkit-flex;display:flex;-webkit-justify-content:center;justify-content:center;gap:12px}' +
      '.ll-watch .v{width:136px;height:155px;overflow:hidden;border-radius:7px;box-shadow:0 0 0 2px #3b4450;-webkit-flex:none;flex:none}.ll-watch .f{-webkit-transform:scale(.68);transform:scale(.68)}' +
      '.ll-watch .t{-webkit-flex:1;flex:1;min-width:0;max-width:400px;display:-webkit-flex;display:flex;-webkit-flex-direction:column;flex-direction:column;gap:5px}.ll-state{font-size:13px;line-height:1.2;min-height:18px;color:#b4bcc6}.ll-state i{display:inline-block;width:8px;height:8px;border-radius:4px;background:#5fd38a;margin-right:6px}.ll-state i.wait{background:#ffcf9e}' +
      '.ll-tabs{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:5px}.ll-tools{display:grid;grid-template-columns:repeat(3,minmax(0,1fr));gap:5px;margin-top:auto}.ll-tools button{height:40px;padding:0;border:0;border-radius:6px;background:#2d343d;color:#fff}.ll-tools button:disabled{opacity:.4}.ll-tools svg{display:block;margin:0 auto}' +
      '@media(max-height:620px){.ll-watch{padding:6px 12px}.ll-watch .v{width:100px;height:114px}.ll-watch .f{-webkit-transform:scale(.5);transform:scale(.5)}.ll-tabs button{min-height:28px;font-size:14px!important}.ll-tools button{height:30px}.ll-watch .t,.ll-tabs,.ll-tools{gap:4px}.ll-state{min-height:16px}}@media(max-height:400px){.ll-watch{position:static}}' +
      // the list of what's on the face: a card for the map, the time and each row
      '.hd{display:-webkit-flex;display:flex;-webkit-align-items:center;align-items:center}.hd .c{-webkit-flex:1;flex:1;min-width:0}.card .ll-head{min-height:48px;padding:4px 0 4px 12px}.card .ll-head:after{display:none}.card .ll-head b{-webkit-flex:1 1 0;flex:1 1 0;min-width:0;font-weight:normal;font-size:16px;overflow:hidden;text-overflow:ellipsis}.card .ll-head b small{display:block;text-align:left;white-space:normal}' +
      '.pc{-webkit-flex:0 1 auto;flex:0 1 auto;max-width:56%;border-radius:3px;overflow:hidden;background:#000}.pc img{display:block;max-width:100%;height:auto;image-rendering:auto}.pc.strip{margin:0;width:170px}.hdl{-webkit-flex:none;flex:none;width:44px;height:46px;position:relative;touch-action:none;cursor:grab;-webkit-user-select:none;user-select:none}.hdl:before{content:"";position:absolute;left:13px;top:16px;width:18px;height:8px;box-sizing:border-box;border:solid #8a94a0;border-width:2px 0}.hdl:after{content:"";position:absolute;left:13px;top:28px;width:18px;border-top:2px solid #8a94a0}' +
      '.card.none{background:none!important;box-shadow:inset 0 0 0 1px #55606d!important}.card.none .ll-head{-webkit-justify-content:center;justify-content:center;color:#d5dbe2;padding-left:44px}.card.dim .ll-head b,.card.dim .pc{opacity:.5}.card .ll-head b small.why{color:#ffcf9e}' +
      '.lift{position:relative;z-index:5;background:#333d49!important;box-shadow:0 8px 20px #000,0 0 0 2px #ff4700!important}.sorting .sort{-webkit-transition:-webkit-transform .12s;transition:transform .12s}.sorting .lift{-webkit-transition:none;transition:none}.sorting{-webkit-user-select:none;user-select:none}' +
      '.acts{display:-webkit-flex;display:flex;gap:5px}.acts .plain{min-height:40px}.acts .plain:first-child{-webkit-flex:1;flex:1}.acts .mv{height:40px}.link{display:-webkit-flex;display:flex;-webkit-align-items:center;align-items:center;gap:10px;width:100%;min-height:40px;padding:5px 12px;border:0;border-bottom:1px solid #4c5866;background:none;text-align:left;font-size:15px;line-height:1.35!important}.link small{-webkit-flex:1;flex:1;min-width:0;text-align:right;color:#b4bcc6;font-size:13px;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}.link:after{content:"";-webkit-flex:none;flex:none;width:7px;height:7px;margin:0 4px;border:solid #ff4700;border-width:2px 2px 0 0;-webkit-transform:rotate(45deg);transform:rotate(45deg)}.link[aria-expanded=false]:after{margin-top:-5px;-webkit-transform:rotate(135deg);transform:rotate(135deg)}.link[aria-expanded=true]:after{margin-top:5px;-webkit-transform:rotate(-45deg);transform:rotate(-45deg)}.sub{background:#2a323c}.sub:not(.on){display:none!important}' +
      '.its{background:#1a1e23;border-radius:7px;margin-bottom:5px}.its:empty{display:none}.it{display:-webkit-flex;display:flex;-webkit-align-items:center;align-items:center;min-height:42px;border-radius:7px}.it .m{-webkit-flex:1;flex:1;min-width:0;display:-webkit-flex;display:flex;-webkit-align-items:center;align-items:center;gap:10px;min-height:42px;padding:3px 0 3px 8px;border:0;background:none;text-align:left;font-size:15px;line-height:1.2}.it .m span:last-child{min-width:0}.it .m small{display:block;color:#ffcf9e;font-size:13px}.it .del{-webkit-flex:none;flex:none;width:40px;height:42px;border:0;padding:0;background:none;color:#b4bcc6;font-size:21px}.it .hdl{height:42px;margin-top:-4px}.it .at{color:#b4bcc6;font-size:13px;padding:0 34px 0 6px;-webkit-flex:none;flex:none;margin-left:auto}.it .m .at{padding-right:12px}.ar:after{content:"";display:inline-block;width:7px;height:7px;margin:0 3px 3px 12px;border:solid #ff4700;border-width:0 2px 2px 0;-webkit-transform:rotate(45deg);transform:rotate(45deg)}.brief .description{display:none!important}' +
      '.ic{width:72px;height:19px;background:#000;border-radius:3px;-webkit-flex:none;flex:none;padding:2px 0 0 3px;box-sizing:border-box;overflow:hidden}.ic img{display:block;image-rendering:pixelated}.add{width:100%;min-height:40px;border:1px dashed #6b7786;border-radius:7px;background:none;color:#d5dbe2;font-size:15px;line-height:1.35!important}' +
      '.w.own p{margin:0 0 12px}.chips{display:grid;grid-template-columns:repeat(4,minmax(0,1fr));gap:8px}.chip{position:relative;min-width:0;background:#4a5665;border-radius:6px;touch-action:pan-y;-webkit-user-select:none;user-select:none}.chip .k{display:-webkit-flex;display:flex;-webkit-flex-direction:column;flex-direction:column;-webkit-align-items:center;align-items:center;-webkit-justify-content:center;justify-content:center;gap:3px;width:100%;min-height:56px;padding:9px 2px 4px;border:0;background:none;font-size:12px;line-height:1.15;overflow:hidden}.chip .k span{display:block;height:17px;max-width:100%;background:#000;border-radius:2px;padding:1px 2px 0;box-sizing:border-box;overflow:hidden}.chip .k img{display:block;image-rendering:auto}.chip .k small{max-width:100%;font-size:12px;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}.chip .x{position:absolute;right:-7px;top:-11px;width:26px;height:26px;padding:0;border:2px solid #333d49;border-radius:13px;background:#0b0d10;color:#fff;font-size:15px;line-height:20px}.chips .add{min-height:56px;font-size:22px;padding:0}' +
      '.toast{position:fixed;left:10px;right:10px;bottom:14px;bottom:calc(14px + env(safe-area-inset-bottom,0px));z-index:25;max-width:540px;margin:0 auto;display:none;-webkit-align-items:center;align-items:center;gap:10px;min-height:46px;padding:0 6px 0 14px;border-radius:8px;background:#fff;color:#000;font-size:15px;line-height:1.25}.toast.on{display:-webkit-flex;display:flex}.toast span{-webkit-flex:1;flex:1;padding:6px 0}.toast .plain{background:#0b0d10;color:#fff;padding:0 16px}.ll-bar:not(.ll-hide)~.toast{bottom:68px;bottom:calc(68px + env(safe-area-inset-bottom,0px))}' +
      // Clay makes the page exactly one screen high, so space at its end was lost and the Save bar covered the last button.
      'html,body{height:auto!important;min-height:0!important}' +
      '#main-form{padding-bottom:84px!important;padding-bottom:calc(84px + env(safe-area-inset-bottom,0px))!important}' +
      // the opened section is lighter than the closed ones, and so are the buttons and lines in it
      '.section.ll-open{background:#333d49!important;margin-bottom:10px!important}.section.ll-open>.component:after{background:#4c5866!important}.ll-open .w{border-color:#4c5866}' +
      ['.seg button', '.plain', '.pix button', '.mv', '.cross button', '.nine button', '.pick'].map(function (q) { return '.ll-open ' + q; }).join() + '{background:#4a5665}.ll-open .seg button[aria-pressed=true],.ll-open .pix button[aria-pressed=true]{background:#fff;color:#000}.section.ll-open .component input:not([type=checkbox]){background:#1a1e23!important}.section.ll-open .component input:not(:checked)~.graphic .slide:before{background:#1a1e23!important}' +
      '.sheet .ls.bk{padding:10px 12px calc(16px + env(safe-area-inset-bottom,0px))}.sheet .bk h5{font-size:15px;margin:0 0 6px}.sheet .bk p{color:#b4bcc6;font-size:13px;line-height:1.35;margin:6px 0 16px}.sheet .bk p.bad{color:#ffb199}.sheet .bk textarea{display:block;box-sizing:border-box;width:100%;margin:0 0 6px;padding:8px;border:1px solid #4c5866;border-radius:6px;background:#0b0d10;color:#fff;font:13px/1.35 monospace;word-break:break-all;resize:none}.sheet .bk .plain{width:100%;min-height:42px}' +
      '.reset{width:100%;min-height:42px;border:1px solid #ff4700!important;border-radius:6px;background:none;font-size:15px;line-height:1.35!important}.ll-end{margin:14px 0 0}.two{display:grid;grid-template-columns:1fr 1fr;gap:6px}' +
      '.shade{position:fixed;top:0;left:0;right:0;bottom:0;z-index:30;background:rgba(0,0,0,.65)}.sheet{position:absolute;left:0;right:0;bottom:0;max-height:86%;max-width:560px;margin:0 auto;display:-webkit-flex;display:flex;-webkit-flex-direction:column;flex-direction:column;background:#1a1e23;border-radius:12px 12px 0 0}.sheet header{display:-webkit-flex;display:flex;-webkit-align-items:center;align-items:center;padding:7px 12px;border-bottom:1px solid #343b44;font-size:16px}.sheet header span{-webkit-flex:1;flex:1}' +
      '.w.own p.full{margin:10px 0 0;color:#ffb199}.sheet .ic{width:86px}.sheet .o small{display:block;font-size:13px;opacity:.75}' +
      '.sheet h6{margin:10px 10px 2px;font-size:14px;font-weight:normal;line-height:1.3;color:#b4bcc6;text-transform:none;letter-spacing:normal}.sheet .rest{display:none}.sheet .rest.on{display:block}.sheet .o.fewer{color:#b4bcc6}' +
      '.sheet .ls{overflow-y:auto;-webkit-overflow-scrolling:touch;padding:4px 6px 16px}.sheet .o{display:-webkit-flex;display:flex;-webkit-align-items:center;align-items:center;gap:10px;width:100%;min-height:42px;padding:4px 10px;border:0;border-radius:6px;background:none;text-align:left;font-size:15px;line-height:1.25}.sheet .o.col{display:block}.sheet .o[aria-pressed=true]{background:#fff;color:#000}.sheet .vw{width:52px;height:59px;border-radius:4px;-webkit-flex:none;flex:none;background:#000;overflow:hidden}.sheet .vw img{width:100%;height:auto;image-rendering:auto}';
    document.body.appendChild(css);   // last in the page: the Pebble app moves Clay's style sheet, and later rules win

    function arrow(flip) { return '<svg viewBox="0 0 24 24" width="24" height="24" fill="none" stroke="currentColor" stroke-width="2.4" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path' + flip + ' d="M9 5 4 10l5 5M4 10h10a5 5 0 0 1 0 10h-3"/></svg>'; }
    var watch = el('ll-watch', '<div class="v"><div class="f"></div></div><div class="t"><div class="ll-state" role="status"></div><div class="ll-tabs" role="group" aria-label="Preset"></div><div class="ll-tools">' +
      '<button type="button" data-a="undo" aria-label="Undo">' + arrow('') + '</button><button type="button" data-a="redo" aria-label="Redo">' + arrow(' transform="matrix(-1 0 0 1 24 0)"') + '</button>' +
      '<button type="button" data-a="menu" aria-label="Backup and reset"><svg viewBox="0 0 24 24" width="24" height="24" fill="currentColor" aria-hidden="true"><circle cx="5" cy="12" r="2"/><circle cx="12" cy="12" r="2"/><circle cx="19" cy="12" r="2"/></svg></button></div></div>');
    form.parentNode.insertBefore(watch, form);
    var bar = el('ll-bar', '<span role="status"></span><button type="button" class="go" data-a="save">Save</button>');   // only when changes don't go to the watch by themselves
    var toastBox = el('toast', '<span role="status"></span><button type="button" class="plain" data-a="undo">Undo</button>'), toastTimer = 0;
    document.body.appendChild(bar); document.body.appendChild(toastBox);
    function toast(text, undoable) {
      toastBox.querySelector('span').textContent = text;
      toastBox.querySelector('button').className = undoable ? 'plain' : 'plain ll-hide';
      toastBox.className = 'toast on';
      clearTimeout(toastTimer); toastTimer = setTimeout(hideToast, 6000);
    }
    function hideToast() { toastBox.className = 'toast'; }
    // Some web views lay the page out wider than the screen. Then keep it, and the bars fixed to it, as wide as what shows.
    function fit() {
      var v = window.visualViewport, root = document.documentElement, w;
      root.style.width = fitCss.textContent = '';
      w = v ? Math.floor(v.width) : 0;
      if (!w || w >= root.clientWidth - 1) return;
      root.style.width = w + 'px';
      fitCss.textContent = '.ll-bar,.shade{right:auto!important;width:' + w + 'px}';
    }
    var fitCss = document.createElement('style');
    document.body.appendChild(fitCss);
    fit();
    window.addEventListener('orientationchange', function () { setTimeout(fit, 300); });

    // ------------------------------------------------------------ widgets
    function after(prev, w) { prev.parentNode.insertBefore(w, prev.nextSibling); return w; }
    function hideItem(k) { if (box[k]) box[k].className += ' ll-off'; }
    function widget(e, render) { widgets.push(function () { put(e, render()); }); return e; }
    // Turns a Clay select into buttons (or picture buttons), inside its own element so that hiding it hides both.
    function buttons(k, picture) {
      var e = box[k], lab = e.querySelector('label'), o = options(k), two = o.length === 4 && o.some(function (x) { return x.label.length > 14; }), w = el(picture ? 'w' : 'w in');
      lab.className += ' ll-off';
      e.insertBefore(w, lab);
      widget(w, function () {
        var v = V(k);
        return '<h5>' + esc(conf[k].label) + '</h5><div class="' + (picture ? 'pix' + (o.length > 6 || k === 'BIG_MAP' ? ' c4' : o.length % 3 ? '' : ' c3') : 'seg' + (two ? ' two' : '')) + '" role="group" aria-label="' + esc(conf[k].label) + '">' + options(k).map(function (o) {
          return '<button type="button" data-a="set" data-v="' + k + ':' + esc(o.value) + '" data-f="' + k + esc(o.value) + '" aria-pressed="' + (o.value === v) + '">' + (picture && box[k].offsetParent ? picture(o.value) : '') + esc(o.label) + '</button>';
        }).join('') + '</div>';
      });
    }
    function sheetButton(k) {   // a long list opens as a sheet with pictures
      var e = box[k], lab = e.querySelector('label'), w = el('w in');
      lab.className += ' ll-off'; e.insertBefore(w, lab);
      widget(w, function () { return '<h5>' + esc(conf[k].label) + '</h5>' + btn('pick', k, 'pick', esc(labelIn(k, V(k)) || 'Choose')); });
    }
    // A number with less and more buttons. Clay's slider moved when a finger only scrolled past it.
    function stepper(k) {
      var e = box[k], lab = e.querySelector('label'), w = el('w in'), c = conf[k];
      lab.className += ' ll-off'; e.insertBefore(w, lab);
      widget(w, function () {
        var v = parseFloat(V(k));
        return '<h5>' + esc(c.label) + '</h5><div class="num">' + btn('step', k + ':-1', 'mv', '&#8722;', c.label + ': less').replace('<button', v <= c.min ? '<button disabled' : '<button') + '<b role="status">' + v + '</b>' + btn('step', k + ':1', 'mv', '+', c.label + ': more').replace('<button', v >= c.max ? '<button disabled' : '<button') + '</div>';
      });
    }
    // Small pictures of a choice: the user's own settings with only that choice changed.
    function mapThumb(over) {
      var g = function (k) { return +(over[k] !== undefined ? over[k] : V(k)); }, big = g('BIG_MAP'), rob = g('MAP_PROJ');
      over.POS_MAP = '0';
      return '<span class="im">' + img(shot('draw_face', 0, over, 0, 0, 200, mapHeight(rob && big >= 2 ? big : big ? 1 : 0) - 1)) + '</span>';
    }
    function popThumb(over) {   // the lower left of the map with some pop-ups on it
      if (!popItems().length) { over.MAP_ITEM1 = '9'; over.MAP_ITEM2 = '6'; }
      var m = mapMode(), x = m % 3 ? 0 : m ? 46 : 34;
      over.POS_MAP = '0';
      return '<span class="im">' + img(shot('draw_face', 0, over, x, mapHeight(m) - 54, 100, 53)) + '</span>';
    }
    function rowThumb(r, over) { return '<span class="im">' + img(shot('draw_one_row', r, over, 0, 0, 200, 17)) + '</span>'; }
    var PICTURES = {
      BIG_MAP: function (v) { return mapThumb(+v >= 2 ? { BIG_MAP: v, MAP_PROJ: '1' } : { BIG_MAP: v }); },
      MAP_STYLE: function (v) { return mapThumb({ MAP_STYLE: v }); },
      NIGHT: function (v) { return mapThumb({ NIGHT: v }); },
      CLOUD_STYLE: function (v) { return mapThumb({ CLOUD_STYLE: v, CLOUDS: true }); },
      MAP_PROJ: function (v) { return mapThumb(v === '0' && N('BIG_MAP') >= 2 ? { MAP_PROJ: v, BIG_MAP: '1' } : { MAP_PROJ: v }); },
      POP_STYLE: function (v) { return popThumb({ POP_STYLE: v }); },
      POP_BOX: function (v) { return popThumb({ POP_BOX: v }); },
      BOX_COL: function (v) { return '<span class="im">' + img(shot('draw_face', 0, { BOX_COL: v, POS_TIME: '0', POS_MAP: '1' }, 0, 0, 200, 90)) + '</span>'; },
      BOX_INK: function (v) { return '<span class="im">' + img(shot('draw_face', 0, { BOX_INK: v, POS_TIME: '0', POS_MAP: '1' }, 0, 0, 200, 90)) + '</span>'; },
      ICON_STYLE: function (v) { return rowThumb(1, { ICON_STYLE: v }); },
      SUN_MID: function (v) { return rowThumb(1, { SUN_MID: v }); }
    };

    // ------------------------------------------------------------ what's on the face, as a list in screen order
    // Clay's items keep their own elements, which are moved here from the sections of config.js. An item that isn't
    // placed by name joins the group its section belongs to, so a new one always shows up somewhere.
    var ROW_KEYS = { 1: ['SUN_MID'], 3: ['TIDE_GRAPH', 'TIDE_HTS'], 8: ['STATUS_X'] };                       // settings of one kind of row
    var ROW_LINKS = { 1: ['units', 'Second time and units'], 2: ['units', 'Units and feels-like temperature'], 4: ['goals', 'Steps and sleep targets'] };
    var list = el('ll-list'), stash = el('ll-off'), cards = {}, subs = {}, subOf = {};
    function place(id, k) { secs[id].el.appendChild(box[k]); secOf[k] = id; }
    function heading(text) { return el('component component-heading', '<h4>' + text + '</h4>'); }
    function group(id, title, keys) {
      secs[id] = { el: el('section', '<div class="component component-heading"><h4>' + title + '</h4></div>'), conf: { items: [] } };
      keys.forEach(function (k) { if (box[k]) place(id, k); });
      return secs[id].el;
    }
    function card(id) {
      var c = cards[id] = el('section card sort', '<div class="hd"><div class="c"></div><span class="hdl" data-drag="1"></span></div>');
      c.setAttribute('data-card', id);
      secs[id] = { el: c, conf: { items: [] }, card: true };
      list.appendChild(c);
      return c;
    }
    // A group inside a card that opens on its own.
    function sub(id, title, summary, keys) {
      var e = el('sub');
      subs[id] = e;
      widget(secs.M.el.appendChild(el('')), function () { return '<button type="button" class="link" data-a="sub" data-v="' + id + '" data-f="sub" aria-expanded="' + (e.className === 'sub on') + '">' + title + '<small>' + esc(summary()) + '</small></button>'; });
      secs.M.el.appendChild(e);
      keys.forEach(function (k) { if (box[k]) { e.appendChild(box[k]); secOf[k] = 'M'; subOf[k] = id; } });
    }
    function link(to, title, summary) { return '<button type="button" class="link" data-a="go" data-v="' + to + '" data-f="go' + to + '">' + title + '<small>' + esc(summary || '') + '</small></button>'; }

    function rowOrder() { return stack().map(String); }
    // Puts the pieces of the face in a new order: 'M' map, 'T' time and the four rows by their old number.
    function setOrder(order) {
      var shows = {}, k = 0, open = openId;
      range(0, 3).forEach(function (i) { shows[i] = V('ROW' + (i + 1)); });
      order.forEach(function (x) {
        if (x === 'M' || x === 'T') return;
        if (x === openId) open = String(k);
        set('ROW' + (++k), shows[x]);
      });
      set('POS_MAP', String(order.indexOf('M'))); set('POS_TIME', String(order.indexOf('T')));
      if (open !== openId) markOpen(open);
      refresh();
    }
    function shownCards() { return rowOrder().filter(function (id) { return cards[id].className.indexOf('ll-hide') < 0; }); }
    function moveCard(id, to) {   // to: the place among the cards that show
      var order = rowOrder(), next = shownCards()[to], at;
      if (next === undefined || next === id) return;
      at = order.indexOf(next);
      order.splice(order.indexOf(id), 1); order.splice(at, 0, id);
      setOrder(order);
    }

    // The items of a custom row, edited where the row is.
    function ownItems(n) { return range(1, 4).map(function (j) { return N('CR' + n + j); }).filter(Boolean); }
    function setOwn(n, a) { range(1, 4).forEach(function (j) { S('CR' + n + j, a[j - 1] || 0); }); }
    var ITEM_SHORT = { 2: 'Time left', 4: 'Phone left', 8: 'Sleep', 9: 'Temperature', 13: 'Sunrise', 15: 'Next sun', 16: 'Daylight', 25: 'Next season', 28: 'Moonrise', 32: 'Fishing', 33: 'Active', 35: 'Calories', 36: 'Deep sleep', 37: 'Sitting', 41: 'Rain in', 47: 'Holiday', 48: 'Alarm' };
    function itemName(id) { var s = itemLabel(id); return ITEM_SHORT[id] || (/: /.test(s) ? s.replace(/^.*: (.)/, function (m, c) { return c.toUpperCase(); }) : s); }
    function ownEditor(n) {
      // The watch leaves out what doesn't fit: an item is out if the row looks the same without it.
      var a = ownItems(n), whole = shot('draw_one_row', 10 + n, null, 0, 0, 200, 17), out = a.filter(function (id, i) {
        var over = {}, less;
        range(1, 4).forEach(function (j) { over['CR' + n + j] = a.filter(function (x, y) { return y !== i; })[j - 1] || 0; });
        less = whole && a.length > 1 && shot('draw_one_row', 10 + n, over, 0, 0, 200, 17);
        return less && less.src === whole.src;
      });
      return '<div class="w own"><p>Items, left to right. Tap to change, drag to move.</p><div class="chips" data-list="own" data-n="' + n + '">' + a.map(function (id, i) {
        return '<span class="chip sort" data-drag="1">' + btn('own', n + ':' + i, 'k', '<span>' + itemPic(id) + '</span><small>' + esc(itemName(id)) + '</small>', itemLabel(id)) + btn('owndel', n + ':' + i, 'x', '&#215;', 'Remove ' + itemName(id)) + '</span>';
      }).join('') + (a.length < 4 ? btn('own', n + ':' + a.length, 'add', '+', 'Add an item') : '') + '</div>' + (out.length ? '<p class="full">No room in this row for ' + esc(out.map(itemLabel).join(' or ')) + '.</p>' : '') + '</div>';
    }

    function rowTitle(r) { return r > 10 && r < 15 ? 'My row' : rowName(r); }
    ['M', 'T', '0', '1', '2', '3'].forEach(function (id) {
      card(id);
      widget(cards[id].querySelector('.c'), function () {
        var rs = rowState()[id], v, pic, note = '', title;
        if (id === 'M') {
          v = popItems().length; title = 'Map';
          note = [['', 'big', 'huge', 'big Robinson'][mapMode()], short(labelIn('MAP_STYLE', V('MAP_STYLE'))).toLowerCase(), v ? v + (v === 1 ? ' pop-up' : ' pop-ups') : 'no pop-ups'].filter(Boolean).join(', ');
          note = '<small>' + esc(note.charAt(0).toUpperCase() + note.slice(1)) + '</small>';
          pic = '<span class="pc" style="width:112px">' + img(shot('draw_face', 0, { POS_MAP: '0' }, 0, 0, 200, mapHeight(mapMode()) - 1)) + '</span>';
        } else if (id === 'T') {
          title = 'Time and date';
          pic = '<span class="pc" style="width:84px">' + img(shot('draw_face', 0, { POS_TIME: '0', POS_MAP: '1' }, 0, 0, 200, 90)) + '</span>';
        } else {
          v = N('ROW' + (+id + 1));
          if (!v && !rs.auto) return btn('row', +id + 1, 'll-head', '+ Add a row');
          title = rowTitle(rs.r); pic = '<span class="pc strip">' + rowPic(rs.r) + '</span>';
          if (rs.note) note = '<small class="why">' + rs.note + '</small>';
        }
        return '<button type="button" class="ll-head" data-a="fold" data-v="' + id + '" data-f="h" aria-expanded="' + (openId === id) + '"><b>' + esc(title) + note + '</b>' + pic + '</button>';
      });
    });
    range(0, 3).forEach(function (i) {
      var id = String(i);
      widget(cards[id].appendChild(el('')), function () {
        if (openId !== id) return '';
        var rs = rowState()[i], v = N('ROW' + (i + 1)), show = shownCards(), at = show.indexOf(id), h = '', go = ROW_LINKS[rs.r];
        if (rs.auto) h += '<div class="w"><p style="margin:0 0 8px">With a big map, battery, Bluetooth and heart rate take the last row.</p>' + btn('set', 'BIG_STATUS:', 'plain', v ? 'Show ' + esc(rowTitle(v)) + ' instead' : 'Leave the row empty instead') + '</div>';
        else if (rs.r > 10 && rs.r < 15) h += ownEditor(rs.r - 10);
        if (go) h += link(go[0], go[1]);
        return h + '<div class="w acts">' + (rs.auto ? '' : btn('row', i + 1, 'plain', 'Show something else')) + btn('cardmove', id + ':' + (at - 1), 'mv', '&#8593;', 'Move up').replace('<button', at > 0 ? '<button' : '<button disabled') +
          btn('cardmove', id + ':' + (at + 1), 'mv', '&#8595;', 'Move down').replace('<button', at < show.length - 1 ? '<button' : '<button disabled') + (rs.auto ? '' : btn('rowdel', i + 1, 'plain', 'Remove')) + '</div>';
      });
    });
    function moveButtons(id) {
      return widget(el(''), function () {
        var show = shownCards(), at = show.indexOf(id);
        return '<div class="w in"><h5>Place on the face</h5><div class="acts">' + btn('cardmove', id + ':' + (at - 1), 'mv', '&#8593;', 'Move up').replace('<button', at > 0 ? '<button' : '<button disabled') + btn('cardmove', id + ':' + (at + 1), 'mv', '&#8595;', 'Move down').replace('<button', at < show.length - 1 ? '<button' : '<button disabled') + '</div></div>';
      });
    }
    // The cards in screen order; the settings of the open row's kind move into its card.
    function drawList() {
      var order = rowOrder(), rs = rowState(), now = [].map.call(list.children, function (c) { return c.getAttribute('data-card'); }), a = document.activeElement;
      range(0, 3).forEach(function (i) {
        var c = cards[i], blank = !N('ROW' + (i + 1)) && !rs[i].auto;
        c.className = 'section card sort' + (openId === String(i) && !blank ? ' ll-open' : '') + (blank ? ' none' : rs[i].off ? ' dim' : '') + (blank && rs[i].off ? ' ll-hide' : '');
      });
      if (now.join() !== order.join()) {
        order.forEach(function (id) { list.appendChild(cards[id]); });
        if (a && list.contains(a)) a.focus();
      }
      Object.keys(ROW_KEYS).forEach(function (kind) {
        var open = /^\d$/.test(openId) && rs[openId].r === +kind ? cards[openId] : null;
        ROW_KEYS[kind].forEach(function (k) {
          var to = open || stash;
          if (box[k].parentNode === to) return;
          if (open) to.insertBefore(box[k], to.lastChild); else to.appendChild(box[k]);
        });
      });
    }

    // Map card: what's beside the map, the pop-ups, then size and look
    widget(cards.M.appendChild(el('')), function () {
      if (openId !== 'M' || mapMode() % 3) return '';
      var y = [5, 26, 46];
      return '<div class="w" id="ll-beside"><h5>Beside the map</h5><div class="its" style="margin:0">' + [['TLA', 'Top'], ['TLB', 'Middle'], ['', 'Bottom']].map(function (x, i) {
        var pic = '<span class="ic" style="width:40px;padding:0">' + img(shot('draw_face', 0, { POS_MAP: '0' }, 0, y[i], 36, 19), true) + '</span>';
        return '<div class="it">' + (x[0] ? btn('pick', x[0], 'm', pic + '<span>' + esc(labelIn(x[0], V(x[0]))) + '</span><span class="at ar">' + x[1] + '</span>') : '<span class="m">' + pic + '<span>Heart rate, always</span></span><span class="at">' + x[1] + '</span>') + '</div>';
      }).join('') + '</div></div>';
    });
    cards.M.appendChild(box.BIG_STATUS); secOf.BIG_STATUS = 'M';
    widget(cards.M.appendChild(el('')), function () {
      if (openId !== 'M') return '';
      var a = popItems(), ordered = N('POP_ORDER') < 4;
      var p = shot('draw_face', 0, null, 0, 0, 200, 228), room = p && p.pops.map(function (q) { return q[0]; });
      return '<div class="w" id="ll-pops"><h5>Pop-ups on the map</h5><div class="its" data-list="pops">' + a.map(function (id, i) {
        return '<div class="it sort">' + btn('pop', i, 'm', '<span class="ic">' + itemPic(id) + '</span><span>' + esc(itemLabel(id)) + (room && room.indexOf(id) < 0 ? '<small>No room on this map</small>' : '') + '</span>') +
          btn('popdel', i, 'del', '&#215;', 'Remove ' + itemLabel(id)) + (ordered && a.length > 1 ? '<span class="hdl" data-drag="1"></span>' : '') + '</div>';
      }).join('') + '</div>' + (a.length < 8 ? btn('pop', a.length, 'add', '+ Add a pop-up') : '') + '</div>' +
        (a.length > 1 ? '<div class="w in"><h5>Arrange</h5><div class="seg" role="group" aria-label="Arrange">' + [['4', 'Automatic', !ordered], ['0', 'My order', ordered]].map(function (x) {
          return '<button type="button" data-a="arrange" data-v="' + x[0] + '" data-f="arr' + x[0] + '" aria-pressed="' + x[2] + '">' + x[1] + '</button>';
        }).join('') + '</div></div><div class="w in"><h5>Fill the map</h5>' + btn('fill', '', 'pick', esc(labelIn('POP_ORDER', V('POP_ORDER')).replace(/^Smart/, 'Up the left, along the bottom, up the right'))) + '</div>' : '');
    });
    ['BIG_MAP', 'MAP_PROJ'].forEach(function (k) { place('M', k); });
    sub('mapcol', 'Colours, night, snow, clouds', function () { return short(labelIn('MAP_STYLE', V('MAP_STYLE'))); }, ['MAP_STYLE', 'NIGHT', 'CLOUDS', 'CLOUD_STYLE', 'SNOW', 'SEASONS', 'RELIEF', 'CROSS', 'TWILIGHT_LINE', 'MAP_BORDER', 'MAP_ROUND']);
    sub('poplook', 'Pop-up look', function () { return N('POP_STYLE') ? (V('POP_STYLE') === '1' ? 'White, outlined' : 'Black, outlined') : 'Black box'; }, ['POP_STYLE', 'POP_BOX', 'POP_CORNER']);
    cards.M.appendChild(moveButtons('M'));
    function setPops(a) { range(1, 8).forEach(function (i) { S('MAP_ITEM' + i, a[i - 1] || 0); }); }

    // Time card
    ['DATE_L', 'DATE_R'].forEach(function (k) { place('T', k); });
    widget(cards.T.appendChild(el('')), function () { return link('colours:BOX_COL', 'Time box colours', short(labelIn('BOX_COL', V('BOX_COL')))) + link('units:CLOCK24', '12 or 24-hour time', V('CLOCK24') ? '24-hour' : '12-hour'); });
    cards.T.appendChild(moveButtons('T'));

    // The groups under the list, in place of config.js's sections for the face
    var heads = form.querySelectorAll('.component-heading'), first = secs.layout.el;
    [].forEach.call(heads, function (h) {
      if (h.parentNode !== form) return;
      h.querySelector('h4').textContent = { 'On the face': 'On the face, top to bottom', 'Full-screen views and how to open them': 'Views and controls' }[h.textContent.trim()] || h.textContent.trim();
      if (h.textContent.trim() === 'Last Light') h.className += ' ll-off';
    });
    form.insertBefore(list, first); form.insertBefore(stash, first);
    form.insertBefore(heading('Whole face'), first);
    form.insertBefore(group('colours', 'Colours and icons', ['BOX_COL', 'BOX_INK', 'BOX_SUN', 'FACE_COL', 'FACE_INK', 'ICON_STYLE', 'GREY_LBL']), first);
    form.insertBefore(group('units', 'Units and formats', ['CLOCK24', 'UNITS', 'FEELS', 'TEMP_UNIT', 'WIND_UNIT', 'PRESS_UNIT', 'DAY_FMT', 'SECOND_TZ']), first);
    form.insertBefore(group('goals', 'Targets, countdown, holidays', ['STEP_GOAL', 'SLEEP_GOAL', 'HEALTH_CHART', 'CD_DATE', 'CD_NAME', 'HOL_MODE', 'HOL_PLACE']), first);
    [].concat(ROW_KEYS[1], ROW_KEYS[3], ROW_KEYS[8]).forEach(function (k) { stash.appendChild(box[k]); secOf[k] = 'rows'; });
    ['POS_MAP', 'POS_TIME', 'ROW1', 'ROW2', 'ROW3', 'ROW4', 'TLA', 'TLB', 'POP_ORDER', 'PRESET_ACTIVE', 'PRESET_SNAPS', 'RESET', 'PAGE_MINI'].forEach(hideItem);
    range(1, 8).forEach(function (i) { hideItem('MAP_ITEM' + i); secOf['MAP_ITEM' + i] = 'M'; });
    range(1, 4).forEach(function (n) { secOf['ROW' + n] = 'rows'; range(1, 4).forEach(function (j) { hideItem('CR' + n + j); secOf['CR' + n + j] = 'rows'; }); });
    secOf.TLA = secOf.TLB = secOf.POP_ORDER = 'M'; secOf.POS_MAP = secOf.POS_TIME = 'rows';
    [['layout', 'colours'], ['custom', 'colours'], ['map', 'mapcol'], ['pops', 'poplook'], ['time', 'units'], ['health', 'goals']].forEach(function (x) {
      secs[x[0]].conf.items.forEach(function (it) {   // anything new, not placed above
        var k = it.messageKey, to = subs[x[1]];
        if (!k || !secs[x[0]].el.contains(box[k]) || box[k].className.indexOf('ll-off') >= 0) return;
        if (to) { to.appendChild(box[k]); secOf[k] = 'M'; subOf[k] = x[1]; } else place(x[1], k);
      });
      secs[x[0]].el.className += ' ll-off';
      delete secs[x[0]];
    });
    secs.rows = { title: 'Rows' };

    // World clocks: a row of your own can be edited there too
    ['WROW2', 'WROW3'].forEach(function (k) { widget(after(box[k], el('')), function () { var r = N(k); return r > 10 && r < 15 ? ownEditor(r - 10) : ''; }); });

    // Swipes and taps: laid out like the watch
    widget(after(secs.swipes.el.firstElementChild, el('w')), function () {
      function c(k, name) { return btn('pick', k, '', '<small>' + name + '</small>' + esc(short(labelIn(k, V(k))))); }
      return '<h5>Tap or swipe</h5><div class="cross"><span></span>' + c('G_DOWN', '&#8595; Swipe down') + '<span></span>' + c('G_RIGHT', '&#8594; Swipe right') + '<div class="mid">' + c('G_TAPMAP', 'Tap the map') + c('G_TAPTIME', 'Tap the time') + '</div>' + c('G_LEFT', '&#8592; Swipe left') + '<span></span>' + c('G_UP', '&#8593; Swipe up') + '<span></span></div><p>Swipe anywhere on the screen.</p>';
    });
    ['G_TAPMAP', 'G_TAPTIME', 'G_UP', 'G_DOWN', 'G_LEFT', 'G_RIGHT'].forEach(hideItem);

    // App grid: nine spaces
    widget(after(box.APP9, el('w')), function () {
      return '<div class="nine">' + range(1, 9).map(function (i) { return btn('pick', 'APP' + i, '', V('APP' + i) ? esc(labelIn('APP' + i, V('APP' + i))) : '+', 'App ' + i); }).join('') + '</div>';
    });
    range(1, 9).forEach(function (i) { hideItem('APP' + i); });

    form.appendChild(el('ll-end', '<button type="button" class="reset" data-a="menu" data-v="reset">Reset to defaults</button>'));

    // Every other select: buttons when there are few short choices, a sheet for longer ones (with pictures for views and pieces)
    Object.keys(conf).forEach(function (k) {
      var c = conf[k];
      if (c.type === 'slider') stepper(k);
      if (c.type !== 'select' || box[k].className.indexOf('ll-off') >= 0) return;
      var letters = c.options.map(function (o) { return o.label; }).join('').length;
      if (PICTURES[k]) buttons(k, PICTURES[k]);
      else if (/^(FLICK1|APP_START|DATE_[LR]|STATUS_X|WROW\d)$/.test(k) || (!/^(R\d_|WORLD)/.test(k) && c.options.length <= 6 && letters > 55)) sheetButton(k);
      else if (!/^(R\d_|WORLD)/.test(k) && c.options.length <= 6) buttons(k);
    });

    // ------------------------------------------------------------ settings that only matter with another one
    var used = function (r) { var s = rowState(), i; for (i = 0; i < 4; i++) if (!s[i].off && s[i].r === r) return true; return false; };
    var SHOW = {
      BIG_STATUS: function () { return mapMode() > 0; },
      TLA: function () { return mapMode() % 3 === 0; }, TLB: function () { return mapMode() % 3 === 0; },
      SUN_MID: function () { return used(1); }, STATUS_X: function () { return used(8); }, TIDE_GRAPH: function () { return used(3); },
      CLOUD_STYLE: function () { return V('CLOUDS'); }, POP_BOX: function () { return !N('POP_STYLE'); }, MAP_BORDER: function () { return !N('MAP_PROJ'); },
      LOC_LAT: function () { return N('LOC_MODE'); }, LOC_LON: function () { return N('LOC_MODE'); },
      SAVE_WORK: function () { return V('SCHED_ON'); }, SAVE_HOME: function () { return V('SCHED_ON'); },
      APP_START: function () { return U.isApp; }, APP_QUIT: function () { return U.isApp; }, HOUR_BUZZ: function () { return !U.isApp; }, MOVE_BUZZ: function () { return !U.isApp; },   // the face chimes and buzzes, so the app doesn't as well
      CHIME_TUNE: function () { return !U.isApp; }, CHIME_VOL: function () { return !U.isApp && N('CHIME_TUNE'); }, TIDE_HTS: function () { return used(3); }
    };
    range(1, 4).forEach(function (r) {
      function shown() { return V('SCHED_ON') && (r === 1 || N('R' + (r - 1) + '_WHEN') || N('R' + r + '_WHEN')); }
      SHOW['R' + r + '_WHEN'] = shown;
      SHOW['R' + r + '_PRESET'] = function () { return shown() && N('R' + r + '_WHEN'); };
      SHOW['R' + r + '_FROM'] = SHOW['R' + r + '_TO'] = function () { return shown() && N('R' + r + '_WHEN') >= 1 && N('R' + r + '_WHEN') <= 3; };
    });

    // ------------------------------------------------------------ section headings
    var SUM = {
      colours: function () { return [short(labelIn('BOX_COL', V('BOX_COL'))) + ' box', N('ICON_STYLE') ? 'flat icons' : '3D icons'].join(', '); },
      units: function () { return [V('CLOCK24') ? '24-hour' : '12-hour', N('UNITS') ? 'US units' : 'metric'].join(', '); },
      goals: function () { return V('STEP_GOAL') + ' steps, ' + V('SLEEP_GOAL') + ' hours'; },
      flick: function () { return short(labelIn('FLICK1', V('FLICK1'))); },
      swipes: function () { return ['G_UP', 'G_DOWN', 'G_LEFT', 'G_RIGHT'].map(function (k) { return short(labelIn(k, V(k))); }).join(', '); },
      world: function () { return range(1, 6).map(function (i) { return V('WORLD' + i); }).filter(Boolean).map(function (c, i) { return short(labelIn('WORLD1', c)).split(',')[0]; }).join(', '); },
      grid: function () { var c = range(1, 9).filter(function (i) { return V('APP' + i); }).length; return c ? c + ' of 9 chosen' : 'Your first nine apps'; },
      presets: function () { return V('SCHED_ON') ? 'Switching on a schedule' : 'Schedule off'; },
      location: function () { return labelIn('LOC_MODE', V('LOC_MODE')); },
      vibes: function () { return [V('VIBE_BT') ? 'Phone connection' : '', !U.isApp && (N('HOUR_BUZZ') || N('CHIME_TUNE')) ? 'chime' : '', !U.isApp && N('MOVE_BUZZ') ? 'time to move' : ''].filter(Boolean).join(', ') || 'Off'; }
    };
    secs.M.title = 'Map'; secs.T.title = 'Time and date';
    Object.keys(secs).forEach(function (id) {
      if (secs[id].card || !secs[id].el) return;
      var h = secs[id].el.firstElementChild, title = h.textContent.trim();
      secs[id].title = title;
      widget(h, function () {
        return '<button type="button" class="ll-head" data-a="fold" data-v="' + id + '" data-f="h" aria-expanded="' + (openId === id) + '">' + esc(title) + (SUM[id] ? '<small>' + esc(SUM[id]()) + '</small>' : '') + '</button>';
      });
    });
    function markOpen(id) {
      if (openId) secs[openId].el.className = secs[openId].el.className.replace(' ll-open', '');
      openId = id;
      if (id) secs[id].el.className += ' ll-open';
    }
    function openSection(id, key) {   // key: a setting, or the id of a part of the page, to bring into view
      markOpen(id);
      if (subOf[key]) subs[subOf[key]].className = 'sub on';
      draw();
      if (!id) return;
      var t = key && (box[key] && box[key].offsetHeight ? box[key] : document.getElementById(key)) || secs[id].el, at = t.getBoundingClientRect();
      var above = getComputedStyle(watch).position === 'static' ? 0 : watch.offsetHeight, below = window.innerHeight - (live ? 0 : bar.offsetHeight);
      if (at.top < above || at.bottom > below) window.scrollTo(0, at.top + window.pageYOffset - above - 3);   // only as far as needed: the list shouldn't jump under the finger
    }

    // ------------------------------------------------------------ the sheet
    var shade = null, onPick = null, back = null;
    // Items by kind, the most used first; the rest of a kind opens with "more". Anything new goes in the last group.
    var ITEM_GROUPS = [
      ['Weather', [9, 12, 11, 10, 41, 43, 44, 42, 45]],
      ['Sun, moon and tides', [15, 18, 16, 13, 14, 19, 20, 38, 27, 28, 29, 30, 31, 22, 23, 24, 25, 26, 32, 39, 40]],
      ['Health', [7, 6, 8, 34, 33, 35, 36, 37]],
      ['Battery and phone', [1, 2, 3, 4, 5]],
      ['Time, dates and place', [17, 46, 47, 48, 21]]];
    function plugNote(p) {
      var s = p.state === 'denied' ? 'Allow it in the Pebble app under Plugins' : p.state === 'gone' ? 'Not available on this phone now' : '';
      return s ? '<small>' + s + '</small>' : '';
    }
    function itemList(k, cur) {
      var opts = options(k), dates = /^DATE_/.test(k), left = {}, groups = [], h = '';
      opts.forEach(function (o) { left[o.value] = o; });
      if (dates) groups.push(['Date', opts.filter(function (o) { return +o.value < 100; })]);
      else delete left['0'];   // taking an item away is what its cross is for
      // Each plugin gets a heading of its own, after ours. One that's gone is only listed while it's still picked.
      var others = [];
      (U.plugins || []).forEach(function (p) {
        var o = left[p.value], g;
        if (!o) return;
        delete left[p.value];
        if (p.state === 'gone' && p.value !== String(cur)) return;
        g = others.filter(function (x) { return x[0] === p.group; })[0];
        if (!g) others.push(g = [p.group, []]);
        g[1].push(o);
      });
      ITEM_GROUPS.forEach(function (g) { groups.push([g[0], g[1].map(function (i) { return left[dates ? 100 + i : i]; }).filter(Boolean)]); });
      groups.forEach(function (g) { g[1].forEach(function (o) { delete left[o.value]; }); });
      groups[groups.length - 1][1] = groups[groups.length - 1][1].concat(opts.filter(function (o) { return left[o.value]; }));
      groups = groups.concat(others);
      groups.forEach(function (g, i) {
        if (!g[1].length) return;
        var few = g[0] === 'Date' || g[1].length < 5 ? g[1].length : 3;
        if (g[1].slice(few).some(function (o) { return o.value === String(cur); })) few = g[1].length;
        function one(o) {
          var id = dates ? +o.value - 100 : +o.value;
          return '<button type="button" class="o" data-a="choose" data-v="' + esc(o.value) + '" aria-pressed="' + (o.value === String(cur)) + '">' + (id >= 0 && (id || !dates) ? '<span class="ic">' + itemPic(id) + '</span>' : '') + '<span>' + esc(o.label) + (plug[o.value] ? plugNote(plug[o.value]) : '') + '</span></button>';
        }
        h += '<h6>' + esc(g[0]) + (g[1][0].value >= 240 ? ': pick them in the Pebble app, under Plugins' : '') + '</h6>' + g[1].slice(0, few).map(one).join('');
        if (few < g[1].length) h += btn('rest', i, 'o fewer', '<span class="ar">' + (g[1].length - few) + ' more</span>') + '<div class="rest" data-g="' + i + '">' + g[1].slice(few).map(one).join('') + '</div>';
      });
      return h;
    }
    // The rows to choose from. Your own rows live in four numbered slots, but nobody needs to know: offer the ones
    // with something of yours in them, and one that's free.
    function rowList(k, cur) {
      var using = {}, own = [], free = 0;
      ['ROW1', 'ROW2', 'ROW3', 'ROW4', 'WROW2', 'WROW3'].forEach(function (q) { if (q !== k) using[V(q)] = using[V(q)] || (q.charAt(0) === 'W' ? 'also on the world clocks' : 'also on the face'); });
      range(11, 14).forEach(function (v) {
        var edited = range(1, 4).some(function (j) { var q = 'CR' + (v - 10) + j; return String(V(q)) !== String(conf[q].defaultValue); });
        if (String(v) === String(cur) || edited || using[v]) own.push(v); else if (!free) free = v;
      });
      if (free) own.push(free);
      function one(value, label) {
        return '<button type="button" class="o col" data-a="choose" data-v="' + esc(value) + '" aria-pressed="' + (String(value) === String(cur)) + '">' + esc(label) + (+value > 0 && +value < 15 ? '<span class="strip">' + rowPic(value) + '</span>' : '') + '</button>';
      }
      return options(k).filter(function (o) { return (+o.value < 11 || +o.value > 14) && (o.value !== '0' || k.charAt(0) === 'W'); }).map(function (o) { return one(o.value, o.label); }).join('') +
        '<h6>Your own row, made of up to four items</h6>' + own.map(function (v) { return one(v, v === free ? 'New row' : 'My row' + (using[v] ? ', ' + using[v] : '')); }).join('');
    }
    var VIEW = { 3: 'vworld-clocks', 8: 'vcalendar', 4: 'vsun-moon', 6: 'vhealth', 7: 'vtides', 2: 'vcompass', 10: 'vcompass-full', 5: 'vweather', 12: 'vsky', 16: 'vskymap', 14: 'vstopwatch', 15: 'vtimer', 9: 'vgrid', 1: 'vweeks' };
    function openSheet(title, k, cur, cb, only) {
      var views = /^(G_|FLICK|APP_START)/.test(k), h;
      back = document.activeElement; onPick = cb;
      if (/^W?ROW/.test(k)) h = rowList(k, cur);
      else if (/^(CR|MAP_ITEM|DATE_)/.test(k)) h = itemList(k, cur);
      else h = options(k).filter(function (o) { return only ? only(o) : U.isApp || !views || !/app only/.test(o.label) || o.value === String(cur); }).map(function (o) {   // the face can't open the app's own screens
        var p = views ? '<span class="vw"' + (VIEW[o.value] ? '' : ' style="background:none"') + '>' + (VIEW[o.value] && P[VIEW[o.value]] ? '<img alt="" src="data:image/png;base64,' + P[VIEW[o.value]] + '">' : '') + '</span>' : '';
        return '<button type="button" class="o" data-a="choose" data-v="' + esc(o.value) + '" aria-pressed="' + (o.value === String(cur)) + '">' + p + '<span>' + esc(U.isApp ? o.label.replace(' (Last Light app only)', '') : o.label) + '</span></button>';
      }).join('');
      showSheet(title, '<div class="ls">' + h + '</div>', 'Cancel');
      var sel = shade.querySelector('[aria-pressed=true]') || shade.querySelector('button');
      sel.focus(); if (sel.scrollIntoView && sel !== shade.querySelector('button')) sel.scrollIntoView({ block: 'center' });
    }
    function showSheet(title, html, leave) {
      hideToast();
      shade = el('shade', '<div class="sheet" role="dialog" aria-modal="true" aria-label="' + esc(title) + '"><header><span>' + esc(title) + '</span>' + btn('close', '', 'plain', leave) + '</header>' + html + '</div>');
      document.body.appendChild(shade);
    }
    var sure = false;   // "Everything" was pressed once
    function resetButtons() {
      return btn('reset', 'preset', 'reset', 'Only ' + esc(presetName(V('PRESET_ACTIVE')))) + btn('reset', 'all', 'reset', sure ? 'Press again to reset' : 'Everything');
    }
    function openMenu(part) {
      back = document.activeElement; sure = false;
      showSheet('Backup and reset', '<div class="ls bk">' + (codec ? '<h5>Backup code</h5><p style="margin:0 0 6px">All four presets, their names, the schedule and the countdown. Saved places and typed coordinates are left out.</p><textarea readonly rows="4" aria-label="Your backup code">' + esc(backupCode()) + '</textarea>' + btn('copycode', '', 'plain', 'Copy code') +
        '<h5 style="margin-top:18px">Restore from a code</h5><textarea rows="3" placeholder="Paste a code that starts with LL1-" aria-label="Paste a backup code"></textarea>' + btn('restore', '', 'plain', 'Restore') + '<p role="status">Replaces everything on this page. Undo puts it back.</p>' : '') +
        '<h5>Reset to defaults</h5><div class="two">' + resetButtons() + '</div><p style="margin-bottom:0">Undo puts one preset back. Everything means all four presets, their names and the schedule. It closes this page and can\'t be undone, so copy a backup code first if you may want it back.</p></div>', 'Close');
      if (part) shade.querySelector('.ls').scrollTop = 9999;
      shade.querySelector('button').focus();
    }
    function closeSheet() { if (!shade) return; document.body.removeChild(shade); shade = null; if (back && document.contains(back)) back.focus(); }

    var ACT = {
      preset: usePreset,
      go: function (v) {
        var a = v.split(':');
        if (cards[a[0]] && cards[a[0]].className.indexOf(' none') > 0) ACT.row(+a[0] + 1); else openSection(a[0], a[1]);
      },
      fold: function (id) { openSection(openId === id ? '' : id); },
      sub: function (id) { subs[id].className = subs[id].className === 'sub' ? 'sub on' : 'sub'; draw(); },
      set: function (v) {
        var i = v.indexOf(':'), k = v.slice(0, i), x = v.slice(i + 1);
        S(k, conf[k].type === 'toggle' ? !!x : x);
        if (k === 'BIG_MAP' && +x >= 2) S('MAP_PROJ', '1');                      // the true-shape sizes are Robinson only
        if (k === 'MAP_PROJ' && x === '0' && N('BIG_MAP') >= 2) S('BIG_MAP', '1');
      },
      row: function (n) { openSheet('Row on the face', 'ROW' + n, V('ROW' + n), function (v) { S('ROW' + n, v); openSection(String(n - 1)); }); },
      rowdel: function (n) { var was = rowTitle(N('ROW' + n)); openSection(''); S('ROW' + n, 0); toast(was + (was === 'My row' ? ' removed' : ' row removed'), true); },
      cardmove: function (v) { var a = v.split(':'); moveCard(a[0], +a[1]); },
      own: function (v) { var a = v.split(':'), items = ownItems(a[0]); openSheet(items[a[1]] ? 'Change an item' : 'Add an item', 'CR11', items[a[1]] || '', function (x) { items[a[1]] = +x; setOwn(a[0], items); }); },
      owndel: function (v) { var a = v.split(':'), items = ownItems(a[0]), was = items.splice(a[1], 1)[0]; setOwn(a[0], items); toast(itemName(was) + ' removed', true); },
      step: function (v) {
        var a = v.split(':'), c = conf[a[0]], x = Math.round(parseFloat(V(a[0])) / c.step + +a[1]) * c.step;
        S(a[0], Math.min(c.max, Math.max(c.min, x)));
      },
      pick: function (k) { openSheet(conf[k].label, k, V(k), function (v) { S(k, v); }); },
      pop: function (i) { var a = popItems(); openSheet('Map pop-up', 'MAP_ITEM1', a[i] || '', function (v) { a[i] = +v; setPops(a.filter(Boolean)); }); },
      popdel: function (i) { var a = popItems(), was = a.splice(i, 1)[0]; setPops(a); toast(itemLabel(was) + ' removed', true); },
      arrange: function (v) { if ((N('POP_ORDER') < 4) !== (+v < 4)) S('POP_ORDER', v); },
      fill: function () { var mine = N('POP_ORDER') < 4; openSheet('Fill the map', 'POP_ORDER', V('POP_ORDER'), function (v) { S('POP_ORDER', v); }, function (o) { return (+o.value < 4) === mine; }); },
      rest: function (i) { shade.querySelector('.rest[data-g="' + i + '"]').className = 'rest on'; shade.querySelector('.fewer[data-v="' + i + '"]').className = 'll-hide'; },
      close: closeSheet,
      choose: function (v) { var f = onPick; closeSheet(); f(v); },
      reset: function (v) {
        if (v === 'all') {
          if (sure) { S('RESET', true); submit(); return; }
          sure = true; shade.querySelector('.two').innerHTML = resetButtons();
          shade.querySelector('[data-v=all]').focus();
          return;
        }
        var st = (U.starts || {})[V('PRESET_ACTIVE')] || {};
        Object.keys(collect()).forEach(function (k) { set(k, st[k] !== undefined ? st[k] : conf[k].defaultValue); });
        closeSheet(); refresh();
        toast(presetName(V('PRESET_ACTIVE')) + ' is back to its defaults', true);
      },
      undo: function () { hideToast(); travel(-1); },
      redo: function () { hideToast(); travel(1); },
      menu: openMenu,
      copycode: function () {
        var t = shade.querySelector('textarea'), b = shade.querySelector('[data-a=copycode]'), done = false;
        t.focus(); t.select(); t.setSelectionRange(0, t.value.length);
        try { done = document.execCommand('copy'); } catch (e) {}   // the clipboard API needs a secure page, and this one isn't
        b.textContent = done ? 'Copied' : 'Hold the code above and choose Copy';
      },
      restore: function () {
        var t = shade.querySelectorAll('textarea')[1], p = shade.querySelector('[role=status]');
        if (restore(t.value)) { closeSheet(); toast('Restored', true); return; }
        p.className = 'bad';
        p.textContent = t.value.trim() ? 'That isn\'t a complete code, so nothing was changed. Copy all of it, from LL1- to the end.' : 'Paste a code first.';
      },
      save: submit
    };
    function submit() { live = false; keep(); form.querySelector('button[type=submit]').click(); }
    document.addEventListener('click', function (e) {
      if (Date.now() - dropped < 80) return;   // the end of a drag, not a tap
      if (e.target === shade) { closeSheet(); return; }
      var t = e.target;
      while (t && t.getAttribute && !t.getAttribute('data-a')) t = t.parentNode;
      if (t && t.getAttribute && !t.disabled) { e.preventDefault(); ACT[t.getAttribute('data-a')](t.getAttribute('data-v')); }
    });
    document.addEventListener('keydown', function (e) { if (e.key === 'Escape') closeSheet(); });

    // ------------------------------------------------------------ drawing
    var timer = 0;
    base0 = shared();
    function refresh() { clearTimeout(timer); timer = setTimeout(draw, 0); }
    function draw() {
      if (drag) return;   // drawn when it's dropped
      var cur = V('PRESET_ACTIVE'), f = face(), n = differs(shared(), base0).length;
      changedPresets().forEach(function (k) { n += differs(presetValues(k), base[k]).length; });
      put(watch.querySelector('.f'), f);
      var tabs = [1, 2, 3, 4].map(function (i) { return btn('preset', i, '', esc(presetName(i))).replace('<button', '<button aria-pressed="' + (String(i) === cur) + '"'); }).join('');
      put(watch.querySelector('.ll-tabs'), tabs);
      put(watch.querySelector('.ll-state'), stateText());
      Object.keys(SHOW).forEach(function (k) { if (box[k]) { var c = box[k].className.replace(/ ll-hide/g, ''); box[k].className = SHOW[k]() ? c : c + ' ll-hide'; } });
      ['swipes', 'grid'].forEach(function (id) { var e = secs[id].el; e.className = e.className.replace(/ ll-hide/g, '') + (U.isApp ? '' : ' ll-hide'); });   // touch and the app grid exist only in the app
      drawList();
      widgets.forEach(function (w) { w(); });
      put(bar.querySelector('span'), (n ? n + (n === 1 ? ' change' : ' changes') + ' to save' : 'No changes') + (cur !== savedPreset ? '. The watch will switch to ' + esc(presetName(cur)) : ''));
      record();
      watch.querySelector('[data-a=undo]').disabled = at < 1;
      watch.querySelector('[data-a=redo]').disabled = at >= steps.length - 1;
      bar.className = live ? 'll-bar ll-hide' : 'll-bar';
      sendSoon();
    }

    // ------------------------------------------------------------ dragging
    // One finger moves a card, a pop-up or an item of a custom row; the others make room. The arrows in each card do
    // the same without dragging. While something is being dragged nothing is redrawn, or it would slip from the finger.
    var drag = null, dropped = 0;
    function up(e, name) { while (e && e.nodeType === 1 && (' ' + e.className + ' ').indexOf(' ' + name + ' ') < 0) e = e.parentNode; return e && e.nodeType === 1 ? e : null; }
    function dragMove(e) {
      if (!drag || e.pointerId !== drag.id) return;
      var dx = e.clientX - drag.x, dy = e.clientY - drag.y, best = 1e9;
      if (!drag.on) {
        if (Math.abs(dx) + Math.abs(dy) < 6) return;
        drag.on = true; drag.item.className += ' lift'; drag.box.className += ' sorting';
      }
      e.preventDefault();
      if (!drag.across) {   // near the header or the foot of the screen: bring more of the list into view
        if (e.clientY < watch.getBoundingClientRect().bottom + 24) window.scrollBy(0, -8);
        if (e.clientY > window.innerHeight - 70) window.scrollBy(0, 8);
        dx = 0; dy += window.pageYOffset - drag.scroll;
      } else dy = 0;
      drag.item.style.transform = 'translate(' + dx + 'px,' + dy + 'px)';
      drag.at.forEach(function (r, i) {
        var d = Math.abs(r.left + r.width / 2 - drag.at[drag.from].left - drag.at[drag.from].width / 2 - dx) + Math.abs(r.top + r.height / 2 - drag.at[drag.from].top - drag.at[drag.from].height / 2 - dy);
        if (d < best) { best = d; drag.to = i; }
      });
      drag.items.forEach(function (it, i) {
        if (i === drag.from) return;
        var j = i > drag.from && i <= drag.to ? i - 1 : i < drag.from && i >= drag.to ? i + 1 : i;
        it.style.transform = 'translate(' + (drag.at[j].left - drag.at[i].left) + 'px,' + (drag.at[j].top - drag.at[i].top) + 'px)';
      });
    }
    function dragEnd(e) {
      var d = drag, a, x, kind;
      if (!d || e.pointerId !== d.id) return;
      drag = null;
      d.items.forEach(function (it) { it.style.transform = ''; it.className = it.className.replace(' lift', ''); });
      d.box.className = d.box.className.replace(' sorting', '');
      if (d.on) dropped = Date.now();
      if (d.on && e.type === 'pointerup' && d.to !== d.from) {
        kind = d.box.getAttribute('data-list');
        if (!kind) moveCard(d.item.getAttribute('data-card'), d.to);
        else {
          a = kind === 'own' ? ownItems(d.box.getAttribute('data-n')) : popItems();
          x = a.splice(d.from, 1)[0]; a.splice(d.to, 0, x);
          if (kind === 'own') setOwn(d.box.getAttribute('data-n'), a); else setPops(a);
        }
      }
      draw();
    }
    document.addEventListener('pointerdown', function (e) {
      var t = e.target, item, holder;
      if (drag || (e.button && e.pointerType === 'mouse') || up(t, 'x')) return;
      while (t && t.nodeType === 1 && !t.getAttribute('data-drag')) t = t.parentNode;
      if (!t || t.nodeType !== 1) return;
      item = up(t, 'sort'); holder = item.parentNode;
      if (item.getAttribute('data-card') && openId) openSection('');   // open cards are too tall to drag past each other
      drag = { id: e.pointerId, x: e.clientX, y: e.clientY, scroll: window.pageYOffset, item: item, box: holder, across: holder.getAttribute('data-list') === 'own' };
      drag.items = [].filter.call(holder.children, function (c) { return up(c, 'sort') === c && c.offsetHeight; });
      drag.at = drag.items.map(function (c) { return c.getBoundingClientRect(); });
      drag.from = drag.to = drag.items.indexOf(item);
      if (item.getAttribute('data-card')) drag.y = drag.at[drag.from].top + drag.at[drag.from].height / 2;   // closing may have moved it
      if (t.setPointerCapture) t.setPointerCapture(e.pointerId);
    });
    document.addEventListener('pointermove', dragMove);
    document.addEventListener('pointerup', dragEnd);
    document.addEventListener('pointercancel', dragEnd);
    document.addEventListener('contextmenu', function (e) { if (drag) e.preventDefault(); });

    form.addEventListener('change', function () { typing = false; refresh(); });
    form.addEventListener('input', function (e) { typing = e.target.tagName === 'INPUT' && !/checkbox|radio|range/.test(e.target.type); refresh(); });

    savedPreset = V('PRESET_ACTIVE');
    base[savedPreset] = collect();
    keep();
    draw();
    startLive();
    loadWatch();
  }

  clay.on(clay.EVENTS.AFTER_BUILD, function () {
    try { start(); } catch (e) { console.log('settings page: ' + e + ' ' + e.stack); }
  });
};
