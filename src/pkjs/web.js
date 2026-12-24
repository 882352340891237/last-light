// Downloads a text. Calls done(text), or failed(reason) also when done() throws, as it does on an error page that
// should have been JSON.
function getText(url, done, failed) {
  var request = new XMLHttpRequest();
  request.onload = function () {
    if (request.status !== 200) {
      failed('HTTP ' + request.status);
      return;
    }
    try { done(request.responseText); } catch (error) { failed('bad reply: ' + error); }
  };
  request.onerror = function () { failed('network'); };
  request.ontimeout = function () { failed('timeout'); };
  request.timeout = 30000;
  request.open('GET', url);
  request.send();
}

module.exports = { getText: getText };
