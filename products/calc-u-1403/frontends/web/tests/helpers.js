// What the Calc-U-1403 Web tests share (the page on the React set's
// shell). Elements are found by the shell's names (library/shell/
// ObjectNames.hpp: data-calcu); the session through the test hook, the
// root element's `calcuShell` (the React set's createShell): its commands,
// requests and topics.
const { expect } = require('@playwright/test');

const root = '.calcu-client';

async function gotoReady(page, query = '') {
  await page.goto(`./${query}`);
  await expect(page.locator(`${root}[data-ready=true]`)).toHaveCount(1, { timeout: 30000 });
}

// A command or request of the session: its reply {done, reason, value}.
const send = (page, name, args = null) =>
  page.evaluate(([n, a]) => document.querySelector('.calcu-client').calcuShell.send(n, a), [name, args]);
const ask = (page, name, args = null) =>
  page.evaluate(([n, a]) => document.querySelector('.calcu-client').calcuShell.request(n, a), [name, args]);
const topic = (page, name) =>
  page.evaluate((n) => document.querySelector('.calcu-client').calcuShell.getState().topics[n] || null, name);

// The display as text (the test aid `c1403.display-text`): its rows, and
// the indicators that are on.
const display = async (page) => (await ask(page, 'c1403.display-text')).value || { rows: [], indicators: [] };
const screen = async (page) => (await display(page)).rows.join('\n');
const indicators = async (page) => (await display(page)).indicators;
const busy = async (page) => !!((await topic(page, 'busy')) || {}).operationRuns;
const notBusy = (page) => expect.poll(() => busy(page), { timeout: 30000 }).toBe(false);

async function waitForScreen(page, re, timeout = 20000) {
  await expect.poll(() => screen(page), { timeout }).toMatch(re);
}

// A key of the faceplate clicked with the pointer (its transparent button
// names it; the shell's pointer takes the press on the faceplate).
async function click(page, key) {
  const box = await page.locator(`.calcu-key[data-key="${key}"]`).first().boundingBox();
  await page.mouse.move(box.x + box.width / 2, box.y + box.height / 2);
  await page.mouse.down();
  await page.waitForTimeout(100);
  await page.mouse.up();
  await page.waitForTimeout(150);
}

const c = (name) => `[data-calcu="${name}"]`;

module.exports = { gotoReady, send, ask, topic, display, screen, indicators, busy, notBusy, waitForScreen, click, c };
