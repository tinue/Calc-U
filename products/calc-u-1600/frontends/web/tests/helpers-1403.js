// What the Web tests of the SC61860 models share, beside helpers.js: the page
// on one of these models, the display's rows as `screen`, a click on the
// faceplate.
const { expect } = require('@playwright/test');
const all = require('./helpers');
const { clientHelpers } = require('../../../../../library/web/tests/client-helpers');

const screen = async (page) => (await all.display(page)).rows.join('\n');
const h = clientHelpers(expect, screen);
const indicators = async (page) => (await all.display(page)).indicators;

// The page on `model`; the installed app's (`app/…`) has no ?model=, so the
// model is the settings' startup model there.
async function gotoReady(page, query = '', model = 'PC-1403H') {
  if (!query.startsWith('app/')) return h.gotoReady(page, `${query || '?'}${query ? '&' : ''}model=${model}`);
  await h.gotoReady(page, query);
  await h.notBusy(page);
  await h.send(page, 'model', { name: model });
  await expect(page.locator(`.calcu-client[data-model="${model}"]`)).toHaveCount(1, { timeout: 30000 });
  await h.notBusy(page);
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

module.exports = { ...all, ...h, gotoReady, screen, indicators, click };
