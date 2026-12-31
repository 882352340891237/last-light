// Goes all over the settings page. run.js --against compares each stop with another version of the page.
'use strict';

const SECTIONS = ['M', 'T', '0', '1', '2', '3', '4', 'colours', 'units', 'goals', 'flick', 'swipes', 'world', 'grid', 'presets', 'location', 'vibes', 'about'];

async function sections(test, stop) {
  for (const id of SECTIONS) {
    if (!await test.page.evaluate((name) => [...document.querySelectorAll('[data-a=fold]')].some((button) => button.dataset.v === name && button.offsetHeight), id)) continue;
    await test.press('fold', id);
    await stop('section ' + id);
    for (const part of id === 'M' ? ['mapcol', 'poplook'] : []) {
      await test.press('sub', part);
      await stop('section ' + id + ' ' + part);
    }
  }
}

module.exports = [
  { name: 'first start', open: {}, async run(test, stop) { await stop('start'); await sections(test, stop); } },
  { name: 'the app', open: { app: true, store: { 'clay-settings': JSON.stringify({ SCHED_ON: true, R1_WHEN: '4', R2_WHEN: '1', CLOUDS: true, APP1: 'll:5' }) } },
    async run(test, stop) {
      await sections(test, stop);
      for (const key of ['G_UP', 'APP2', 'FLICK1', 'APP_START']) { await test.press('pick', key); await stop('sheet ' + key); await test.press('close'); }
    } },
  { name: 'old Pebble app, big map', open: { bridge: false, store: { 'clay-settings': JSON.stringify({ BIG_MAP: '1', ROW1: '10', ROW2: '3', ROW3: '11', ROW4: '14', MAP_ITEM1: '9', MAP_ITEM2: '6', MAP_ITEM3: '15', MAP_ITEM4: '31', POP_STYLE: '0', CHIME_TUNE: '1' }) } },
    async run(test, stop) {
      await stop('start');
      await sections(test, stop);
      await test.press('set', 'POP_STYLE:2'); await stop('a change');
      for (const preset of ['2', '3', '4']) { await test.press('preset', preset); await stop('preset ' + preset); }
      await test.press('undo'); await stop('undone');
      await test.press('menu'); await stop('menu');
      await test.press('reset', 'all'); await stop('sure');
      await test.press('close');
      await test.press('menu', 'reset'); await stop('menu from the end');
      await test.press('reset', 'preset'); await stop('preset reset');
      await test.save();
      await stop('saved');
    } },
  { name: 'choosing', open: { screen: { width: 360, height: 640 } }, async run(test, stop) {
    await test.press('fold', '1');
    await test.press('row', '2'); await stop('rows');
    await test.press('choose', '11'); await stop('own row');
    await test.press('own', '1:1'); await stop('items');
    await test.press('rest', '0'); await stop('more items');
    await test.press('choose', '45'); await stop('chosen');
    await test.press('owndel', '1:0'); await stop('removed');
    await test.press('fold', 'T');
    await test.press('pick', 'DATE_L'); await stop('date'); await test.press('choose', '107');
    await test.press('fold', 'M');
    await test.press('pop', '0'); await test.press('choose', '9');
    await test.press('pop', '1'); await test.press('choose', '20'); await stop('pop-ups');
    await test.press('arrange', '0'); await test.press('fill'); await stop('fill'); await test.press('choose', '2');
    await test.press('pick', 'TLA'); await stop('beside'); await test.press('choose', '2');
    await test.press('set', 'MAP_PROJ:1'); await test.press('set', 'BIG_MAP:3'); await stop('robinson');
    await test.press('set', 'MAP_PROJ:0'); await stop('flat again');
    await test.press('fold', 'goals'); await test.press('step', 'SLEEP_GOAL:-1'); await stop('step');
    await test.press('fold', '3'); await test.press('rowdel', '4'); await stop('no row 4');
    await test.settle(800);
    await stop('stored');
  } },
  { name: 'plugins', open: { plugins: true, store: { 'clay-settings': JSON.stringify({ ROW1: '11', CR11: '200', CR12: '205', CR13: '240', CR14: '0', MAP_ITEM1: '201' }), 'plug-slots': JSON.stringify({ 205: { key: 'gone|a|b|c', plugin: 'gone', pluginName: 'Old plugin', category: 'a', item: 'b', property: 'c', label: 'B: c' } }) } },
    async run(test, stop) {
      await test.press('fold', '0'); await stop('row');
      await test.press('own', '1:1'); await stop('items');
      await test.press('close');
      await test.press('fold', 'M'); await stop('map');
    } }
];
