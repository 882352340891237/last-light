// Sends messages to the watch, one at a time: it refuses one that comes before it has taken the last.
var log = require('./store').log;

var MOST_TRIES = 4;
var RETRY_MS = 500;   // times the number of tries so far

var queue = [];
var isSending = false;

function sendNext() {
  if (isSending || !queue.length) return;
  isSending = true;
  var job = queue[0];
  function finish(hasArrived) {
    queue.shift();
    if (job.done) job.done(hasArrived);
    sendNext();
  }
  Pebble.sendAppMessage(job.message, function () {
    isSending = false;
    finish(true);
  }, function () {
    isSending = false;
    if (++job.tries < MOST_TRIES) {
      setTimeout(sendNext, RETRY_MS * job.tries);
      return;
    }
    log('message dropped after retries');
    finish(false);
  });
}

// done, if given, is called with whether it arrived.
function send(message, done) {
  queue.push({ message: message, done: done, tries: 0 });
  sendNext();
}

// The watch reads numbers of several bytes with the lowest first.
function int16Bytes(number) { return [number & 255, (number >> 8) & 255]; }
function int32Bytes(number) { return [number & 255, (number >>> 8) & 255, (number >>> 16) & 255, (number >>> 24) & 255]; }

// "Unknown" in a number of 16 bits (UNKNOWN in phone_data.h).
var UNKNOWN_INT16 = -32768;
function toInt16(value, scale) {
  if (value === null || !isFinite(value)) return UNKNOWN_INT16;
  return Math.max(-32000, Math.min(32000, Math.round(value * scale)));
}

module.exports = { send: send, int16Bytes: int16Bytes, int32Bytes: int32Bytes, toInt16: toInt16 };
