// The settings page's own look and behaviour, on top of Clay.
//
// Clay builds every control from config.js and keeps the values. This only reads and changes Clay's items, so message
// keys, stored values and defaults stay Clay's. A setting that nothing here knows about shows as a normal Clay control in
// its section, and if this fails altogether, the plain Clay page is what's left.
//
// This function and those in the page_*.js files (PARTS in settings_page.js) run INSIDE the page. Clay sends them there as
// text, so each one
//   - can't use anything from outside itself but its argument, and what the browser has
//   - has to be plain ES5, for old phones
//   - must not hold a dollar sign followed by an ampersand, a quote, a backtick or another dollar sign: Clay puts the
//     text in place with String.replace(), which gives those a meaning.
// So the parts share one object, `page`, and each adds what the others need to it.
//
// clay.meta.userData, from settings_page.js: parts, style, lists (of options, each sent once), watch (the drawing code in
// preview.js), pics (pics.js), offs (the offset of each second time zone), plugins, snaps, starts and names (of the
// presets), backup (backup.js), isApp.
module.exports = function () {
  var clay = this, data = clay.meta.userData;

  function holdsItem(key) { return /^(CR\d\d|MAP_ITEM\d)$/.test(key); }   // an item of a row of your own, or a pop-up

  clay.config.forEach(function (section) {
    (section.items || []).forEach(function (item) {
      if (typeof item.options === 'number') item.options = data.lists[item.options];   // packed by settings_page.js
      if (!holdsItem(item.messageKey)) return;
      item.options = item.options.concat(data.plugins.map(function (reading) { return { label: reading.label, value: reading.value }; }));
    });
  });

  var page = {
    clay: clay,
    data: data,
    form: null,
    configs: {},       // by message key: what config.js says about a setting
    boxes: {},         // by message key: the element that Clay made for it
    sections: {},      // by id: {element, title, items, isCard}
    sectionOf: {},     // by message key: the id of the section it's in, for "Undone: ..."
    openId: '',        // the open section
    actions: {},       // by name: what a button does (data-a), given its value (data-v)
    isTyping: false,   // in a text field
    holdsItem: holdsItem
  };

  // ---- Values

  page.value = function (key) { var item = clay.getItemByMessageKey(key); return item ? item.get() : undefined; };
  page.number = function (key) { return parseInt(page.value(key), 10) || 0; };
  page.setQuietly = function (key, value) { clay.getItemByMessageKey(key).set(value); };
  page.set = function (key, value) {
    var item = clay.getItemByMessageKey(key);
    if (item) item.set(typeof value === 'boolean' ? value : String(value));
    page.redraw();
  };
  page.options = function (key) { return (page.configs[key] && page.configs[key].options) || []; };
  page.labelOf = function (key, value) {
    var option = page.options(key).filter(function (each) { return each.value === String(value); })[0];
    return option ? option.label : '';
  };
  page.chosenLabel = function (key) { return page.labelOf(key, page.value(key)); };
  page.withoutNotes = function (label) { return label.replace(/ \(.*$/, '').replace(/:.*$/, ''); };   // "Wind (km/h)" is "Wind"

  // ---- Elements

  page.escape = function (text) { return String(text).replace(/[&<>"']/g, function (character) { return '&#' + character.charCodeAt(0) + ';'; }); };
  page.range = function (first, last) {
    var numbers = [];
    while (first <= last) numbers.push(first++);
    return numbers;
  };
  page.element = function (className, html) {
    var element = document.createElement('div');
    element.className = className;
    element.innerHTML = html || '';
    return element;
  };
  // Changes the contents only when they're different, and keeps the keyboard focus where it was.
  page.fill = function (element, html) {
    if (element.lastHtml === html) return;
    var focused = document.activeElement, name = focused && element.contains(focused) ? focused.getAttribute('data-focus') : null;
    element.lastHtml = html;
    element.innerHTML = html;
    var again = name && element.querySelector('[data-focus="' + name + '"]');
    if (again) again.focus();
  };
  // look: {className, label: for screen readers, isDisabled, isPressed, isOpen}, all but the first optional.
  page.button = function (action, value, look, html) {
    var attributes = ' class="' + look.className + '" data-a="' + action + '" data-v="' + page.escape(value) + '" data-focus="' + action + page.escape(value) + '"';
    if (look.label) attributes += ' aria-label="' + page.escape(look.label) + '"';
    if (look.isPressed !== undefined) attributes += ' aria-pressed="' + !!look.isPressed + '"';
    if (look.isOpen !== undefined) attributes += ' aria-expanded="' + !!look.isOpen + '"';
    return '<button type="button"' + (look.isDisabled ? ' disabled' : '') + attributes + '>' + html + '</button>';
  };
  page.hasClass = function (element, name) { return (' ' + element.className + ' ').indexOf(' ' + name + ' ') >= 0; };
  page.toggleClass = function (element, name, isOn) {
    if (page.hasClass(element, name) === !!isOn) return;
    element.className = isOn ? element.className + ' ' + name : (' ' + element.className + ' ').replace(' ' + name + ' ', ' ').trim();
  };

  // ---- Drawing

  // Things that are drawn again after every change. draw() returns the html.
  var widgets = [];
  page.widget = function (element, draw) {
    widgets.push(function () { page.fill(element, draw()); });
    return element;
  };
  var timer = 0;
  page.redraw = function () {   // once, after everything that is changing now
    clearTimeout(timer);
    timer = setTimeout(page.draw, 0);
  };
  page.draw = function () {
    if (page.isDragging()) return;   // drawn when it's dropped
    page.drawHeader();
    page.hideUnused();
    page.drawCards();
    widgets.forEach(function (draw) { draw(); });
    page.drawBar();
    page.record();
    page.drawUndo();
    page.sendSoon();
  };

  function findControls() {
    var elements = page.form.querySelectorAll('.section');
    clay.config.filter(function (item) { return item.type === 'section'; }).forEach(function (section, i) {
      page.sections[section.id] = { element: elements[i], items: section.items };
      section.items.forEach(function (item) {
        var key = item.messageKey;
        if (!key) return;
        page.configs[key] = item;
        page.sectionOf[key] = section.id;
        page.boxes[key] = clay.getItemByMessageKey(key).$element[0];
      });
    });
  }

  function listen() {
    page.form.addEventListener('change', function () {
      page.isTyping = false;
      page.redraw();
    });
    page.form.addEventListener('input', function (event) {
      page.isTyping = event.target.tagName === 'INPUT' && !/checkbox|radio|range/.test(event.target.type);
      page.redraw();
    });
    document.addEventListener('click', function (event) {
      if (page.hasJustDropped()) return;   // the end of a drag, not a tap
      if (page.isShade(event.target)) {
        page.actions.close();
        return;
      }
      var button = event.target;
      while (button && button.getAttribute && !button.getAttribute('data-a')) button = button.parentNode;
      if (!button || !button.getAttribute || button.disabled) return;
      event.preventDefault();
      page.actions[button.getAttribute('data-a')](button.getAttribute('data-v'));
    });
    document.addEventListener('keydown', function (event) { if (event.key === 'Escape') page.actions.close(); });
  }

  function start() {
    page.form = document.getElementById('main-form');
    findControls();
    data.parts.forEach(function (part) { part(page); });
    listen();
    page.startPresets();
    page.draw();
    page.startLive();
    page.loadPictures();
  }

  clay.on(clay.EVENTS.AFTER_BUILD, function () {
    try { start(); } catch (error) { console.log('settings page: ' + error + ' ' + error.stack); }
  });
};
