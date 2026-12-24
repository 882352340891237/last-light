// A part of the settings page (see page.js): dragging a card, a pop-up or an item of a row of your own with one finger,
// while the others make room. The arrows in each card do the same without dragging.
//
// Nothing is drawn again while something is dragged, or it would slip from under the finger.
module.exports = function (page) {
  var START_PX = 6;   // less than this is a tap
  var EDGE_PX = 24, FOOT_PX = 70, SCROLL_PX = 8;
  var drag = null, droppedAt = 0;

  page.isDragging = function () { return !!drag; };
  page.hasJustDropped = function () { return Date.now() - droppedAt < 80; };

  function isElement(node) { return !!node && node.nodeType === 1; }
  function closest(node, matches) {
    while (isElement(node) && !matches(node)) node = node.parentNode;
    return isElement(node) ? node : null;
  }
  function withClass(name) { return function (element) { return page.hasClass(element, name); }; }
  function moveTo(element, x, y) { element.style.transform = 'translate(' + x + 'px,' + y + 'px)'; }

  function start(event) {
    if (drag || (event.button && event.pointerType === 'mouse') || closest(event.target, withClass('chip-remove'))) return;
    var handle = closest(event.target, function (element) { return element.getAttribute('data-drag'); });
    if (!handle) return;
    var item = closest(handle, withClass('sort')), box = item.parentNode, card = item.getAttribute('data-card');
    if (card && page.openId) page.openSection('');   // open cards are too tall to drag past each other
    var items = [].filter.call(box.children, function (child) { return page.hasClass(child, 'sort') && child.offsetHeight; });
    drag = {
      pointer: event.pointerId, x: event.clientX, y: event.clientY, scroll: window.pageYOffset, box: box, card: card, item: item, items: items,
      places: items.map(function (each) { return each.getBoundingClientRect(); }),
      from: items.indexOf(item), to: items.indexOf(item),
      isSideways: box.getAttribute('data-list') === 'own', hasMoved: false
    };
    var place = drag.places[drag.from];
    if (card) drag.y = place.top + place.height / 2;   // closing the open card may have moved it
    if (handle.setPointerCapture) handle.setPointerCapture(event.pointerId);
  }

  function nearestPlace(x, y) {   // for an item moved that far from its own
    var from = drag.places[drag.from], best = 0, bestDistance = Infinity;
    drag.places.forEach(function (place, i) {
      var distance = Math.abs(place.left + place.width / 2 - from.left - from.width / 2 - x) + Math.abs(place.top + place.height / 2 - from.top - from.height / 2 - y);
      if (distance >= bestDistance) return;
      bestDistance = distance;
      best = i;
    });
    return best;
  }

  function move(event) {
    if (!drag || event.pointerId !== drag.pointer) return;
    var x = event.clientX - drag.x, y = event.clientY - drag.y;
    if (!drag.hasMoved) {
      if (Math.abs(x) + Math.abs(y) < START_PX) return;
      drag.hasMoved = true;
      page.toggleClass(drag.item, 'lifted', true);
      page.toggleClass(drag.box, 'sorting', true);
    }
    event.preventDefault();
    if (drag.isSideways) {
      y = 0;
    } else {   // at the header or the foot of the screen, bring more of the list into view
      if (event.clientY < page.header.getBoundingClientRect().bottom + EDGE_PX) window.scrollBy(0, -SCROLL_PX);
      if (event.clientY > window.innerHeight - FOOT_PX) window.scrollBy(0, SCROLL_PX);
      x = 0;
      y += window.pageYOffset - drag.scroll;
    }
    moveTo(drag.item, x, y);
    drag.to = nearestPlace(x, y);
    drag.items.forEach(function (item, i) {
      if (i === drag.from) return;
      var place = i;
      if (i > drag.from && i <= drag.to) place = i - 1;
      if (i < drag.from && i >= drag.to) place = i + 1;
      moveTo(item, drag.places[place].left - drag.places[i].left, drag.places[place].top - drag.places[i].top);
    });
  }

  function end(event) {
    var done = drag;
    if (!done || event.pointerId !== done.pointer) return;
    drag = null;
    done.items.forEach(function (item) { item.style.transform = ''; });
    page.toggleClass(done.item, 'lifted', false);
    page.toggleClass(done.box, 'sorting', false);
    if (done.hasMoved) droppedAt = Date.now();
    if (done.hasMoved && event.type === 'pointerup' && done.to !== done.from) page.dropInList(done.box, done.card, done.from, done.to);
    page.draw();
  }

  document.addEventListener('pointerdown', start);
  document.addEventListener('pointermove', move);
  document.addEventListener('pointerup', end);
  document.addEventListener('pointercancel', end);
  document.addEventListener('contextmenu', function (event) { if (drag) event.preventDefault(); });   // a long press on Android
};
