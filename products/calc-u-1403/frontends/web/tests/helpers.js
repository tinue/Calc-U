// What the Calc-U-1403 Web tests share: the library's client helpers
// (library/web/tests/client-helpers.js) and the product's own.
const { expect } = require('@playwright/test');
const { clientHelpers } = require('../../../../../library/web/tests/client-helpers');

const h = clientHelpers(expect, (page) => screen(page));

// The display as text (the test aid `c1403.display-text`): its rows, and
// the indicators that are on.
const display = async (page) => (await h.ask(page, 'c1403.display-text')).value || { rows: [], indicators: [] };
const screen = async (page) => (await display(page)).rows.join('\n');
const indicators = async (page) => (await display(page)).indicators;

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

module.exports = { ...h, display, screen, indicators, click };
