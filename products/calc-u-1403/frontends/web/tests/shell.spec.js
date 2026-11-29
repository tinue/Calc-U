const { test, expect } = require('@playwright/test');
const h = require('./helpers');
const { c } = h;

// The Calc-U-1403 Web page put together from the React set's shell, found
// by the shell's names (library/shell/ObjectNames.hpp). Chromium and WebKit
// (playwright.config.js: shell-chromium, shell-webkit).

test.describe.configure({ timeout: 90000 });

async function items(page, menuId) {
  await page.locator(c(`menu-${menuId}`)).click();
  const ids = await page.locator(`${c(`menu-${menuId}`)} + ul > li[data-calcu]`)
    .evaluateAll((ls) => ls.map((l) => l.getAttribute('data-calcu').replace(/^item-/, '')));
  await page.locator(c(`menu-${menuId}`)).click();
  return ids;
}

test('the web menus', async ({ page }) => {
  await h.gotoReady(page);
  const menus = await page.locator(`${c('menu-bar')} > div > button`).allTextContents();
  expect(menus).toEqual(['File', 'Edit', 'Machine', 'Help']);
  // No Examples ▸: the bundle has none.
  expect(await items(page, 'file')).toEqual(['load-preset', 'settings']);
  expect(await items(page, 'edit')).toEqual(['paste-text']);
  expect(await items(page, 'machine')).toEqual(['model', 'reset', 'cold-boot', 'resume']);
  expect(await items(page, 'help')).toEqual(['help', 'show-app-log', 'about']);
});

// No help yet: the Help item is shown, disabled, its reason the tooltip.
test('Help is disabled with its reason', async ({ page }) => {
  await h.gotoReady(page);
  await page.locator(c('menu-help')).click();
  const help = page.locator(c('item-help'));
  await expect(help).toHaveAttribute('aria-disabled', 'true');
  await expect(help).toHaveAttribute('title', 'There is no help for this product yet.');
  // About works.
  await page.locator(c('item-about')).click();
  await expect(page.locator(c('about-dialog'))).toContainText('Calc-U-1403');
});

// The model picker lists the models with a faceplate: the PC-1403H only
// (the PC-1403 is left out, not disabled); Machine ▸ Model too.
test('the model picker lists only the PC-1403H', async ({ page }) => {
  await h.gotoReady(page);
  const picker = page.locator(c('bar-model'));
  await expect(picker.locator('option')).toHaveText(['1403H']);
  await page.locator(c('menu-machine')).click();
  await page.locator(c('item-model')).hover();
  const models = await page.locator(`${c('item-model')} li[data-calcu]`).allTextContents();
  expect(models.map((m) => m.replace(/[✓▸]/g, '').trim())).toEqual(['PC-1403H']);
});

// The bar: the model picker at the left, More alone at the right edge; it
// holds every menu item under a heading per menu, Load Preset… and
// Settings… among them.
test('the bar and More', async ({ page }) => {
  await h.gotoReady(page);
  const bar = page.locator(c('control-bar'));
  const groups = await bar.locator('> .calcu-shell-bar-group').evaluateAll((gs) => gs.map((g) => g.getAttribute('data-calcu')));
  expect(groups[0]).toBe('bar-group-AfterModel');
  expect(groups[groups.length - 1]).toBe('bar-group-End');
  const more = await page.locator(c('bar-more')).boundingBox();
  const barBox = await page.locator('.calcu-controlbar').boundingBox();
  expect(barBox.x + barBox.width - (more.x + more.width)).toBeLessThan(16);
  const model = await page.locator(c('bar-model')).boundingBox();
  expect(model.x - barBox.x).toBeLessThan(16);

  await page.locator(c('bar-more')).click();
  const menu = page.locator(c('more-menu'));
  await expect(menu).toBeVisible();
  for (const id of ['more-item-heading-file', 'more-item-load-preset', 'more-item-settings',
    'more-item-heading-machine', 'more-item-cold-boot', 'more-item-heading-help', 'more-item-help'])
    await expect(menu.locator(c(id))).toHaveCount(1);
  await expect(menu.locator(c('more-item-help'))).toHaveAttribute('aria-disabled', 'true');
  // Settings… opens the shell's dialog.
  await menu.locator(c('more-item-settings')).click();
  await expect(page.locator(c('settings-dialog'))).toBeVisible();
});

// The faceplate fills the window's width by the view rule, the bar below
// it; a narrower window keeps the bar where it is (left stays left).
test('the faceplate and the bar follow the window', async ({ page }) => {
  await page.setViewportSize({ width: 1280, height: 720 });
  await h.gotoReady(page);
  const face = await page.locator('.calcu-face').boundingBox();
  expect(face.width / face.height).toBeCloseTo(2576 / 1150, 1);
  const bar = await page.locator('.calcu-controlbar').boundingBox();
  expect(bar.y).toBeGreaterThanOrEqual(face.y + face.height - 1);
  await page.setViewportSize({ width: 900, height: 720 });
  // Once the page has drawn the narrower window (until then the host
  // page's flex box squeezes the old one).
  const ratio = async () => { const b = await page.locator('.calcu-face').boundingBox(); return b.width / b.height; };
  await expect.poll(async () => (await page.locator('.calcu-face').boundingBox()).width).toBeLessThan(face.width);
  await expect.poll(ratio).toBeCloseTo(2576 / 1150, 1);
  const model = await page.locator(c('bar-model')).boundingBox();
  const barNarrow = await page.locator('.calcu-controlbar').boundingBox();
  expect(model.x - barNarrow.x).toBeLessThan(16);
});
