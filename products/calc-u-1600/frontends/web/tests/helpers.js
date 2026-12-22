// What the Calc-U-1600 Web tests share: the library's client helpers
// (library/web/tests/client-helpers.js) and the product's own.
const { expect } = require('@playwright/test');
const { clientHelpers } = require('../../../../../library/web/tests/client-helpers');

const h = clientHelpers(expect, (page) => screen(page));
const { c, topic, notBusy } = h;

// The display as text (the test aid `c1600.display-text`): its rows, the
// indicators that are on, and both as one text.
const display = async (page) => (await h.ask(page, 'c1600.display-text')).value || { rows: [], indicators: [], text: '' };
const screen = async (page) => (await display(page)).text;

// A menu item by the shell's names: menu(page, 'file', 'load-program')
// or with submenus between: menu(page, 'machine', 'peripherals', 'peripheral-printer-CE-150').
async function menu(page, menuId, ...items) {
  await page.locator(c(`menu-${menuId}`)).click();
  for (const id of items.slice(0, -1)) await page.locator(c(`item-${id}`)).hover();
  await page.locator(c(`item-${items[items.length - 1]}`)).click();
}

// A click on a model in the control bar's model picker: its own entry, or in
// the second level of its group.
async function clickModel(page, model) {
  const { models } = await topic(page, 'control-state');
  const { group } = models.find((m) => m.id === model);
  await page.locator(c('bar-model')).click();
  if (models.filter((m) => m.group === group).length > 1) await page.locator(c(`bar-model-group-${group}-more`)).click();
  await page.locator(c(`bar-model-${model}`)).click();
}

// The same, done once the session has the model.
async function pickModel(page, model) {
  await clickModel(page, model);
  await expect(page.locator(`.calcu-face[data-model="${model}"]`)).toHaveCount(1, { timeout: 30000 });
  // The model switch is an operation; keys typed while it runs are dropped.
  await expect.poll(async () => ((await topic(page, 'control-state')) || {}).model, { timeout: 30000 }).toBe(model);
  await notBusy(page);
}

// The label of the option a picker shows.
const shown = (locator) => locator.evaluate((s) => (s.selectedOptions[0] ? s.selectedOptions[0].textContent : ''));

module.exports = { ...h, display, screen, menu, clickModel, pickModel, shown };
