// A part of the settings page (see page.js): the watch, presets and buttons that stay at the top, and the bar with Save and
// the messages at the foot.
module.exports = function (page) {
  // Clay's extra rules for iPhones are stronger than this page's own.
  [document.documentElement, document.body].forEach(function (element) { element.className = element.className.replace(/platform-ios/, ''); });

  var style = document.createElement('style');
  style.textContent = page.data.style;
  document.body.appendChild(style);   // last in the page: the Pebble app moves Clay's style sheet, and later rules win

  function icon(attributes, shapes) { return '<svg viewBox="0 0 24 24" width="24" height="24" aria-hidden="true" ' + attributes + '>' + shapes + '</svg>'; }
  function turnArrow(transform) {
    return icon('fill="none" stroke="currentColor" stroke-width="2.4" stroke-linecap="round" stroke-linejoin="round"',
      '<path' + transform + ' d="M9 5 4 10l5 5M4 10h10a5 5 0 0 1 0 10h-3"/>');
  }
  var dots = icon('fill="currentColor"', '<circle cx="5" cy="12" r="2"/><circle cx="12" cy="12" r="2"/><circle cx="19" cy="12" r="2"/>');

  page.header = page.element('ll-watch', '<div class="screen"><div class="face"></div></div><div class="side">' +
    '<div class="ll-state" role="status"></div><div class="ll-tabs" role="group" aria-label="Preset"></div><div class="ll-tools">' +
    '<button type="button" data-a="undo" aria-label="Undo">' + turnArrow('') + '</button>' +
    '<button type="button" data-a="redo" aria-label="Redo">' + turnArrow(' transform="matrix(-1 0 0 1 24 0)"') + '</button>' +
    '<button type="button" data-a="menu" aria-label="Backup and reset">' + dots + '</button></div></div>');
  page.form.parentNode.insertBefore(page.header, page.form);

  page.drawHeader = function () {
    page.fill(page.header.querySelector('.face'), page.faceHtml());
    page.fill(page.header.querySelector('.ll-tabs'), page.presets.all.map(function (preset) {
      return page.button('preset', preset, { className: '', isPressed: preset === page.presets.active() }, page.escape(page.presets.nameOf(preset)));
    }).join(''));
    page.fill(page.header.querySelector('.ll-state'), page.undoNote() ? page.escape(page.undoNote()) : page.liveState());
  };

  // ---- The bar with Save, only while changes don't go to the watch by themselves

  var bar = page.element('ll-bar', '<span role="status"></span><button type="button" class="save" data-a="save">Save</button>');
  document.body.appendChild(bar);

  page.drawBar = function () {
    var count = page.presets.countUnsaved(), text = count ? count + (count === 1 ? ' change' : ' changes') + ' to save' : 'No changes';
    if (page.presets.willSwitch()) text += '. The watch will switch to ' + page.escape(page.presets.nameOf(page.presets.active()));
    page.fill(bar.querySelector('span'), text);
    page.toggleClass(bar, 'll-hide', page.isLive());
  };
  page.barHeight = function () { return page.isLive() ? 0 : bar.offsetHeight; };

  // ---- Short messages

  var TOAST_MS = 6000;
  var toast = page.element('toast', '<span role="status"></span><button type="button" class="plain" data-a="undo">Undo</button>'), toastTimer = 0;
  document.body.appendChild(toast);

  page.hideToast = function () { page.toggleClass(toast, 'on', false); };
  page.toast = function (text, hasUndo) {
    toast.querySelector('span').textContent = text;
    page.toggleClass(toast.querySelector('button'), 'll-hide', !hasUndo);
    page.toggleClass(toast, 'on', true);
    clearTimeout(toastTimer);
    toastTimer = setTimeout(page.hideToast, TOAST_MS);
  };

  // ---- The width. Some web views lay the page out wider than the screen: then it's kept, with what is fixed to it, as wide
  // as what shows.

  var widthStyle = document.createElement('style');
  document.body.appendChild(widthStyle);
  function fitWidth() {
    var root = document.documentElement, visible = window.visualViewport ? Math.floor(window.visualViewport.width) : 0;
    root.style.width = widthStyle.textContent = '';
    if (!visible || visible >= root.clientWidth - 1) return;
    root.style.width = visible + 'px';
    widthStyle.textContent = '.ll-bar,.shade{right:auto!important;width:' + visible + 'px}';
  }
  fitWidth();
  window.addEventListener('orientationchange', function () { setTimeout(fitWidth, 300); });   // once it has turned
};
