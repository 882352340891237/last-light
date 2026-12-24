// Tests for the settings page, in a real browser. Needs one `pebble build`, which unpacks Clay, and Playwright with Chromium.
//
//   node tests/page/run.js                    what it must do (behaviour.js)
//   node tests/page/run.js --against FOLDER   also goes all over the page (tour.js), and compares every picture and
//                                             everything it stores with the version in FOLDER, another checkout
'use strict';
const fs = require('fs');
const path = require('path');
const { openPage } = require('./open_page');
const behaviour = require('./behaviour');
const checkFaceRules = require('./face_rules');
const tours = require('./tour');
const { plugin, HOME_PLUGIN } = require('../phone/scenarios');

const SKIPPED = 77;   // the usual exit code for it; run_all.js knows it too
const PICTURES = path.join(__dirname, '../../build/page-tests');

function loadPlaywright() {
  try { return require('playwright'); } catch (error) {
    console.log('page: skipped, Playwright isn\'t installed (npm install playwright)');
    return process.exit(SKIPPED);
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

// Whether two PNGs show the same. The browser may draw a rounded corner a shade differently from one run to the next.
async function looksSame(page, before, after) {
  if (before.equals(after)) return true;
  if (!before.length || !after.length) return false;
  return page.evaluate(async (pictures) => {
    const NOISE = 24;   // of 255; the watch's own colours are further apart than that
    const [one, other] = await Promise.all(pictures.map(async (picture) => {
      const image = new Image();
      image.src = 'data:image/png;base64,' + picture;
      await image.decode();
      const canvas = new OffscreenCanvas(image.width, image.height), context = canvas.getContext('2d');
      context.drawImage(image, 0, 0);
      return context.getImageData(0, 0, image.width, image.height);
    }));
    return one.width === other.width && one.height === other.height && one.data.every((value, i) => Math.abs(value - other.data[i]) <= NOISE);
  }, [before.toString('base64'), after.toString('base64')]);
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
  const viewer = await browser.newPage();
  let count = 0, changed = 0;
  const pairs = await inParallel(tours.map((tour) => async () => [await takeTour(browser, tour, folder), await takeTour(browser, tour)]), 4);
  for (const [before, after] of pairs) {
    for (const [i, stop] of after.entries()) {
      count++;
      const isSamePicture = await looksSame(viewer, before[i].picture, stop.picture);
      if (isSamePicture && stop.stored === before[i].stored) continue;
      changed++;
      console.log('CHANGED ' + stop.title + (isSamePicture ? ': ' + stop.stored + '\n was ' + before[i].stored : ''));
      fs.writeFileSync(path.join(PICTURES, stop.title + '.png'), stop.picture);
      fs.writeFileSync(path.join(PICTURES, stop.title + ' before.png'), before[i].picture);
    }
  }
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
  try { console.log('page: ' + checkFaceRules() + ' faces have the same rows as on the watch'); } catch (error) {
    failed++;
    console.log('FAILED the rows are the same as on the watch\n' + error.stack);
  }
  const against = process.argv.indexOf('--against');
  if (against > 0) failed += await compare(browser, path.resolve(process.argv[against + 1]));
  await browser.close();
  process.exit(failed ? 1 : 0);
}

main();
