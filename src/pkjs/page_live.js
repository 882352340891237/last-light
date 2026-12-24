// A part of the settings page (see page.js): sending each change to the watch as it's made.
//
// Newer Pebble apps let the page talk to the phone script while it's open (settings_page.js). Then every change is stored
// and sent right away, and there's no Save. In an older app, or when the script stops answering, Save does the work.
module.exports = function (page) {
  var OPEN_MS = 20 * 1000;   // how often to say that the page is still open. The script gives up after 45 seconds.
  var QUIET_MS = 1000, TOGETHER_MS = 400;
  var READING_MS = 2500;   // for a reading that was just picked to arrive

  var isLive = false, isSending = false, sentAt = 0, timer = 0;
  var watchState = '';   // 'sending', then 'ok' or 'failed' when the phone knows

  function canTalk() { return !!(window.Pebble && window.Pebble.sendMessage && window.Promise); }

  function ask(message) {
    return window.Pebble.sendMessage('pkjs', message).then(function (answer) {
      if (!answer || !answer.ok) throw new Error((answer && answer.error) || 'no answer');
      return answer;
    });
  }

  function goBackToSave() {
    if (!isLive) return;
    isLive = false;
    page.redraw();
  }

  function updateReadings(readings) {   // returns whether any changed
    var hasNews = false;
    (readings || []).forEach(function (reading) {
      var known = page.plugins[reading.value];
      if (!known || (known.sample === reading.sample && known.state === reading.state && known.label === reading.label)) return;
      ['sample', 'state', 'mark', 'label'].forEach(function (name) { known[name] = reading[name]; });
      hasNews = true;
      Object.keys(page.configs).filter(page.holdsItem).forEach(function (key) {
        page.options(key).forEach(function (option) { if (option.value === reading.value) option.label = reading.label; });
      });
    });
    return hasNews;
  }

  function sayOpen() {
    if (!canTalk() || document.hidden) return;
    ask({ type: 'open' }).then(function (answer) {
      var hasNews = updateReadings(answer.plugins);
      if (isLive && !hasNews) return;
      isLive = true;
      page.redraw();
    }, goBackToSave);
  }

  function hasUnsaved() { return page.presets.willSwitch() || page.presets.countUnsaved() > 0; }

  // isLeaving: the page may be gone in a moment, so this doesn't wait for the answer to the last one.
  function send(isLeaving) {
    var FIRST_READING = 200;
    clearTimeout(timer);
    if (!isLive || (isSending && !isLeaving) || !hasUnsaved()) return;
    page.presets.handOver();
    var sent = page.presets.unsaved();
    isSending = true;
    sentAt = Date.now();
    watchState = 'sending';
    ask({ type: 'settings', response: JSON.stringify(page.clay.serialize()) }).then(function (answer) {
      isSending = false;
      ['SAVE_WORK', 'SAVE_HOME'].forEach(function (key) {   // they did their work
        sent.shared[key] = false;
        if (page.value(key)) page.setQuietly(key, false);
      });
      page.presets.markStored(sent);
      var values = sent.presets[sent.active];
      if (Object.keys(values).some(function (key) { return page.holdsItem(key) && +values[key] >= FIRST_READING; })) setTimeout(sayOpen, READING_MS);
      if (answer.placeAsked) page.toast(answer.placeKnown ? 'This place is saved' : 'Not saved: your location isn\'t known yet');
      page.redraw();
    }, function () {
      isSending = false;
      goBackToSave();   // with everything that isn't stored yet
      page.redraw();
    });
  }

  // The first change goes at once, because the page may be closed right after it. Quick ones after it go together.
  page.sendSoon = function () {
    clearTimeout(timer);
    if (!isLive || isSending || page.isTyping || !hasUnsaved()) return;
    timer = setTimeout(function () { send(false); }, Date.now() - sentAt > QUIET_MS ? 0 : TOGETHER_MS);
  };

  page.isLive = function () { return isLive; };
  page.liveState = function () {
    if (!isLive) return '';
    if (watchState === 'sending') return '<i class="wait"></i>Sending to your watch';
    if (watchState === 'failed') return '<i class="wait"></i>Saved. Watch not connected';
    return '<i></i>Live on your watch';
  };

  page.actions.save = function () {
    isLive = false;
    page.presets.handOver();
    page.form.querySelector('button[type=submit]').click();
  };

  page.startLive = function () {
    if (!canTalk()) return;
    window.Pebble.addEventListener('message', function (event) {
      if (!event.data || event.data.type !== 'watch') return;
      watchState = event.data.ok ? 'ok' : 'failed';
      page.redraw();
    });
    window.Pebble.addEventListener('ready', sayOpen);
    sayOpen();
    setInterval(sayOpen, OPEN_MS);
    document.addEventListener('visibilitychange', function () {
      if (!document.hidden) {
        sayOpen();
        return;
      }
      page.isTyping = false;
      send(true);
    });
    window.addEventListener('pagehide', function () {
      page.isTyping = false;
      if (!isLive) return;
      send(true);
      ask({ type: 'closed' }).then(null, function () {});
      isLive = false;
    });
  };
};
