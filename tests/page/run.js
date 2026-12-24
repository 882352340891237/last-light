// Tests for the settings page, in a real browser. Needs node_modules and Playwright with Chromium.
//
//   node tests/page/run.js                    what it must do (behaviour.js)
//   node tests/page/run.js --against FOLDER   also goes all over the page (tour.js), and compares every picture and
//                                             everything it stores with the version in FOLDER, another checkout
'use strict';
const fs = require('fs');
const path = require('path');
const { openPage } = require('./open_page');
const behaviour = require('./behaviour');
const tours = require('./tour');
const { plugin, HOME_PLUGIN } = require('../phone/scenarios');

const PICTURES = path.join(__dirname, '../../build/page-tests');

function loadPlaywright() {
  try { return require('playwright'); } catch (error) {
    console.log('page: skipped, Playwright isn\'t installed (npm install playwright)');
    return process.exit(0);
  }
}

async function inParallel(jobs, workers) {
  const results = [];
  let next = 0;
  await Promise.all(Array.from({ length: workers }, async () => {
    while (next < jobs.length) { const number = next++; results[number] = await jobs[number](); }
  }));
  return results;
}

async function takeTour(browser, tour, root) {   // [{title, picture, stored}]
  const options = Object.assign({ root }, tour.open);
  if (options.plugins) options.pebble = plugin(HOME_PLUGIN).pebble;
  const test = await openPage(browser, options), stops = [];
  await tour.run(test, async (title) => {
    await test.settle(150);
    stops.push({ title: tour.name + ', ' + title, picture: await test.page.screenshot({ animations: 'disabled', fullPage: title.startsWith('section') }), stored: test.phone.store['clay-settings'] + test.phone.store['ll-presets'] });
  });
  stops.push({ title: tour.name + ', problems', picture: Buffer.from(''), stored: test.problems.join('\n') });
  await test.close();
  return stops;
}

async function compare(browser, folder) {
  fs.mkdirSync(PICTURES, { recursive: true });
  let count = 0, changed = 0;
  const pairs = await inParallel(tours.map((tour) => async () => [await takeTour(browser, tour, folder), await takeTour(browser, tour)]), 4);
  pairs.forEach(([before, after]) => after.forEach((stop, i) => {
    count++;
    const isSamePicture = stop.picture.equals(before[i].picture);
    if (isSamePicture && stop.stored === before[i].stored) return;
    changed++;
    console.log('CHANGED ' + stop.title + (isSamePicture ? ': ' + stop.stored + '\n was ' + before[i].stored : ''));
    fs.writeFileSync(path.join(PICTURES, stop.title + '.png'), stop.picture);
    fs.writeFileSync(path.join(PICTURES, stop.title + ' before.png'), before[i].picture);
  }));
  console.log('page tour: ' + count + ' stops, ' + changed + ' changed');
  return changed;
}

async function main() {
  const browser = await loadPlaywright().chromium.launch();
  const names = Object.keys(behaviour);
  const results = await inParallel(names.map((name) => async () => {
    const test = await openPage(browser, behaviour[name].open);
    try {
      await behaviour[name].run(test);
      if (test.problems.length) throw new Error('the page says ' + test.problems.join('\n'));
      return 0;
    } catch (error) {
      console.log('FAILED ' + name + '\n' + error.stack);
      return 1;
    } finally { await test.close(); }
  }), 4);
  let failed = results.reduce((sum, one) => sum + one, 0);
  console.log('page: ' + names.length + ' tests, ' + failed + ' failed');
  const against = process.argv.indexOf('--against');
  if (against > 0) failed += await compare(browser, path.resolve(process.argv[against + 1]));
  await browser.close();
  process.exit(failed ? 1 : 0);
}

main();
