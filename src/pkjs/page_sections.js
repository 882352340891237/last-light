// A part of the settings page (see page.js): the sections under the cards. Clay makes one for each section in config.js;
// here those for the face are shared out over the cards and three groups of their own.
module.exports = function (page) {
  var form = page.form, sections = page.sections, first = sections.layout.element;

  // ---- Names and places

  var HEADINGS = { 'On the face': 'On the face, top to bottom', 'Full-screen views and how to open them': 'Views and controls' };
  [].forEach.call(form.querySelectorAll('.component-heading'), function (heading) {
    if (heading.parentNode !== form) return;
    var text = heading.textContent.trim();
    heading.querySelector('h4').textContent = HEADINGS[text] || text;
    if (text === 'Last Light') page.toggleClass(heading, 'll-off', true);
  });
  sections.about.element.querySelector('h4').textContent = 'Privacy and sources';
  [].forEach.call(sections.presets.element.querySelectorAll('.component-text'), function (element) {   // most changes need no Save here
    element.innerHTML = element.innerHTML.replace('is selected when you press Save', 'is selected');
  });

  function place(id, key) {
    sections[id].element.appendChild(page.boxes[key]);
    page.sectionOf[key] = id;
  }
  function addSection(id, title, keys) {
    sections[id] = { element: page.element('section', '<div class="component component-heading"><h4>' + title + '</h4></div>'), items: [] };
    form.insertBefore(sections[id].element, first);
    keys.forEach(function (key) { place(id, key); });
  }
  form.insertBefore(page.cardList, first);
  form.insertBefore(page.cardStash, first);
  form.insertBefore(page.element('component component-heading', '<h4>Whole face</h4>'), first);
  addSection('colours', 'Colours and icons', ['BOX_COL', 'BOX_INK', 'BOX_SUN', 'FACE_COL', 'FACE_INK', 'ICON_STYLE', 'GREY_LBL']);
  addSection('units', 'Units and formats', ['CLOCK24', 'UNITS', 'FEELS', 'TEMP_UNIT', 'WIND_UNIT', 'PRESS_UNIT', 'DAY_FMT', 'SECOND_TZ']);
  addSection('goals', 'Targets, countdown, holidays', ['STEP_GOAL', 'SLEEP_GOAL', 'HEALTH_CHART', 'CD_DATE', 'CD_NAME', 'HOL_MODE', 'HOL_PLACE']);

  // Settings that the cards have controls of their own for, or that only this page uses
  function hide(key) { page.toggleClass(page.boxes[key], 'll-off', true); }
  Object.keys(page.configs).filter(page.holdsItem).forEach(hide);
  ['POS_MAP', 'POS_TIME', 'ROW1', 'ROW2', 'ROW3', 'ROW4', 'ROW5', 'TLA', 'TLB', 'POP_ORDER', 'PRESET_ACTIVE', 'PRESET_SNAPS', 'RESET', 'PAGE_MINI'].forEach(hide);

  // The rest of config.js's sections for the face. A setting that nothing has placed yet, such as a new one, still shows
  // up in the group or section that belongs to its own.
  var LEFTOVERS_TO = { layout: 'colours', custom: 'colours', time: 'units', health: 'goals' }, LEFTOVERS_TO_MAP = { map: 'mapcol', pops: 'poplook' };
  function shareOut(id, add) {
    var section = sections[id];
    section.items.forEach(function (item) {
      var box = page.boxes[item.messageKey];
      if (box && section.element.contains(box) && !page.hasClass(box, 'll-off')) add(item.messageKey);
    });
    page.toggleClass(section.element, 'll-off', true);
    delete sections[id];
  }
  Object.keys(LEFTOVERS_TO).forEach(function (id) { shareOut(id, function (key) { place(LEFTOVERS_TO[id], key); }); });
  Object.keys(LEFTOVERS_TO_MAP).forEach(function (id) { shareOut(id, function (key) { page.addToGroup(LEFTOVERS_TO_MAP[id], key); }); });

  // Where undo says that a change was
  Object.keys(page.configs).forEach(function (key) {
    if (/^(ROW\d|CR\d\d|POS_MAP|POS_TIME|SUN_MID|TIDE_GRAPH|TIDE_HTS|STATUS_X)$/.test(key)) page.sectionOf[key] = 'rows';
    if (/^(MAP_ITEM\d|TLA|TLB|POP_ORDER|BIG_MAP|MAP_PROJ|BIG_STATUS)$/.test(key)) page.sectionOf[key] = 'M';
    if (/^(DATE_[LR]|TIME_SIZE|SECONDS|SECONDS_SIZE|AMPM_RIGHT)$/.test(key)) page.sectionOf[key] = 'T';
  });

  // ---- Controls that aren't for one setting

  function insertAfter(element, added) { return element.parentNode.insertBefore(added, element.nextSibling); }

  ['WROW2', 'WROW3'].forEach(function (key) {   // a row of your own can be changed on the world clocks too
    page.widget(insertAfter(page.boxes[key], page.element('')), function () {
      return page.isOwnRow(page.number(key)) ? page.ownRowHtml(page.number(key) - 10) : '';
    });
  });

  page.widget(insertAfter(sections.swipes.element.firstElementChild, page.element('control')), function () {   // laid out like the watch
    function choice(key, name) { return page.button('pick', key, { className: '' }, '<small>' + name + '</small>' + page.escape(page.withoutNotes(page.chosenLabel(key)))); }
    return '<h5>Tap or swipe</h5><div class="swipe-map"><span></span>' + choice('G_DOWN', '&#8595; Swipe down') + '<span></span>' + choice('G_RIGHT', '&#8594; Swipe right') +
      '<div class="middle">' + choice('G_TAPMAP', 'Tap the map') + choice('G_TAPTIME', 'Tap the time') + '</div>' + choice('G_LEFT', '&#8592; Swipe left') +
      '<span></span>' + choice('G_UP', '&#8593; Swipe up') + '<span></span></div><p>Swipe anywhere on the screen.</p>';
  });
  ['G_TAPMAP', 'G_TAPTIME', 'G_UP', 'G_DOWN', 'G_LEFT', 'G_RIGHT'].forEach(hide);

  page.widget(insertAfter(page.boxes.APP9, page.element('control')), function () {
    return '<div class="app-grid">' + page.range(1, 9).map(function (i) {
      return page.button('pick', 'APP' + i, { className: '', label: 'App ' + i }, page.value('APP' + i) ? page.escape(page.chosenLabel('APP' + i)) : '+');
    }).join('') + '</div>';
  });
  page.range(1, 9).forEach(function (i) { hide('APP' + i); });

  form.appendChild(page.element('ll-end', '<button type="button" class="reset" data-a="menu" data-v="reset">Reset to defaults</button>'));
  page.replaceControls();

  // ---- Settings that only matter with another one, and what only the app or only the face has

  var isApp = page.data.isApp;
  function onlyInApp() { return isApp; }
  function onlyOnFace() { return !isApp; }   // the app is open for a minute at most: the face chimes and buzzes
  function hasRow(kind) { return function () { return page.isRowUsed(kind); }; }
  function hasTypedPlace() { return page.number('LOC_MODE') > 0; }
  function hasSchedule() { return page.value('SCHED_ON'); }
  var SMALL_TIME = 2;
  function hasSmallMap() { return page.isSmallMap(page.mapMode()); }
  var IS_USED = {
    AMPM_RIGHT: function () { return !page.value('CLOCK24') && !page.number('SECONDS'); },   // the seconds decide its place
    SECONDS_SIZE: function () { return page.number('SECONDS') && page.number('TIME_SIZE') !== SMALL_TIME; },   // there they're in line
    BIG_STATUS: function () { return page.mapMode() > 0; },
    TLA: hasSmallMap, TLB: hasSmallMap,
    SUN_MID: hasRow(1), TIDE_GRAPH: hasRow(3), TIDE_HTS: hasRow(3), STATUS_X: hasRow(8),
    CLOUD_STYLE: function () { return page.value('CLOUDS'); },
    POP_BOX: function () { return !page.number('POP_STYLE'); },
    MAP_BORDER: function () { return !page.number('MAP_PROJ'); },
    LOC_LAT: hasTypedPlace, LOC_LON: hasTypedPlace,
    SAVE_WORK: hasSchedule, SAVE_HOME: hasSchedule,
    APP_START: onlyInApp, APP_QUIT: onlyInApp,
    VIEW_SECS: function () { return !isApp || !page.number('APP_QUIT'); },   // otherwise they close with the app
    HOUR_BUZZ: onlyOnFace, MOVE_BUZZ: onlyOnFace, CHIME_TUNE: onlyOnFace,
    CHIME_VOL: function () { return !isApp && page.number('CHIME_TUNE'); }
  };
  page.range(1, 4).forEach(function (rule) {   // a rule shows once the one before it is used
    var LAST_TIMED = 3;   // the kinds of rule after that go by place
    function kind(number) { return page.number('R' + number + '_WHEN'); }
    function isOffered() { return hasSchedule() && (rule === 1 || kind(rule - 1) || kind(rule)); }
    function isTimed() { return isOffered() && kind(rule) >= 1 && kind(rule) <= LAST_TIMED; }
    IS_USED['R' + rule + '_WHEN'] = isOffered;
    IS_USED['R' + rule + '_PRESET'] = function () { return isOffered() && kind(rule); };
    IS_USED['R' + rule + '_FROM'] = IS_USED['R' + rule + '_TO'] = isTimed;
  });
  page.hideUnused = function () {
    Object.keys(IS_USED).forEach(function (key) { page.toggleClass(page.boxes[key], 'll-hide', !IS_USED[key]()); });
    ['swipes', 'grid'].forEach(function (id) { page.toggleClass(sections[id].element, 'll-hide', !isApp); });
  };

  // ---- Headings: a line for each section, with what's set now

  function short(key) { return page.withoutNotes(page.chosenLabel(key)); }
  function joined(words) { return words.filter(Boolean).join(', '); }
  var SUMMARIES = {
    colours: function () { return joined([short('BOX_COL') + ' box', page.number('ICON_STYLE') ? 'flat icons' : '3D icons']); },
    units: function () { return joined([page.value('CLOCK24') ? '24-hour' : '12-hour', page.number('UNITS') ? 'US units' : 'metric']); },
    goals: function () { return page.value('STEP_GOAL') + ' steps, ' + page.value('SLEEP_GOAL') + ' hours'; },
    flick: function () { return short('FLICK1'); },
    swipes: function () { return ['G_UP', 'G_DOWN', 'G_LEFT', 'G_RIGHT'].map(short).join(', '); },
    world: function () {
      return joined(page.range(1, 6).map(function (i) { return page.value('WORLD' + i) ? short('WORLD' + i).split(',')[0] : ''; }));
    },
    grid: function () {
      var count = page.range(1, 9).filter(function (i) { return page.value('APP' + i); }).length;
      return count ? count + ' of 9 chosen' : 'Your first nine apps';
    },
    presets: function () { return hasSchedule() ? 'Switching on a schedule' : 'Schedule off'; },
    location: function () { return page.chosenLabel('LOC_MODE'); },
    vibes: function () {
      return joined([page.value('VIBE_BT') && 'Phone connection', !isApp && (page.number('HOUR_BUZZ') || page.number('CHIME_TUNE')) && 'chime',
        !isApp && page.number('MOVE_BUZZ') && 'time to move']) || 'Off';
    }
  };
  Object.keys(sections).forEach(function (id) {
    var section = sections[id];
    if (section.isCard || !section.element) return;
    var heading = section.element.firstElementChild;
    section.title = heading.textContent.trim();
    page.widget(heading, function () {
      return page.button('fold', id, { className: 'll-head', isOpen: page.openId === id },
        page.escape(section.title) + (SUMMARIES[id] ? '<small>' + page.escape(SUMMARIES[id]()) + '</small>' : ''));
    });
  });

  // ---- Opening one

  page.markOpen = function (id) {   // closes the one that was open; '' for none
    if (page.openId) page.toggleClass(sections[page.openId].element, 'll-open', false);
    page.openId = id;
    if (id) page.toggleClass(sections[id].element, 'll-open', true);
  };

  page.openSection = function (id, target) {   // target: a setting, or the id of a part of the page, to bring into view
    var GAP = 3;
    page.markOpen(id);
    page.openGroupOf(target);
    page.draw();
    if (!id) return;
    var box = page.boxes[target], element = (box && box.offsetHeight ? box : target && document.getElementById(target)) || sections[id].element;
    var place = element.getBoundingClientRect(), top = getComputedStyle(page.header).position === 'static' ? 0 : page.header.offsetHeight;
    // Only when it's out of view: the list shouldn't jump under a finger.
    if (place.top < top || place.bottom > window.innerHeight - page.barHeight()) window.scrollTo(0, place.top + window.pageYOffset - top - GAP);
  };
  page.actions.fold = function (id) { page.openSection(page.openId === id ? '' : id); };
  page.actions.go = function (target) {   // "section" or "section:setting"
    var parts = target.split(':');
    if (page.isEmptyCard(parts[0])) page.actions.row(+parts[0] + 1);
    else page.openSection(parts[0], parts[1]);
  };
};
