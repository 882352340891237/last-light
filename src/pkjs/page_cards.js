// A part of the settings page (see page.js): the parts of the face as cards, in the order that they have on the watch. A
// card opens on the settings of its part: the map and what's around it, the time, or a row and its items.
module.exports = function (page) {
  var OWN_ROW_ITEMS = 4, MOST_POPUPS = 8, FIRST_AUTOMATIC_ORDER = 4;   // POP_ORDER
  var ROW_SETTINGS = { 1: ['SUN_MID'], 3: ['TIDE_GRAPH', 'TIDE_HTS'], 8: ['STATUS_X'] };   // by kind of row
  var ROW_LINKS = {   // settings of a kind of row that other things use too: [section, text]
    1: ['units', 'Second time and units'], 2: ['units', 'Units and feels-like temperature'], 4: ['goals', 'Steps and sleep targets']
  };
  var cards = {}, list = page.element('ll-list'), stash = page.element('ll-off');   // stash: settings of a row that isn't open
  var groups = {}, groupOf = {};   // the parts of the map's card that open by themselves

  ['M', 'T', '0', '1', '2', '3', '4'].forEach(function (part) {
    var card = cards[part] = page.element('section card sort', '<div class="card-head"><div class="card-body"></div><span class="handle" data-drag="1"></span></div>');
    card.setAttribute('data-card', part);
    page.sections[part] = { element: card, items: [], isCard: true };
    list.appendChild(card);
  });
  page.sections.M.title = 'Map';
  page.sections.T.title = 'Time and date';
  page.sections.rows = { title: 'Rows' };

  function rowKey(part) { return 'ROW' + (+part + 1); }
  function isRow(part) { return /^\d$/.test(part); }
  function addPart(card, draw) { return page.widget(card.appendChild(page.element('')), draw); }

  page.linkHtml = function (target, title, summary) {
    return page.button('go', target, { className: 'link' }, title + '<small>' + page.escape(summary || '') + '</small>');
  };

  // ---- The order

  function visibleCards() { return page.faceOrder().filter(function (part) { return !page.hasClass(cards[part], 'll-hide'); }); }

  function setOrder(order) {   // the rows get new numbers from top to bottom
    var kinds = page.range(0, 4).map(function (row) { return page.value(rowKey(row)); }), open = page.openId;
    order.filter(isRow).forEach(function (part, number) {
      if (part === page.openId) open = String(number);
      page.setQuietly(rowKey(number), kinds[part]);
    });
    page.setQuietly('POS_MAP', String(order.indexOf('M')));
    page.setQuietly('POS_TIME', String(order.indexOf('T')));
    if (open !== page.openId) page.markOpen(open);
    page.redraw();
  }

  page.moveCard = function (part, place) {   // place: among the cards that show
    var order = page.faceOrder(), other = visibleCards()[place];
    if (other === undefined || other === part) return;
    var index = order.indexOf(other);
    order.splice(order.indexOf(part), 1);
    order.splice(index, 0, part);
    setOrder(order);
  };
  page.actions.cardmove = function (target) {   // "part:place"
    var parts = target.split(':');
    page.moveCard(parts[0], +parts[1]);
  };

  function arrows(part) {
    var visible = visibleCards(), place = visible.indexOf(part);
    return page.button('cardmove', part + ':' + (place - 1), { className: 'step', label: 'Move up', isDisabled: place <= 0 }, '&#8593;') +
      page.button('cardmove', part + ':' + (place + 1), { className: 'step', label: 'Move down', isDisabled: place >= visible.length - 1 }, '&#8595;');
  }
  function addArrows(card, part) {
    addPart(card, function () { return '<div class="control inline"><h5>Place on the face</h5><div class="actions">' + arrows(part) + '</div></div>'; });
  }

  page.drawCards = function () {
    var order = page.faceOrder(), rows = page.faceRows(), focused = document.activeElement;
    rows.forEach(function (row, number) {
      var card = cards[number], isEmpty = !page.number(rowKey(number)) && !row.isForced;
      page.toggleClass(card, 'll-open', page.openId === String(number) && !isEmpty);
      page.toggleClass(card, 'none', isEmpty);
      page.toggleClass(card, 'dim', row.isOff && !isEmpty);
      page.toggleClass(card, 'll-hide', row.isAbsent || (row.isOff && isEmpty));
    });
    var shown = [].map.call(list.children, function (card) { return card.getAttribute('data-card'); });
    if (shown.join() !== order.join()) {
      order.forEach(function (part) { list.appendChild(cards[part]); });
      if (focused && list.contains(focused)) focused.focus();
    }
    Object.keys(ROW_SETTINGS).forEach(function (kind) {   // move into the open row, if it's of their kind
      var card = isRow(page.openId) && rows[page.openId].kind === +kind ? cards[page.openId] : null, target = card || stash;
      ROW_SETTINGS[kind].forEach(function (key) {
        var box = page.boxes[key];
        if (box.parentNode !== target) target.insertBefore(box, card ? card.lastChild : null);
      });
    });
  };

  // ---- Heads

  function cardPicture(width, picture) { return '<span class="card-picture" style="width:' + width + 'px">' + page.imageHtml(picture) + '</span>'; }

  function mapHead() {
    var mode = page.mapMode(), count = page.popups().length;
    var words = [['', 'big', 'huge', 'big Robinson'][mode], page.withoutNotes(page.chosenLabel('MAP_STYLE')).toLowerCase(),
      count ? count + (count === 1 ? ' pop-up' : ' pop-ups') : 'no pop-ups'].filter(Boolean).join(', ');
    return { title: 'Map', note: '<small>' + page.escape(words.charAt(0).toUpperCase() + words.slice(1)) + '</small>',
      picture: cardPicture(112, page.facePicture({ POS_MAP: '0' }, 0, 0, 200, page.mapHeight(mode) - 1)) };
  }
  function timeHead() {
    return { title: 'Time and date', note: '', picture: cardPicture(84, page.facePicture({ POS_TIME: '0', POS_MAP: '1' }, 0, 0, 200, page.timeHeight())) };
  }
  function rowHead(row) {
    return { title: page.rowName(row.kind), note: row.note ? '<small class="warning">' + row.note + '</small>' : '',
      picture: '<span class="card-picture strip">' + page.rowHtml(row.kind) + '</span>' };
  }

  Object.keys(cards).forEach(function (part) {
    page.widget(cards[part].querySelector('.card-body'), function () {
      var row = page.faceRows()[part];
      if (row && !row.isForced && !page.number(rowKey(part))) return page.button('row', +part + 1, { className: 'll-head' }, '+ Add a row');
      var head = part === 'M' ? mapHead() : part === 'T' ? timeHead() : rowHead(row);
      return page.button('fold', part, { className: 'll-head', isOpen: page.openId === part }, '<b>' + page.escape(head.title) + head.note + '</b>' + head.picture);
    });
  });

  // ---- Rows

  function ownItems(number) { return page.range(1, OWN_ROW_ITEMS).map(function (i) { return page.number('CR' + number + i); }).filter(Boolean); }
  function setOwnItems(number, items) { page.range(1, OWN_ROW_ITEMS).forEach(function (i) { page.set('CR' + number + i, items[i - 1] || 0); }); }

  // The watch leaves out what doesn't fit: that's an item without which the row looks the same.
  function itemsWithoutRoom(number, items) {
    var kind = 10 + number, whole = page.rowPicture(kind, null);
    if (!whole || items.length < 2) return [];
    return items.filter(function (item, left) {
      var others = items.filter(function (each, i) { return i !== left; }), changes = {};
      page.range(1, OWN_ROW_ITEMS).forEach(function (i) { changes['CR' + number + i] = others[i - 1] || 0; });
      return page.rowPicture(kind, changes).source === whole.source;
    });
  }

  page.ownRowHtml = function (number) {
    var items = ownItems(number), left = itemsWithoutRoom(number, items);
    return '<div class="control own-row"><p>Items, left to right. Tap to change, drag to move.</p><div class="chips" data-list="own" data-row="' + number + '">' +
      items.map(function (item, i) {
        return '<span class="chip sort" data-drag="1">' + page.button('own', number + ':' + i, { className: 'chip-button', label: page.itemLabel(item) },
          '<span>' + page.itemHtml(item) + '</span><small>' + page.escape(page.shortItemName(item)) + '</small>') +
          page.button('owndel', number + ':' + i, { className: 'chip-remove', label: 'Remove ' + page.shortItemName(item) }, '&#215;') + '</span>';
      }).join('') + (items.length < OWN_ROW_ITEMS ? page.button('own', number + ':' + items.length, { className: 'add', label: 'Add an item' }, '+') : '') + '</div>' +
      (left.length ? '<p class="full">No room in this row for ' + page.escape(left.map(page.itemLabel).join(' or ')) + '.</p>' : '') + '</div>';
  };

  page.range(0, 3).forEach(function (number) {
    var part = String(number);
    addPart(cards[part], function () {
      if (page.openId !== part) return '';
      var row = page.faceRows()[number], picked = page.number(rowKey(number)), link = ROW_LINKS[row.kind], html = '';
      if (row.isForced) {
        html = '<div class="control"><p style="margin:0 0 8px">With a big map, battery, Bluetooth and heart rate take the last row.</p>' +
          (row.isPicked ? '' : page.button('set', 'BIG_STATUS:', { className: 'plain' }, picked ? 'Show ' + page.escape(page.rowName(picked)) + ' instead' : 'Leave the row empty instead')) + '</div>';
      } else if (page.isOwnRow(row.kind)) {
        html = page.ownRowHtml(row.kind - 10);
      }
      if (link) html += page.linkHtml(link[0], link[1]);
      if (row.isForced) return html + '<div class="control actions">' + arrows(part) + '</div>';
      return html + '<div class="control actions">' + page.button('row', number + 1, { className: 'plain' }, 'Show something else') + arrows(part) +
        page.button('rowdel', number + 1, { className: 'plain' }, 'Remove') + '</div>';
    });
  });

  page.actions.row = function (number) {
    page.choose('Row on the face', 'ROW' + number, page.value('ROW' + number), function (kind) {
      page.set('ROW' + number, kind);
      page.openSection(String(number - 1));
    });
  };
  page.actions.rowdel = function (number) {
    var name = page.rowName(page.number('ROW' + number));
    page.openSection('');
    page.set('ROW' + number, 0);
    page.toast(name + (name === 'My row' ? ' removed' : ' row removed'), true);
  };
  page.actions.own = function (target) {   // "row:item"
    var parts = target.split(':'), items = ownItems(parts[0]), index = +parts[1];
    page.choose(items[index] ? 'Change an item' : 'Add an item', 'CR11', items[index] || '', function (item) {
      items[index] = +item;
      setOwnItems(parts[0], items);
    });
  };
  page.actions.owndel = function (target) {
    var parts = target.split(':'), items = ownItems(parts[0]), removed = items.splice(+parts[1], 1)[0];
    setOwnItems(parts[0], items);
    page.toast(page.shortItemName(removed) + ' removed', true);
  };

  // ---- The map

  function setPopups(items) { page.range(1, MOST_POPUPS).forEach(function (i) { page.set('MAP_ITEM' + i, items[i - 1] || 0); }); }
  function hasOwnOrder() { return page.number('POP_ORDER') < FIRST_AUTOMATIC_ORDER; }   // the pop-ups fill the map in the order of the list

  addPart(cards.M, function () {
    if (page.openId !== 'M' || !page.isSmallMap(page.mapMode())) return '';
    var lines = [{ key: 'TLA', place: 'Top', y: 5 }, { key: 'TLB', place: 'Middle', y: 26 }, { key: '', place: 'Bottom', y: 46 }];
    return '<div class="control" id="ll-beside"><h5>Beside the map</h5><div class="items" style="margin:0">' + lines.map(function (line) {
      var picture = '<span class="item-picture" style="width:40px;padding:0">' + page.imageHtml(page.facePicture({ POS_MAP: '0' }, 0, line.y, 36, 19), true) + '</span>';
      if (!line.key) return '<div class="item"><span class="item-button">' + picture + '<span>Heart rate, always</span></span><span class="item-place">' + line.place + '</span></div>';
      return '<div class="item">' + page.button('pick', line.key, { className: 'item-button' },
        picture + '<span>' + page.escape(page.chosenLabel(line.key)) + '</span><span class="item-place more-arrow">' + line.place + '</span>') + '</div>';
    }).join('') + '</div></div>';
  });
  cards.M.appendChild(page.boxes.BIG_STATUS);

  addPart(cards.M, function () {
    if (page.openId !== 'M') return '';
    var items = page.popups(), face = page.facePicture(null, 0, 0, 200, 228), canDrag = hasOwnOrder() && items.length > 1;
    var placed = face && face.popups.map(function (popup) { return popup.item; });
    var html = '<div class="control" id="ll-pops"><h5>Pop-ups on the map</h5><div class="items" data-list="pops">' + items.map(function (item, i) {
      var hasRoom = !placed || placed.indexOf(item) >= 0;
      return '<div class="item sort">' + page.button('pop', i, { className: 'item-button' }, '<span class="item-picture">' + page.itemHtml(item) + '</span><span>' +
        page.escape(page.itemLabel(item)) + (hasRoom ? '' : '<small>No room on this map</small>') + '</span>') +
        page.button('popdel', i, { className: 'item-remove', label: 'Remove ' + page.itemLabel(item) }, '&#215;') + (canDrag ? '<span class="handle" data-drag="1"></span>' : '') + '</div>';
    }).join('') + '</div>' + (items.length < MOST_POPUPS ? page.button('pop', items.length, { className: 'add' }, '+ Add a pop-up') : '') + '</div>';
    if (items.length < 2) return html;
    return html + '<div class="control inline"><h5>Arrange</h5><div class="choices" role="group" aria-label="Arrange">' +
      page.button('arrange', FIRST_AUTOMATIC_ORDER, { className: '', isPressed: !hasOwnOrder() }, 'Automatic') +
      page.button('arrange', 0, { className: '', isPressed: hasOwnOrder() }, 'My order') + '</div></div>' +
      '<div class="control inline"><h5>Fill the map</h5>' +
      page.button('fill', '', { className: 'pick' }, page.escape(page.chosenLabel('POP_ORDER').replace(/^Smart/, 'Up the left, along the bottom, up the right'))) + '</div>';
  });
  ['BIG_MAP', 'MAP_PROJ'].forEach(function (key) { cards.M.appendChild(page.boxes[key]); });

  function addGroup(id, title, summary, keys) {
    var group = groups[id] = page.element('sub');
    addPart(cards.M, function () {
      return page.button('sub', id, { className: 'link', isOpen: page.hasClass(group, 'on') }, title + '<small>' + page.escape(summary()) + '</small>');
    });
    cards.M.appendChild(group);
    keys.forEach(function (key) { page.addToGroup(id, key); });
  }
  page.addToGroup = function (id, key) {
    groups[id].appendChild(page.boxes[key]);
    page.sectionOf[key] = 'M';
    groupOf[key] = id;
  };
  page.openGroupOf = function (key) { if (groupOf[key]) page.toggleClass(groups[groupOf[key]], 'on', true); };

  addGroup('mapcol', 'Colours, night, snow, clouds', function () { return page.withoutNotes(page.chosenLabel('MAP_STYLE')); },
    ['MAP_STYLE', 'NIGHT', 'CLOUDS', 'CLOUD_STYLE', 'SNOW', 'SEASONS', 'RELIEF', 'CROSS', 'TWILIGHT_LINE', 'MAP_BORDER', 'MAP_ROUND']);
  addGroup('poplook', 'Pop-up look', function () { return ['Black box', 'White, outlined', 'Black, outlined'][page.number('POP_STYLE')]; }, ['POP_STYLE', 'POP_BOX', 'POP_CORNER']);
  addArrows(cards.M, 'M');

  page.actions.sub = function (id) {
    page.toggleClass(groups[id], 'on', !page.hasClass(groups[id], 'on'));
    page.draw();
  };
  page.actions.pop = function (index) {
    var items = page.popups();
    page.choose('Map pop-up', 'MAP_ITEM1', items[index] || '', function (item) {
      items[index] = +item;
      setPopups(items.filter(Boolean));
    });
  };
  page.actions.popdel = function (index) {
    var items = page.popups(), removed = items.splice(+index, 1)[0];
    setPopups(items);
    page.toast(page.itemLabel(removed) + ' removed', true);
  };
  page.actions.arrange = function (order) { if (hasOwnOrder() !== (+order < FIRST_AUTOMATIC_ORDER)) page.set('POP_ORDER', order); };
  page.actions.fill = function () {
    var isOwn = hasOwnOrder();
    page.choose('Fill the map', 'POP_ORDER', page.value('POP_ORDER'), function (order) { page.set('POP_ORDER', order); },
      function (option) { return (+option.value < FIRST_AUTOMATIC_ORDER) === isOwn; });
  };

  // ---- The time

  ['TIME_SIZE', 'SECONDS', 'SECONDS_SIZE', 'AMPM_RIGHT', 'DATE_L', 'DATE_R'].forEach(function (key) { cards.T.appendChild(page.boxes[key]); });
  addPart(cards.T, function () {
    return page.linkHtml('colours:BOX_COL', 'Time box colours', page.withoutNotes(page.chosenLabel('BOX_COL'))) +
      page.linkHtml('units:CLOCK24', '12 or 24-hour time', page.value('CLOCK24') ? '24-hour' : '12-hour');
  });
  addArrows(cards.T, 'T');

  // ---- For the rest of the page

  page.cardList = list;
  page.cardStash = stash;
  Object.keys(ROW_SETTINGS).forEach(function (kind) { ROW_SETTINGS[kind].forEach(function (key) { stash.appendChild(page.boxes[key]); }); });
  page.isEmptyCard = function (part) { return !!cards[part] && page.hasClass(cards[part], 'none'); };

  page.dropInList = function (box, card, from, to) {   // the end of a drag; card: the one that moved, if it was a card
    if (card) {
      page.moveCard(card, to);
      return;
    }
    var isOwnRow = box.getAttribute('data-list') === 'own', row = box.getAttribute('data-row');
    var items = isOwnRow ? ownItems(row) : page.popups();
    items.splice(to, 0, items.splice(from, 1)[0]);
    if (isOwnRow) setOwnItems(row, items);
    else setPopups(items);
  };
};
