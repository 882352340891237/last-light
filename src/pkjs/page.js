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
    (sec.items || []).forEach(function (i) { if (typeof i.options === 'number') i.options = U.lists[i.options]; });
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
    function message(over) {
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
      var line = message(over), key = [fn, arg, x, y, w, h, line].join('|'), i, j, c, d;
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
    function itemPic(i, over) { return img(shot('draw_one_item', +i, over, 0, 0, 200, 16), true) || '<b class="tx">' + esc(short(labelIn('MAP_ITEM1', i))) + '</b>'; }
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
        if (out[x].off) out[x].note = 'No room under this map size';
        else { last = x; if (out[x].r === 8) has = true; }
      });
      if (m && V('BIG_STATUS') && !has && last >= 0) { out[last].r = 8; out[last].note = 'Battery and heart rate go here with a big map'; out[last].auto = true; }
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
        if (x === 'M') { spot('go', 'map', 0, y, 200, hh); if (m % 3 === 0) spot('go', 'layout:TLA', 0, y, 34, 69); }
        else if (x === 'T') spot('go', 'time', 0, y, 200, hh);
        else if (hh) spot('row', x + 1, 0, y, 200, hh);
        y += hh;
      });
      p.pops.forEach(function (q) { spot('go', 'pops', q[1] - 5, q[2] - 3, q[3] + 10, 18); });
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
      ask({ type: 'open' }).then(function () { if (!live) { live = true; refresh(); } }, function () { if (live) { live = false; refresh(); } });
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
        if (r.placeAsked) say(r.placeKnown ? 'This place is saved' : 'Not saved: location not known yet');
        refresh();
      }, function () { sending = live = false; refresh(); });   // Save is back, with everything not yet stored
    }
    // The first change goes at once, because the page may be closed right after it. Quick ones after it are sent together.
    function sendSoon() {
      clearTimeout(sendTimer);
      if (live && !sending && !typing && unsaved()) sendTimer = setTimeout(sendLive, Date.now() - lastSend > 1000 ? 0 : 400);
    }
    function liveText() {
      if (note) return esc(note);
      if (sending || watchState === 'sending') return 'Sending to your watch';
      return watchState === 'failed' ? 'Saved. Your watch gets it when it reconnects' : watchState === 'ok' ? 'On your watch' : 'Changes show on your watch straight away';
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
      // preset tabs and the big watch
      '.ll-top{padding:2px 0 0;text-align:center}.ll-tabs{display:-webkit-flex;display:flex;gap:5px;margin:4px 0 12px}' +
      '.ll-tabs button{-webkit-flex:1 1 0;flex:1 1 0;min-height:38px;padding:3px;border:0;border-radius:6px;background:#23282f;font-size:15px;line-height:1.2;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}' +
      '.ll-tabs button[aria-pressed=true],.seg button[aria-pressed=true],.pix button[aria-pressed=true]{background:#fff;color:#000}' +
      '.ll-watch{width:220px;height:251px;margin:0 auto;overflow:hidden;border-radius:9px;box-shadow:0 0 0 3px #4b535e}.ll-watch .f{-webkit-transform:scale(1.1);transform:scale(1.1)}' +
      '.f{width:200px;height:228px;background:#000;-webkit-transform-origin:0 0;transform-origin:0 0;position:relative;overflow:hidden;text-align:left;font-size:15px;line-height:17px}' +
      '.f img,.strip img,.pix img,.sheet img{image-rendering:pixelated;display:block;max-width:none}' +
      '.tx{color:#fff;font-weight:normal;font-size:15px;line-height:15px;white-space:nowrap}' +
      '.hit{position:absolute}html:not(.ll-live) .ll-watch{display:none}html:not(.ll-live) .ll-mini .v{display:none}' +
      '.ll-cap{color:#b4bcc6;font-size:13px;line-height:1.35;margin:8px 0 0}' +
      // sections: one line each, with what is set now on the right
      '.section{background:#1a1e23!important;border-radius:7px;margin:0 0 4px!important;overflow:visible!important;box-shadow:none!important}.section .component{padding:0!important;margin:0!important}.section>.component:after{background:#343b44!important}' +
      '#main-form>.component-heading{padding:12px 12px 4px}#main-form>.component-heading h4{font-family:inherit;font-weight:normal;letter-spacing:normal;font-size:14px;line-height:1.3;text-transform:none;color:#b4bcc6;margin:0}#main-form>.ll-top+.component-heading{display:none}.ll-top{margin-bottom:10px}' +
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
      '.stk{display:-webkit-flex;display:flex;-webkit-align-items:stretch;align-items:stretch;gap:4px;margin-bottom:4px}.stk .m{-webkit-flex:1;flex:1;min-width:0;min-height:40px;padding:4px 8px;border:0;border-radius:6px;background:#2d343d;text-align:left;font-size:14px;line-height:1.25}' +
      '.stk .m small{display:block;color:#ffcf9e;font-size:13px}.stk.off .strip{opacity:.35}.mv{-webkit-flex:none;flex:none;width:42px;border:0;border-radius:6px;background:#2d343d;font-size:18px;padding:0}.mv[disabled]{opacity:.25}' +
      '.strip{display:block;width:200px;max-width:100%;overflow:hidden;background:#000;margin-top:3px;padding:1px 0;border-radius:2px}.strip>img{max-width:100%;height:auto}' +
      '.four{display:grid;grid-template-columns:repeat(4,minmax(0,1fr));gap:4px;width:100%}.four button{min-height:38px;border:0;border-radius:6px;background:#2d343d;padding:3px 2px;display:-webkit-flex;display:flex;-webkit-align-items:center;align-items:center;-webkit-justify-content:center;justify-content:center;overflow:hidden}.stk+.four{margin-bottom:8px}' +
      '.cross{display:grid;grid-template-columns:minmax(0,1fr) minmax(0,1.15fr) minmax(0,1fr);gap:4px}.cross button{border:0;border-radius:6px;background:#2d343d;min-height:52px;padding:4px;font-size:14px;line-height:1.2;overflow-wrap:break-word}.cross small{display:block;color:#b4bcc6;font-size:12px;margin-bottom:2px}.cross .mid{display:grid;gap:4px}.cross .mid button{min-height:46px}.cross .mid button+button{background:#fff;color:#000}.cross .mid button+button small{color:#444}.cross .mid button:first-child{background:#00468c}.cross .mid button:first-child small{color:#d5e6fa}' +
      '.nine{display:grid;grid-template-columns:repeat(3,minmax(0,1fr));gap:4px}.nine button{min-height:46px;border:0;border-radius:6px;background:#2d343d;padding:4px;font-size:14px;line-height:1.2;overflow:hidden}.pick{width:100%;min-height:38px;padding:5px 10px;border:0;border-radius:6px;background:#2d343d;text-align:left;font-size:14px;line-height:1.25}' +
      '.ll-bar{position:fixed;left:0;right:0;bottom:0;z-index:20;background:#0b0d10;border-top:1px solid #343b44;padding:6px 12px;padding-bottom:calc(6px + env(safe-area-inset-bottom,0px));display:-webkit-flex;display:flex;-webkit-align-items:center;align-items:center;gap:4px}.ll-bar span{-webkit-flex:1;flex:1;font-size:14px;line-height:1.25}' +
      'button.go{min-height:42px;padding:6px 22px;border:0;border-radius:6px;background:#ff4700;color:#000;font-size:17px}' +
      // the half-size watch that stays at the top while scrolling; smaller on short screens, gone when there's no room
      '.ll-mini{position:fixed;top:0;left:0;right:0;z-index:15;background:#0b0d10;border-bottom:1px solid #343b44;padding:6px 10px;display:none;-webkit-align-items:stretch;align-items:stretch;-webkit-justify-content:center;justify-content:center;gap:10px}.ll-mini.on{display:-webkit-flex;display:flex}.ll-mini .v{width:110px;height:125px;padding:0;border:0;background:#000;overflow:hidden;border-radius:5px;-webkit-flex:none;flex:none}.ll-mini .f{-webkit-transform:scale(.55);transform:scale(.55);pointer-events:none}' +
      '.ll-mini div.t{-webkit-flex:1;flex:1;min-width:0;max-width:430px;display:-webkit-flex;display:flex;-webkit-flex-direction:column;flex-direction:column;-webkit-justify-content:space-between;justify-content:space-between}.ll-mini .h{display:-webkit-flex;display:flex;-webkit-align-items:center;align-items:center;gap:8px;min-height:36px;font-size:15px;line-height:1.2}.ll-mini .h span{-webkit-flex:1;flex:1;min-width:0;max-height:36px;overflow:hidden}.ll-mini .ll-tabs{margin:0;-webkit-flex-wrap:wrap;flex-wrap:wrap}.ll-mini .ll-tabs button{-webkit-flex:1 1 40%;flex:1 1 40%;font-size:14px}' +
      '@media(max-height:600px){.ll-mini .v{width:80px;height:91px}.ll-mini .f{-webkit-transform:scale(.4);transform:scale(.4)}.ll-mini .ll-tabs{-webkit-flex-wrap:nowrap;flex-wrap:nowrap}.ll-mini .ll-tabs button{-webkit-flex:1 1 0;flex:1 1 0;font-size:13px}}@media(max-height:380px){.ll-mini.on{display:none}}' +
      // Clay makes the page exactly one screen high, so space at its end was lost and the Save bar covered the last button.
      'html,body{height:auto!important;min-height:0!important}' +
      '#main-form{padding-bottom:84px!important;padding-bottom:calc(84px + env(safe-area-inset-bottom,0px))!important}' +
      // the opened section is lighter than the closed ones, and so are the buttons and lines in it
      '.section.ll-open{background:#333d49!important;margin-bottom:10px!important}.section.ll-open>.component:after{background:#4c5866!important}.ll-open .w{border-color:#4c5866}' +
      ['.seg button', '.plain', '.pix button', '.stk .m', '.mv', '.four button', '.cross button', '.nine button', '.pick'].map(function (q) { return '.ll-open ' + q; }).join() + '{background:#4a5665}.ll-open .seg button[aria-pressed=true],.ll-open .pix button[aria-pressed=true]{background:#fff;color:#000}.section.ll-open .component input:not([type=checkbox]){background:#1a1e23!important}.section.ll-open .component input:not(:checked)~.graphic .slide:before{background:#1a1e23!important}' +
      '.ll-bar .ur{min-width:0!important;width:42px;height:40px;padding:0;margin:0 2px 0 0!important;border:0;background:none!important;color:#fff;-webkit-flex:none;flex:none}.ll-bar .ur:disabled{color:#4c5866}.ll-bar .ur svg{display:block;margin:0 auto}.ll-bar .go{margin-left:6px!important}' +
      '.ll-reset.ll-backup{margin-top:18px}.ll-reset.ll-backup .plain{border-color:#4c5866}.ll-reset.ll-backup+.ll-reset{margin-top:6px}' +
      '.sheet .ls.bk{padding:10px 12px calc(16px + env(safe-area-inset-bottom,0px))}.sheet .bk h5{font-size:15px;margin:0 0 6px}.sheet .bk p{color:#b4bcc6;font-size:13px;line-height:1.35;margin:6px 0 16px}.sheet .bk p.bad{color:#ffb199}.sheet .bk textarea{display:block;box-sizing:border-box;width:100%;margin:0 0 6px;padding:8px;border:1px solid #4c5866;border-radius:6px;background:#0b0d10;color:#fff;font:13px/1.35 monospace;word-break:break-all;resize:none}.sheet .bk .plain{width:100%;min-height:42px}' +
      '.ll-reset{margin:14px 0 0;text-align:center}.ll-reset h5{font-size:15px;margin:0 0 6px}.ll-reset p{color:#b4bcc6;font-size:13px;line-height:1.35;margin:6px 0 0}.ll-reset .plain{width:100%;min-height:42px;margin:0 0 5px!important;border:1px solid #ff4700;background:#1a1e23}' +
      '.shade{position:fixed;top:0;left:0;right:0;bottom:0;z-index:30;background:rgba(0,0,0,.65)}.sheet{position:absolute;left:0;right:0;bottom:0;max-height:86%;max-width:560px;margin:0 auto;display:-webkit-flex;display:flex;-webkit-flex-direction:column;flex-direction:column;background:#1a1e23;border-radius:12px 12px 0 0}.sheet header{display:-webkit-flex;display:flex;-webkit-align-items:center;align-items:center;padding:7px 12px;border-bottom:1px solid #343b44;font-size:16px}.sheet header span{-webkit-flex:1;flex:1}' +
      '.sheet .ls{overflow-y:auto;-webkit-overflow-scrolling:touch;padding:4px 6px 16px}.sheet .o{display:-webkit-flex;display:flex;-webkit-align-items:center;align-items:center;gap:10px;width:100%;min-height:42px;padding:4px 10px;border:0;border-radius:6px;background:none;text-align:left;font-size:15px;line-height:1.25}.sheet .o.col{display:block}.sheet .o[aria-pressed=true]{background:#fff;color:#000}.sheet .ic{width:72px;height:19px;background:#000;border-radius:3px;-webkit-flex:none;flex:none;padding:2px 0 0 3px;box-sizing:border-box;overflow:hidden}.sheet .vw{width:52px;height:59px;border-radius:4px;-webkit-flex:none;flex:none;background:#000;overflow:hidden}.sheet .vw img{width:100%;height:auto;image-rendering:auto}';
    document.body.appendChild(css);   // last in the page: the Pebble app moves Clay's style sheet, and later rules win

    function arrow(flip) { return '<svg viewBox="0 0 24 24" width="24" height="24" fill="none" stroke="currentColor" stroke-width="2.4" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path' + flip + ' d="M9 5 4 10l5 5M4 10h10a5 5 0 0 1 0 10h-3"/></svg>'; }
    var top = el('ll-top', '<div class="ll-tabs" role="group" aria-label="Preset"></div><div class="ll-watch"><div class="f"></div></div><p class="ll-cap"></p>');
    form.insertBefore(top, form.firstChild);
    var mini = el('ll-mini', '<button type="button" class="v" data-a="top" aria-label="Back to the top"><div class="f"></div></button><div class="t"></div>'), bar = el('ll-bar', '<span role="status"></span><button type="button" class="ur" data-a="undo" aria-label="Undo">' + arrow('') + '</button><button type="button" class="ur" data-a="redo" aria-label="Redo">' + arrow(' transform="matrix(-1 0 0 1 24 0)"') + '</button><button type="button" class="go" data-a="save">Save</button>');
    document.body.appendChild(mini); document.body.appendChild(bar);
    // Some web views lay the page out wider than the screen. Then keep it, and the bars fixed to it, as wide as what shows.
    function fit() {
      var v = window.visualViewport, root = document.documentElement, w;
      root.style.width = fitCss.textContent = '';
      w = v ? Math.floor(v.width) : 0;
      if (!w || w >= root.clientWidth - 1) return;
      root.style.width = w + 'px';
      fitCss.textContent = '.ll-bar,.ll-mini,.shade{right:auto!important;width:' + w + 'px}';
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
        return '<h5>' + esc(conf[k].label) + '</h5><div class="' + (picture ? 'pix' + (o.length > 6 ? ' c4' : o.length % 3 ? '' : ' c3') : 'seg' + (two ? ' two' : '')) + '" role="group" aria-label="' + esc(conf[k].label) + '">' + options(k).map(function (o) {
          return '<button type="button" data-a="set" data-v="' + k + ':' + esc(o.value) + '" data-f="' + k + esc(o.value) + '" aria-pressed="' + (o.value === v) + '">' + (picture && openId === secOf[k] ? picture(o.value) : '') + esc(o.label) + '</button>';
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

    // Layout: the face as a list, top to bottom
    var lay = widget(after(box.BIG_STATUS, el('w')), function () {
      var rs = rowState(), st = stack();
      return '<h5>Top to bottom</h5>' + st.map(function (x, i) {
        var name = x === 'M' ? 'Map' : x === 'T' ? 'Time and date' : 'Row ' + (x + 1) + ': ' + rowName(N('ROW' + (x + 1))), s = typeof x === 'number' ? rs[x] : {};
        var inside = esc(name) + (s.note ? '<small>' + s.note + '</small>' : '') + (typeof x === 'number' && !s.auto ? '<span class="strip">' + rowPic(N('ROW' + (x + 1))) + '</span>' : '');
        return '<div class="stk' + (s.off ? ' off' : '') + '">' + (typeof x === 'number' ? btn('row', x + 1, 'm', inside) : btn('go', x === 'M' ? 'map' : 'time', 'm', inside)) +
          [[-1, '&#8593;', 'up'], [1, '&#8595;', 'down']].map(function (d) { return btn('move', i + ':' + d[0], 'mv', d[1], 'Move ' + name + ' ' + d[2]).replace('<button', i + d[0] < 0 || i + d[0] > 5 ? '<button disabled' : '<button'); }).join('') + '</div>' +
          (typeof x === 'number' && N('ROW' + (x + 1)) > 10 && !s.off && !s.auto ? customSlots(N('ROW' + (x + 1)) - 10, 'l') : '');
      }).join('') + '<p>Tap a row to choose what it shows. The arrows move it.</p>';
    });
    lay.id = 'll-lay';
    ['POS_MAP', 'POS_TIME', 'ROW1', 'ROW2', 'ROW3', 'ROW4', 'PRESET_ACTIVE', 'PRESET_SNAPS', 'RESET'].forEach(hideItem);
    function move(i, d) {
      var a = stack(), x = a[i], y = a[i + d], t;
      if (y === undefined) return;
      if (typeof x === 'number' && typeof y === 'number') { t = V('ROW' + (x + 1)); S('ROW' + (x + 1), V('ROW' + (y + 1))); S('ROW' + (y + 1), t); return; }
      a[i] = y; a[i + d] = x;
      S('POS_MAP', a.indexOf('M')); S('POS_TIME', a.indexOf('T'));
    }

    // Custom rows: four spaces each
    function customSlots(n, where) {
      return '<div class="four">' + [1, 2, 3, 4].map(function (j) {
        var k = 'CR' + n + j;
        return btn('pick', k, '', N(k) ? itemPic(N(k)) : '+', 'Custom row ' + n + ', space ' + j + ': ' + labelIn(k, V(k))).replace('data-f="', 'data-f="' + where);
      }).join('') + '</div>';
    }
    range(1, 4).forEach(function (n) {
      widget(after(box['CR' + n + '4'], el('w in')), function () { return '<h5>Custom row ' + n + '</h5><span class="strip" style="margin:0">' + rowPic(10 + n) + '</span>' + customSlots(n, 'c'); });
      range(1, 4).forEach(function (j) { hideItem('CR' + n + j); });
    });

    // Map pop-ups: a list to add to
    widget(after(box.MAP_ITEM8, el('w')), function () {
      var a = popItems(), ordered = N('POP_ORDER') < 4;
      var p = shot('draw_face', 0, null, 0, 0, 200, 228), room = p && p.pops.map(function (q) { return q[0]; });
      return '<h5>On the map</h5>' + a.map(function (id, i) {
        return '<div class="stk">' + btn('pop', i, 'm', '<span class="strip" style="width:72px;float:left;margin:2px 12px 2px 0;padding-left:3px">' + itemPic(id) + '</span>' + esc(short(labelIn('MAP_ITEM1', id))) + (room && room.indexOf(id) < 0 ? '<small>No room on this map</small>' : '')) +
          (ordered ? btn('popmove', i + ':-1', 'mv', '&#8593;', 'Move up').replace('<button', i ? '<button' : '<button disabled') : '') + btn('popdel', i, 'mv', '&#215;', 'Remove ' + labelIn('MAP_ITEM1', id)) + '</div>';
      }).join('') + (a.length < 8 ? btn('pop', a.length, 'pick', a.length ? 'Add another' : 'Add a pop-up') : '');
    });
    range(1, 8).forEach(function (i) { hideItem('MAP_ITEM' + i); });
    function setPops(a) { range(1, 8).forEach(function (i) { S('MAP_ITEM' + i, a[i - 1] || 0); }); }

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

    // Reset: a button under the watch and one at the very end of the page. Either asks what to reset.
    var resetAsk = '';   // which of the two is asking
    function resetButton(where, e) {
      widget(e, function () {
        var me = esc(presetName(V('PRESET_ACTIVE')));
        return resetAsk !== where ? btn('reset', 'ask-' + where, 'plain', 'Reset to defaults') :
          '<h5>Reset what?</h5>' + btn('reset', 'preset', 'plain', 'Only the ' + me + ' preset') + btn('reset', 'all', 'plain', 'Everything: all four presets, their names and the schedule') + btn('reset', 'no', 'plain', 'Cancel') +
          '<p>' + (live ? 'You can undo resetting one preset.' : 'Resetting one preset changes it on this page; press Save to keep it.') + ' Resetting everything happens straight away, closes this page and can\'t be undone. Make a backup code first if you may want it back.</p>';
      });
      return e;
    }
    top.appendChild(resetButton('top', el('ll-reset')));
    form.appendChild(resetButton('end', el('ll-reset')));
    if (codec) form.insertBefore(el('ll-reset ll-backup', btn('backup', '', 'plain', 'Back up or restore')), form.lastChild);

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
      APP_START: function () { return U.isApp; }, APP_QUIT: function () { return U.isApp; }, HOUR_BUZZ: function () { return !U.isApp; },   // the face chimes, so the app doesn't as well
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
      layout: function () { var s = rowState(); return stack().filter(function (x) { return typeof x === 'number' && !s[x].off; }).map(function (x) { return rowName(s[x].r); }).join(', '); },
      custom: function () { var a = range(1, 4).filter(function (n) { return used(10 + n); }); return a.length ? 'Showing: custom row ' + a.join(', ') : 'Build a row from your own items'; },
      map: function () { return [short(labelIn('MAP_STYLE', V('MAP_STYLE'))), N('MAP_PROJ') ? 'Robinson' : 'flat', V('CLOUDS') ? 'clouds on' : 'no clouds'].join(', '); },
      pops: function () { return popItems().map(function (i) { return short(labelIn('MAP_ITEM1', i)); }).join(', ') || 'None'; },
      time: function () { return (V('CLOCK24') ? '24-hour' : '12-hour') + ', ' + (N('UNITS') ? 'US units' : 'metric') + ', second time ' + short(labelIn('SECOND_TZ', V('SECOND_TZ'))); },
      health: function () { return V('STEP_GOAL') + ' steps, ' + V('SLEEP_GOAL') + ' hours'; },
      flick: function () { return short(labelIn('FLICK1', V('FLICK1'))); },
      swipes: function () { return ['G_UP', 'G_DOWN', 'G_LEFT', 'G_RIGHT'].map(function (k) { return short(labelIn(k, V(k))); }).join(', '); },
      world: function () { return range(1, 6).map(function (i) { return V('WORLD' + i); }).filter(Boolean).map(function (c, i) { return short(labelIn('WORLD1', c)).split(',')[0]; }).join(', '); },
      grid: function () { var c = range(1, 9).filter(function (i) { return V('APP' + i); }).length; return c ? c + ' of 9 chosen' : 'Your first nine apps'; },
      presets: function () { return V('SCHED_ON') ? 'Switching on a schedule' : 'Schedule off'; },
      location: function () { return labelIn('LOC_MODE', V('LOC_MODE')); },
      vibes: function () { return [V('VIBE_BT') ? 'Phone connection' : '', !U.isApp && (N('HOUR_BUZZ') || N('CHIME_TUNE')) ? 'chime' : ''].filter(Boolean).join(', ') || 'Off'; }
    };
    Object.keys(secs).forEach(function (id) {
      var h = secs[id].el.firstElementChild, title = h.textContent.trim();
      secs[id].title = title;
      widget(h, function () {
        return '<button type="button" class="ll-head" data-a="fold" data-v="' + id + '" data-f="h" aria-expanded="' + (openId === id) + '">' + esc(title) + (SUM[id] ? '<small>' + esc(SUM[id]()) + '</small>' : '') + '</button>';
      });
    });
    function openSection(id, key) {
      if (openId) secs[openId].el.className = secs[openId].el.className.replace(' ll-open', '');
      openId = id;
      if (id) secs[id].el.className += ' ll-open';
      draw(); onScroll();
      if (!id) return;
      var room = 6 + miniHeight(), t = key && box[key] && box[key].offsetHeight ? box[key] : secs[id].el;
      window.scrollTo(0, t.getBoundingClientRect().top + window.pageYOffset - room);
    }

    // ------------------------------------------------------------ the sheet
    var shade = null, onPick = null, back = null;
    function openSheet(title, k, cur, cb) {
      var kind = /^ROW|^WROW/.test(k) ? 'row' : /^(CR|MAP_ITEM)/.test(k) ? 'item' : /^(G_|FLICK|APP_START)/.test(k) ? 'view' : '';
      var VIEW = { 3: 'vworld-clocks', 8: 'vcalendar', 4: 'vsun-moon', 6: 'vhealth', 7: 'vtides', 2: 'vcompass', 10: 'vcompass-full', 5: 'vweather', 12: 'vsky', 16: 'vskymap', 14: 'vstopwatch', 15: 'vtimer', 9: 'vgrid', 1: 'vweeks' };
      back = document.activeElement; onPick = cb;
      shade = el('shade', '<div class="sheet" role="dialog" aria-modal="true" aria-label="' + esc(title) + '"><header><span>' + esc(title) + '</span>' + btn('close', '', 'plain', 'Cancel') + '</header><div class="ls">' + options(k).filter(function (o) { return U.isApp || kind !== 'view' || !/app only/.test(o.label) || o.value === String(cur); }).map(function (o) {   // the face can't open the app's own screens
        var p = '';
        if (kind === 'row' && +o.value > 0 && +o.value < 15) p = '<span class="strip">' + rowPic(o.value) + '</span>';
        if (kind === 'item') p = '<span class="ic">' + itemPic(o.value) + '</span>';
        if (kind === 'view') p = '<span class="vw"' + (VIEW[o.value] ? '' : ' style="background:none"') + '>' + (VIEW[o.value] && P[VIEW[o.value]] ? '<img alt="" src="data:image/png;base64,' + P[VIEW[o.value]] + '">' : '') + '</span>';
        return '<button type="button" class="o' + (kind === 'row' ? ' col' : '') + '" data-a="choose" data-v="' + esc(o.value) + '" aria-pressed="' + (o.value === String(cur)) + '">' + (kind === 'row' ? esc(o.label) + p : p + '<span>' + esc(U.isApp ? o.label.replace(' (Last Light app only)', '') : o.label) + '</span>') + '</button>';
      }).join('') + '</div></div>');
      document.body.appendChild(shade);
      var sel = shade.querySelector('[aria-pressed=true]') || shade.querySelector('button');
      sel.focus(); if (sel.scrollIntoView) sel.scrollIntoView({ block: 'center' });
    }
    function openBackup() {
      back = document.activeElement;
      shade = el('shade', '<div class="sheet" role="dialog" aria-modal="true" aria-label="Back up or restore"><header><span>Back up or restore</span>' + btn('close', '', 'plain', 'Close') + '</header><div class="ls bk">' +
        '<h5>Your code</h5><textarea readonly rows="4" aria-label="Your backup code">' + esc(backupCode()) + '</textarea>' + btn('copycode', '', 'plain', 'Copy') +
        '<p>It holds everything on this page: all four presets, their names, the schedule and the countdown. Saved places and typed coordinates are left out. Keep it somewhere safe, such as a note.</p>' +
        '<h5>Restore from a code</h5><textarea rows="4" placeholder="Paste a code that starts with LL1-" aria-label="Paste a backup code"></textarea>' + btn('restore', '', 'plain', 'Restore') +
        '<p role="status">It replaces everything on this page. You can undo it while the page is open.</p></div></div>');
      document.body.appendChild(shade);
      shade.querySelector('button').focus();
    }
    function closeSheet() { if (!shade) return; document.body.removeChild(shade); shade = null; if (back && document.contains(back)) back.focus(); }

    var ACT = {
      preset: usePreset,
      go: function (v) { var a = v.split(':'); openSection(a[0], a[1]); },
      fold: function (id) { openSection(openId === id ? '' : id); },
      top: function () { window.scrollTo(0, 0); },
      set: function (v) {
        var i = v.indexOf(':'), k = v.slice(0, i), x = v.slice(i + 1);
        S(k, x);
        if (k === 'BIG_MAP' && +x >= 2) S('MAP_PROJ', '1');                      // the true-shape sizes are Robinson only
        if (k === 'MAP_PROJ' && x === '0' && N('BIG_MAP') >= 2) S('BIG_MAP', '1');
      },
      row: function (n) { openSheet('Row ' + n, 'ROW' + n, V('ROW' + n), function (v) { S('ROW' + n, v); }); },
      step: function (v) {
        var a = v.split(':'), c = conf[a[0]], x = Math.round(parseFloat(V(a[0])) / c.step + +a[1]) * c.step;
        S(a[0], Math.min(c.max, Math.max(c.min, x)));
      },
      move: function (v) { var a = v.split(':'); move(+a[0], +a[1]); },
      pick: function (k) { openSheet(conf[k].label, k, V(k), function (v) { S(k, v); }); },
      pop: function (i) { var a = popItems(); openSheet('Map pop-up', 'MAP_ITEM1', a[i] || '', function (v) { a[i] = +v; setPops(a.filter(Boolean)); }); },
      popdel: function (i) { var a = popItems(); a.splice(i, 1); setPops(a); },
      popmove: function (v) { var i = parseInt(v, 10), a = popItems(), t = a[i]; a[i] = a[i - 1]; a[i - 1] = t; setPops(a); },
      close: closeSheet,
      choose: function (v) { var f = onPick; closeSheet(); f(v); },
      reset: function (v) {
        resetAsk = v.indexOf('ask-') ? '' : v.slice(4);
        if (v === 'all') { S('RESET', true); submit(); }
        if (v === 'preset') {
          var st = (U.starts || {})[V('PRESET_ACTIVE')] || {};
          Object.keys(collect()).forEach(function (k) { clay.getItemByMessageKey(k).set(st[k] !== undefined ? st[k] : conf[k].defaultValue); });
          window.scrollTo(0, 0);
        }
        refresh();
        if (resetAsk === 'end') setTimeout(function () {   // the choices open below the button: bring them into view above the Save bar
          window.scrollBy(0, form.lastChild.getBoundingClientRect().bottom - bar.getBoundingClientRect().top + 12);
        }, 60);
      },
      undo: function () { travel(-1); },
      redo: function () { travel(1); },
      backup: openBackup,
      copycode: function () {
        var t = shade.querySelector('textarea'), b = shade.querySelector('[data-a=copycode]'), done = false;
        t.focus(); t.select(); t.setSelectionRange(0, t.value.length);
        try { done = document.execCommand('copy'); } catch (e) {}   // the clipboard API needs a secure page, and this one isn't
        b.textContent = done ? 'Copied' : 'Hold the code above and choose Copy';
      },
      restore: function () {
        var t = shade.querySelectorAll('textarea')[1], p = shade.querySelector('[role=status]');
        if (restore(t.value)) { closeSheet(); say('Restored. You can undo it'); return; }
        p.className = 'bad';
        p.textContent = t.value.trim() ? 'That isn\'t a complete code, so nothing was changed. Copy all of it, from LL1- to the end.' : 'Paste a code first.';
      },
      save: submit
    };
    function submit() { live = false; keep(); form.querySelector('button[type=submit]').click(); }
    document.addEventListener('click', function (e) {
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
      var cur = V('PRESET_ACTIVE'), f = face(), n = differs(shared(), base0).length;
      changedPresets().forEach(function (k) { n += differs(presetValues(k), base[k]).length; });
      put(top.querySelector('.f'), f); put(mini.querySelector('.f'), f);
      var tabs = [1, 2, 3, 4].map(function (i) { return btn('preset', i, '', esc(presetName(i))).replace('<button', '<button aria-pressed="' + (String(i) === cur) + '"'); }).join('');
      put(top.querySelector('.ll-tabs'), tabs);
      put(top.querySelector('.ll-cap'), 'Tap any part of the watch to change it. The time, weather and health shown are samples.');
      Object.keys(SHOW).forEach(function (k) { if (box[k]) { var c = box[k].className.replace(/ ll-hide/g, ''); box[k].className = SHOW[k]() ? c : c + ' ll-hide'; } });
      ['swipes', 'grid'].forEach(function (id) { var e = secs[id].el; e.className = e.className.replace(/ ll-hide/g, '') + (U.isApp ? '' : ' ll-hide'); });   // touch and the app grid exist only in the app
      widgets.forEach(function (w) { w(); });
      onScroll();
      put(mini.querySelector('.t'), '<div class="h"><span>' + (openId ? esc(secs[openId].title) + '</span>' + btn('fold', openId, 'plain', 'Close') : 'Last Light</span>') + '</div><div class="ll-tabs" role="group" aria-label="Preset">' + tabs + '</div>');
      put(bar.querySelector('span'), live ? liveText() : note ? esc(note) : (n ? n + (n === 1 ? ' change' : ' changes') + ' to save' : 'No changes') + (cur !== savedPreset ? '. The watch will switch to ' + esc(presetName(cur)) : ''));
      record();
      bar.querySelector('[data-a=undo]').disabled = at < 1;
      bar.querySelector('[data-a=redo]').disabled = at >= steps.length - 1;
      bar.querySelector('.go').textContent = live ? 'Done' : 'Save';
      sendSoon();
    }
    // The small watch takes over once the big one has mostly scrolled away.
    function onScroll() { mini.className = 'll-mini' + (V('PAGE_MINI') && top.getBoundingClientRect().bottom < 150 ? ' on' : ''); }
    function miniHeight() { if (!V('PAGE_MINI')) return 0; mini.className = 'll-mini on'; var h = mini.offsetHeight; onScroll(); return h; }
    window.addEventListener('scroll', onScroll);
    window.addEventListener('resize', onScroll);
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
