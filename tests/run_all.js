// All the tests, one after the other: npm test. Each also runs by itself, which is quicker while you work on one half.
'use strict';
const path = require('path');
const { spawnSync } = require('child_process');

const TESTS = [
  ['python3', 'tests/watch/run.py'],                   // every screen and calculation of the watch
  ['python3', 'tools/preview/build.py', '--check'],    // the settings page's drawing code is the one in src/c
  ['node', 'tests/phone/run.js'],                      // the phone script, with a made-up phone and watch
  ['node', 'tests/page/run.js']                        // the settings page, in a browser
];

const failed = TESTS.filter(([program, ...args]) => {
  return spawnSync(program, args, { cwd: path.join(__dirname, '..'), stdio: 'inherit' }).status !== 0;
});
failed.forEach((test) => console.log('FAILED: ' + test.join(' ')));
if (!failed.length) console.log('All tests passed.');
process.exit(failed.length ? 1 : 0);
