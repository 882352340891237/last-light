// Opens the real settings page in a browser, the way the Pebble app does, with the real phone script behind it.
'use strict';
const path = require('path');

const PHONE_SCREEN = { width: 393, height: 852 };

// options: root (another checkout to test), store (what the phone has saved), app (the watch app version), bridge (false
// for an older Pebble app, where the open page can't talk to the phone script), screen, position, pebble.
async function openPage(browser, options) {
  const { startPhone } = require(path.join(options.root || path.join(__dirname, '../..'), 'tests/phone/fake_phone.js'));
  const hasBridge = options.bridge !== false;
  let page = null;
  const phone = startPhone({
    position: options.position || null, app: options.app, store: options.store,
    pebble: Object.assign({
      sendConfigMessage(message) {
        page.evaluate((data) => window.testBridge.message.forEach((listener) => listener({ data })), message).catch(() => {});
      }
    }, options.pebble)
  });
  phone.advance(5);
  phone.fire('showConfiguration');
  const html = decodeURIComponent(phone.page.replace('data:text/html;charset=utf-8,', '')).replace('pebblejs://close#', 'http://closed.test/?');

  const context = await browser.newContext({ viewport: options.screen || PHONE_SCREEN, hasTouch: true, isMobile: true, timezoneId: 'Europe/London' });
  page = await context.newPage();
  page.setDefaultTimeout(5000);
  const problems = [];
  page.on('pageerror', (error) => problems.push(String(error)));
  page.on('console', (message) => problems.push(message.text()));
  let closedWith = null;
  await page.route('http://*.test/**', (route) => {
    const url = route.request().url();
    if (!url.includes('closed.test')) return route.fulfill({ contentType: 'text/html', body: html });
    closedWith = url.split('?')[1];
    return route.fulfill({ body: 'closed' });
  });
  const said = [];
  if (hasBridge) {
    await context.exposeFunction('testAsk', async (message) => {
      said.push(message);
      if (phone.isScriptGone) return { error: 'no script' };
      const answer = JSON.parse(JSON.stringify(phone.askPage(message)));
      phone.advance(0.1);
      if (phone.answerDelay) await new Promise((resolve) => setTimeout(resolve, phone.answerDelay));
      return answer;
    });
    await page.addInitScript(() => {
      window.testBridge = { message: [], ready: [] };
      window.Pebble = {
        sendMessage: (target, message) => window.testAsk(message),
        addEventListener: (name, listener) => window.testBridge[name].push(listener)
      };
    });
  }
  await page.goto('http://page.test/');
  await page.waitForSelector('html.ll-live');   // the drawing code is ready

  const settle = (ms) => page.waitForTimeout(ms || 80);
  return {
    page, phone, problems, said, settle,
    settings: () => phone.settings(),
    presets: () => JSON.parse(phone.store['ll-presets'] || '{}'),
    // Presses a button by its action and value (data-a, data-v), wherever it is on the page.
    async press(action, value) {
      await page.evaluate(([name, wanted]) => {
        const buttons = [...document.querySelectorAll('[data-a="' + name + '"]')].filter((button) => wanted === undefined || button.dataset.v === String(wanted));
        const button = buttons.find((each) => each.offsetWidth) || buttons[0];
        if (!button) throw new Error('no button ' + name + ' ' + wanted);
        button.click();
      }, [action, value]);
      await settle();
    },
    async drag(from, to, end) {   // with a finger; from and to are [x, y], end 'touchCancel' to lose the finger
      const session = await context.newCDPSession(page);
      const touch = (type, x, y) => session.send('Input.dispatchTouchEvent', { type, touchPoints: x === undefined ? [] : [{ x, y }] });
      await touch('touchStart', from[0], from[1]);
      for (let i = 1; i <= 8; i++) {
        await touch('touchMove', from[0] + (to[0] - from[0]) * i / 8, from[1] + (to[1] - from[1]) * i / 8);
        await settle(16);
      }
      await touch(end || 'touchEnd');
      await settle(250);
    },
    middle: (selector, number) => page.evaluate(([css, index]) => {
      const box = [...document.querySelectorAll(css)].filter((element) => element.offsetHeight)[index].getBoundingClientRect();
      return [box.x + box.width / 2, box.y + box.height / 2];
    }, [selector, number || 0]),
    async save() {   // presses Save and hands the answer to the phone, as the Pebble app does
      await page.evaluate(() => document.querySelector('[data-a=save]').click());
      await settle(200);
      phone.fire('webviewclosed', { response: closedWith });
    },
    close: () => context.close()
  };
}

module.exports = { openPage };
