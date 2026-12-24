// Tests for the phone script (src/pkjs). They need one `pebble build` first: it unpacks Clay in node_modules.
//
//   node tests/phone/run.js            run everything
//   node tests/phone/run.js --accept   write expected.txt again, after reading what changed with git diff
'use strict';
const crypto = require('crypto');
const fs = require('fs');
const path = require('path');
const { scenarios } = require('./scenarios');
const EXPECTED = path.join(__dirname, 'expected.txt');

// Long lists of bytes are cut to their start, length and a hash, so the file stays readable.
function shorten(line) {
  return line.replace(/\[[-\d.,]{120,}\]/g, (list) =>
    list.slice(0, 60) + '... ' + list.split(',').length + ' numbers, ' + crypto.createHash('sha256').update(list).digest('hex').slice(0, 10) + ']')
    .replace(/(latitude|longitude)=[-\d.,]{200,}/g, (list) => list.slice(0, 60) + '... ' + crypto.createHash('sha256').update(list).digest('hex').slice(0, 10));
}

// The same line again right away becomes a count, and a long line seen before in the transcript only its start.
function condense(log) {
  const seen = new Set(), out = [];
  let previous = null, times = 1;
  log.map(shorten).forEach((line) => {
    if (line === previous) { out[out.length - 1] = out[out.length - 1].replace(/ \(\d+ times\)$/, '') + ' (' + (++times) + ' times)'; return; }
    previous = line; times = 1;
    out.push(line.length > 100 && seen.has(line) ? line.slice(0, 50) + '... same as before, ' + crypto.createHash('sha256').update(line).digest('hex').slice(0, 6) : line);
    seen.add(line);
  });
  return out;
}

const transcripts = Object.keys(scenarios).map((name) => '== ' + name + '\n' + condense(scenarios[name]().log).join('\n') + '\n');
const text = transcripts.join('\n');
let failed = 0;
if (process.argv[2] === '--accept') {
  fs.writeFileSync(EXPECTED, text);
} else {
  const expected = fs.readFileSync(EXPECTED, 'utf8').split('\n');
  const got = text.split('\n');
  let title = '';
  for (let i = 0; i < Math.max(got.length, expected.length); i++) {
    if ((expected[i] || '').startsWith('== ')) title = expected[i].slice(3);
    if (got[i] === expected[i]) continue;
    failed++;
    console.log('CHANGED ' + title + ' (line ' + (i + 1) + ')\n  expected ' + expected[i] + '\n  got      ' + got[i]);
    break;
  }
}
const behaviour = require('./behaviour');
Object.keys(behaviour).forEach((name) => {
  try { behaviour[name](); } catch (error) { failed++; console.log('FAILED ' + name + '\n' + error.stack); }
});
console.log('phone: ' + transcripts.length + ' transcripts, ' + Object.keys(behaviour).length + ' tests, ' + failed + ' failed');
process.exit(failed ? 1 : 0);
