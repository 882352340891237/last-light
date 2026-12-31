// What the settings page must do. Run by run.js.
'use strict';
const assert = require('assert');

const SETTINGS = { DEFAULTS_V4: true, DEFAULTS_V6: true, DEFAULTS_V8: true, ROW1: '5', BIG_MAP: '1', MAP_ITEM1: '6', LOC_MODE: '1', LOC_LAT: '-51.69',
  LOC_LON: '-57.85', SCHED_ON: true, R1_WHEN: '0', PRESET_NAME2: 'Jos\u00e9 \u4e16 "x"', CD_NAME: 'TRIP', STEP_GOAL: 12000 };
const PRESETS = { active: 1, snaps: { 2: { ROW1: '9', NIGHT: '1', MAP_ROUND: false } }, places: { work: [-51.6, -57.8] } };
const saved = () => ({ 'clay-settings': JSON.stringify(SETTINGS), 'll-presets': JSON.stringify(PRESETS) });

const STATE = '.ll-state', BAR = '.ll-bar', TOAST = '.toast.on span';
const waitForText = (test, selector, text) => test.page.waitForFunction(([css, wanted]) => document.querySelector(css).innerText.trim() === wanted, [selector, text]);
const textOf = (test, selector) => test.page.evaluate((css) => {
  const element = document.querySelector(css);
  return element && element.offsetHeight ? element.innerText.replace(/\s+/g, ' ').trim() : '';
}, selector);
const isDisabled = (test, action) => test.page.evaluate((name) => document.querySelector('.ll-watch [data-a=' + name + ']').disabled, action);
const chosen = (test, key) => test.page.evaluate((name) => {   // the value of a setting that's shown as buttons
  const button = [...document.querySelectorAll('[data-a=set][aria-pressed=true]')].find((each) => each.dataset.v.startsWith(name + ':'));
  return button && button.dataset.v.split(':')[1];
}, key);
const cards = (test) => test.page.evaluate(() => [...document.querySelectorAll('.ll-list > .card')].filter((card) => card.offsetHeight)
  .map((card) => (card.querySelector('b') || card.querySelector('.ll-head')).firstChild.textContent).join(', '));
const rows = (test) => [1, 2, 3, 4].map((i) => test.settings()['ROW' + i]).join();
const list = (test, prefix, count) => Array.from({ length: count }, (_, i) => test.settings()[prefix + (i + 1)]).join();
const tick = (test, label) => test.page.evaluate((text) => {
  [...document.querySelectorAll('.component-toggle')].find((toggle) => toggle.textContent.includes(text)).querySelector('input').click();
}, label);
const decode = (code) => { const backup = require('../../src/pkjs/backup'); return backup.makeCodec(backup.table).decode(code); };
const SENT = 700;   // ms: long enough for a change to reach the phone

module.exports = {
  'an older Pebble app: undo, redo, then Save': { open: { bridge: false, store: saved() }, async run(test) {
    assert.match(await textOf(test, BAR), /No changes Save/);
    assert.ok(await isDisabled(test, 'undo') && await isDisabled(test, 'redo'));
    await test.press('fold', 'M');
    const before = await chosen(test, 'NIGHT');
    await test.press('set', 'NIGHT:3');
    await test.press('set', 'NIGHT:2');
    await test.press('undo');
    assert.strictEqual(await chosen(test, 'NIGHT'), '3');
    assert.match(await textOf(test, STATE), /^Undone: Map/);
    await test.press('undo');
    assert.strictEqual(await chosen(test, 'NIGHT'), before);
    assert.ok(await isDisabled(test, 'undo'));
    await test.press('redo');
    await test.press('redo');
    assert.strictEqual(await chosen(test, 'NIGHT'), '2');
    await test.press('undo');
    await test.press('set', 'MAP_STYLE:1');
    assert.ok(await isDisabled(test, 'redo'), 'a new change ends redo');
    await test.press('preset', '2');
    await test.press('set', 'NIGHT:2');
    await test.press('preset', '4');
    await test.press('preset', '1');
    await test.press('undo');                                        // goes to the preset where the change was
    assert.match(await textOf(test, '.ll-tabs [aria-pressed=true]'), /^Jos/);
    assert.strictEqual(await chosen(test, 'NIGHT'), '1');
    await test.press('redo');
    await test.press('preset', '1');
    await test.press('fold', 'presets');
    const name = '.ll-open input:not([type=checkbox]):not([type=time]):visible >> nth=0';
    await test.page.fill(name, 'Homebody');
    await test.page.evaluate(() => document.activeElement.blur());
    await test.settle();
    await test.press('undo');
    assert.strictEqual(await test.page.inputValue(name), 'Main', 'typing a word is one step');
    await test.save();
    const settings = test.settings(), presets = test.presets();
    assert.deepStrictEqual([settings.NIGHT, settings.MAP_STYLE, settings.ROW1, settings.PRESET_NAME1], ['3', '1', '5', 'Main']);
    assert.strictEqual(presets.snaps[2].NIGHT, '2');
    assert.ok(!presets.snaps[4], 'a preset that was only looked at is not stored');
  } },
  'backup codes: made, refused when damaged, restored, undone': { open: { store: saved() }, async run(test) {
    const mine = '.backup textarea >> nth=0', paste = '.backup textarea >> nth=1';
    await test.press('menu');
    const code = await test.page.inputValue(mine);
    assert.ok(!/51\.69|57\.85/.test(Buffer.from(code.slice(4).replace(/-/g, '+').replace(/_/g, '/'), 'base64').toString()), 'coordinates stay out of it');
    for (const bad of ['', code.slice(0, -3), code.replace(/.$/, '!'), code.slice(0, 40) + 'x' + code.slice(41), 'LL1-abcdefgh']) {
      await test.page.fill(paste, bad);
      await test.press('restore');
      assert.ok(await test.page.$('.backup .bad'), 'refuses ' + bad.slice(-12));
    }
    await test.press('close');
    await test.press('fold', 'M');
    await test.press('set', 'NIGHT:0');
    await test.press('menu');
    await test.page.fill(paste, 'My code:\n ' + code.slice(0, 50) + '\n' + code.slice(50) + '\n');
    await test.press('restore');
    await test.settle(SENT);
    assert.strictEqual(await test.page.$('.sheet'), null);
    assert.deepStrictEqual([test.settings().NIGHT, test.settings().LOC_LAT, test.presets().snaps[2].NIGHT], ['4', '-51.69', '1']);
    await test.press('menu');
    const again = decode(await test.page.inputValue(mine)), once = decode(code);
    assert.deepStrictEqual([again.shared, again.presets[1], again.presets[2]], [once.shared, once.presets[1], once.presets[2]]);
    await test.press('close');
    await test.press('undo');
    await test.settle(SENT);
    assert.strictEqual(test.settings().NIGHT, '0');
  } },
  'changes go to the watch as they are made': { open: { store: saved() }, async run(test) {
    const sentSince = (count) => test.phone.messages().slice(count).filter((message) => !message.PLUGS);
    assert.strictEqual(await textOf(test, STATE), 'Live on your watch');
    assert.strictEqual(await textOf(test, BAR), '');
    await test.press('fold', 'M');
    await test.press('set', 'NIGHT:3');
    await test.settle(SENT);
    assert.strictEqual(test.settings().NIGHT, '3');
    let count = test.phone.messages().length;
    await test.press('set', 'NIGHT:2');
    await test.settle(SENT);
    assert.deepStrictEqual(sentSince(count), [{ NIGHT: 2 }]);
    count = test.phone.messages().length;
    for (let i = 0; i < 8; i++) await test.press('step', 'STEP_GOAL:1');
    await test.settle(SENT);
    assert.ok(sentSince(count).length <= 3, 'quick taps are sent together');
    await test.press('undo');
    await test.settle(SENT);
    assert.strictEqual(+test.settings().STEP_GOAL, 15500);
    await test.press('preset', '2');
    await test.settle(SENT);
    assert.deepStrictEqual([test.settings().ROW1, test.presets().active, test.presets().snaps[1].NIGHT], ['9', 2, '2']);
    await test.press('preset', '1');
    await test.settle(SENT);
    assert.deepStrictEqual([test.settings().ROW1, test.presets().places.work], ['5', [-51.6, -57.8]]);
    test.phone.watchAway = true;
    await test.press('set', 'MAP_STYLE:1');
    await test.settle(SENT);
    test.phone.advance(10);
    await test.settle();
    await waitForText(test, STATE, 'Saved. Watch not connected');   // once "Undone" has gone
    test.phone.watchAway = false;
    count = test.phone.messages().length;
    test.phone.askPage({ type: 'open' });
    await test.settle();
    assert.ok(sentSince(count).some((message) => message.MAP_STYLE === 1));
    assert.strictEqual(await textOf(test, STATE), 'Live on your watch');
    await test.press('fold', 'presets');
    await tick(test, 'as work');
    await test.settle(SENT);
    assert.strictEqual(await textOf(test, TOAST), 'This place is saved');
    assert.strictEqual(test.presets().places.work[0], -51.69);
    test.phone.isScriptGone = true;                                  // Save comes back when the phone script stops answering
    await test.press('fold', 'M');
    await test.press('set', 'MAP_STYLE:0');
    await test.settle(SENT);
    assert.match(await textOf(test, BAR), /1 change to save Save/);
    test.phone.isScriptGone = false;
    await test.save();
    assert.strictEqual(test.settings().MAP_STYLE, '0');
  } },
  'leaving straight after a change keeps it': { open: { store: saved() }, async run(test) {
    await test.press('fold', 'M');
    await test.page.evaluate(() => document.querySelector('[data-v="NIGHT:3"]').click());
    await test.settle(40);
    await test.page.evaluate(() => document.querySelector('[data-v="NIGHT:2"]').click());
    await test.settle(5);
    await test.page.evaluate(() => window.dispatchEvent(new Event('pagehide')));
    await test.settle(300);
    assert.strictEqual(test.settings().NIGHT, '2');
    assert.ok(test.said.some((message) => message.type === 'closed'));
  } },
  'leaving while a change is on its way keeps the next one': { open: { store: saved() }, async run(test) {
    await test.press('fold', 'M');
    test.phone.answerDelay = 300;                                    // ms, as on a slow phone
    await test.press('set', 'NIGHT:3');
    await test.press('set', 'NIGHT:2');
    await test.page.evaluate(() => window.dispatchEvent(new Event('pagehide')));
    await test.settle(500);
    assert.strictEqual(test.settings().NIGHT, '2');
  } },
  'the app has one closing time, and a second one for views only when it stays open': { open: { app: true }, async run(test) {
    const isShown = (label) => test.page.evaluate((text) => [...document.querySelectorAll('.component')].some((box) => {
      return !box.closest('.ll-hide') && !box.classList.contains('ll-hide') && box.textContent.includes(text);
    }), label);
    assert.deepStrictEqual([await isShown('Close the app after'), await isShown('Views stay open for')], [true, false]);
    assert.ok(!await isShown('AM/PM on the right'));
    await tick(test, '24-hour time');
    await test.settle();
    assert.ok(await isShown('AM/PM on the right'));
    await test.page.evaluate((text) => {
      const box = [...document.querySelectorAll('.component-select')].find((each) => each.textContent.includes(text)), select = box.querySelector('select');
      select.value = '0';
      select.dispatchEvent(new Event('change', { bubbles: true }));
    }, 'Close the app after');
    await test.settle();
    assert.ok(await isShown('Views stay open for'));
  } },
  'dragging the parts of the face': { open: {}, async run(test) {
    const handle = '.card .handle', start = 'Map, Sun, Time and date, Tides, Weather, Health';
    assert.strictEqual(await cards(test), start);
    await test.drag(await test.middle(handle, 3), await test.middle(handle, 1));
    await test.settle(SENT);
    assert.strictEqual(await cards(test), 'Map, Tides, Sun, Time and date, Weather, Health');
    assert.deepStrictEqual([rows(test), test.settings().POS_TIME], ['3,1,2,4', '3']);
    await test.drag(await test.middle(handle, 0), await test.middle(handle, 5));
    const moved = await cards(test);
    assert.strictEqual(moved, 'Tides, Sun, Time and date, Weather, Health, Map');
    await test.drag(await test.middle(handle, 2), await test.middle(handle, 0), 'touchCancel');
    assert.strictEqual(await cards(test), moved);
    await test.press('undo');
    await test.press('undo');
    await test.settle(SENT);
    assert.deepStrictEqual([await cards(test), rows(test)], [start, '1,3,2,4']);
    await test.press('fold', '2');
    await test.press('cardmove', '2:5');
    await test.settle(SENT);
    assert.strictEqual(rows(test), '1,3,4,2');
    assert.strictEqual(await textOf(test, '.card.ll-open b'), 'Weather', 'it stays open where it went');
  } },
  'a row of your own': { open: {}, async run(test) {
    const items = () => list(test, 'CR1', 4);
    await test.press('fold', '1');
    await test.press('row', '2');
    await test.press('choose', '11');
    await test.settle(SENT);
    assert.strictEqual(rows(test), '1,11,2,4');
    const [a, b, c, d] = items().split(',');
    await test.page.evaluate(() => window.scrollTo(0, 0));
    await test.drag(await test.middle('.chip .chip-button', 3), await test.middle('.chip .chip-button', 0));
    await test.settle(SENT);
    assert.strictEqual(items(), [d, a, b, c].join());
    await test.press('owndel', '1:1');
    await test.settle(SENT);
    assert.strictEqual(items(), [d, b, c, '0'].join());
    await test.page.evaluate(() => document.querySelector('.toast [data-a=undo]').click());
    await test.settle(SENT);
    assert.strictEqual(items(), [d, a, b, c].join());
    await test.press('owndel', '1:0');
    await test.press('own', '1:3');
    await test.press('rest', '1');
    await test.press('choose', '38');
    await test.settle(SENT);
    assert.strictEqual(items(), [a, b, c, '38'].join());
    await test.press('rowdel', '2');
    await test.settle(SENT);
    assert.strictEqual(rows(test), '1,0,2,4');
    await test.press('row', '2');
    const own = await test.page.evaluate(() => [...document.querySelectorAll('.sheet h6 ~ .option')].map((button) => button.firstChild.textContent));
    assert.deepStrictEqual(own, ['My row', 'New row'], 'a removed row is still offered');
  } },
  'pop-ups and map sizes': { open: {}, async run(test) {
    const popups = () => list(test, 'MAP_ITEM', 4);
    await test.press('fold', 'M');
    for (const item of ['9', '6', '1']) {
      await test.page.evaluate(() => [...document.querySelectorAll('#ll-pops [data-a=pop]')].pop().click());
      await test.press('choose', item);
    }
    await test.settle(SENT);
    assert.strictEqual(popups(), '9,6,1,0');
    assert.strictEqual(await test.page.$('#ll-pops .handle'), null, 'nothing to drag while they arrange themselves');
    await test.press('arrange', '0');
    await test.drag(await test.middle('#ll-pops .handle', 2), await test.middle('#ll-pops .handle', 0));
    await test.settle(SENT);
    assert.strictEqual(popups(), '1,9,6,0');
    await test.press('popdel', '0');
    const projection = () => test.settings().MAP_PROJ;
    await test.press('set', 'BIG_MAP:3');
    await test.settle(SENT);
    assert.deepStrictEqual([popups(), projection()], ['9,6,0,0', '1'], 'a size that only Robinson has');
    await test.press('set', 'MAP_PROJ:0');
    await test.settle(SENT);
    assert.strictEqual(test.settings().BIG_MAP, '1');
    await test.press('set', 'BIG_MAP:2');
    await test.settle(SENT);
    assert.strictEqual(projection(), '0', 'huge can be flat');
    assert.match(await cards(test), /Battery/);
    await test.press('fold', '1');
    await test.press('set', 'BIG_STATUS:');
    await test.settle(SENT);
    assert.ok(test.settings().BIG_STATUS === false && !/Battery/.test(await cards(test)));
  } },
  'it fits a narrow screen': { open: { store: saved(), screen: { width: 320, height: 560 } }, async run(test) {
    for (const id of ['M', 'T', '0', 'colours', 'units', 'presets', 'vibes']) {
      await test.press('fold', id);
      assert.ok(await test.page.evaluate(() => document.documentElement.scrollWidth <= 320), id);
    }
  } }
};
