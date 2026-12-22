// Runs inside the settings page (Clay turns it into text, so it must not use anything from outside itself).
// Each section's heading folds the section open and closed, so the long page reads as a short list of
// section names. Every section starts closed.
module.exports = function () {
  var clay = this;
  clay.on(clay.EVENTS.AFTER_BUILD, function () {
    var css = document.createElement('style');
    css.textContent = '.ll-fold > .component-heading:first-child { cursor: pointer; }' +
      '.ll-fold > .component-heading:first-child > *:after { content: "  \\25BE"; font-size: 0.8em; color: #ff4700; }' +
      '.ll-fold.ll-closed > .component-heading:first-child > *:after { content: "  \\25B8"; }' +
      '.ll-fold.ll-closed > *:not(:first-child) { display: none !important; }';
    document.head.appendChild(css);
    var secs = document.querySelectorAll('.section');
    for (var i = 0; i < secs.length; i++) {
      var sec = secs[i], head = sec.firstElementChild;
      if (!head || head.className.indexOf('component-heading') < 0) continue;
      sec.className += ' ll-fold ll-closed';
      head.addEventListener('click', (function (s) {
        return function () { s.className = s.className.indexOf('ll-closed') < 0 ? s.className + ' ll-closed' : s.className.replace(' ll-closed', ''); };
      })(sec));
    }
  });
};
