const { test, expect } = require('@playwright/test');
const h = require('./helpers');
const { c, items } = h;

// The Calc-U-1403 Web page put together from the React set's shell, found
// by the shell's names (library/shell/ObjectNames.hpp). Chromium and WebKit
// (playwright.config.js: shell-chromium, shell-webkit).

test.describe.configure({ timeout: 90000 });

test('the web menus', async ({ page }) => {
  await h.gotoReady(page);
  const menus = await page.locator(`${c('menu-bar')} > div > button`).allTextContents();
  expect(menus).toEqual(['File', 'Edit', 'Machine', 'Help']);
  expect(await items(page, 'file')).toEqual(['load-preset', 'examples', 'load-basic-program', 'load-machine-code', 'import-media', 'saved-media', 'settings']);
  expect(await items(page, 'edit')).toEqual(['paste-text']);
  expect(await items(page, 'machine')).toEqual(['model', 'peripherals', 'reset', 'cold-boot', 'resume']);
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

// The model picker lists every model, each with its faceplate; Machine ▸
// Model too. Picking the PC-1403 or the PC-1401 shows its faceplate.
test('the model picker lists every model', async ({ page }) => {
  await h.gotoReady(page);
  const picker = page.locator(c('bar-model'));
  await expect(picker.locator('option')).toHaveText(['1403H', '1403', '1401', '1402']);
  await page.locator(c('menu-machine')).click();
  await page.locator(c('item-model')).hover();
  const models = await page.locator(`${c('item-model')} li[data-calcu]`).allTextContents();
  expect(models.map((m) => m.replace(/[✓▸]/g, '').trim())).toEqual(['PC-1403H', 'PC-1403', 'PC-1401', 'PC-1402']);
  await page.keyboard.press('Escape');
  await picker.selectOption({ label: '1403' });
  await expect(page.locator('.calcu-face[data-model="PC-1403"]')).toHaveCount(1);
  await picker.selectOption({ label: '1401' });
  await expect(page.locator('.calcu-face[data-model="PC-1401"]')).toHaveCount(1);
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
  for (const id of ['more-item-heading-file', 'more-item-load-preset', 'more-item-load-basic-program',
    'more-item-load-machine-code', 'more-item-settings',
    'more-item-heading-machine', 'more-item-cold-boot', 'more-item-heading-help', 'more-item-help'])
    await expect(menu.locator(c(id))).toHaveCount(1);
  await expect(menu.locator(c('more-item-help'))).toHaveAttribute('aria-disabled', 'true');
  // Settings… opens the shell's dialog.
  await menu.locator(c('more-item-settings')).click();
  await expect(page.locator(c('settings-dialog'))).toBeVisible();
  // Sound ▸ Volume: a slider, 50 until moved.
  await expect(page.locator(c('setting-sound-volume'))).toHaveAttribute('type', 'range');
  await expect(page.locator(c('setting-sound-volume'))).toHaveValue('50');
});

// The CE-140F: its place on the bar; plugged in, the library's disk control
// for X: and Y: (picker with the bundled disks, side, Name & Save, lamp);
// Formatted goes into X:.
test('the CE-140F and its disks', async ({ page }) => {
  await h.gotoReady(page);
  const place = page.locator(c('bar-place-disk-drive'));
  await expect(place).toHaveCount(1);
  await expect(page.locator(c('bar-disk-floppy'))).toHaveCount(0);
  await place.click();
  const x = page.locator(c('bar-disk-floppy'));
  await expect(x).toBeVisible({ timeout: 30000 });
  await expect(page.locator(c('bar-disk-floppy-y'))).toBeVisible();
  await expect(x.locator('.calcu-bar-label')).toHaveText('X:');
  await expect(page.locator(c('media-lamp-floppy'))).toHaveCount(1);
  const picker = page.locator(c('media-picker-floppy'));
  await expect.poll(() => picker.locator('option').allTextContents(), { timeout: 30000 }).toContain('Formatted');
  await picker.selectOption({ label: 'Formatted' });
  await expect(page.locator(c('media-side-floppy'))).toBeEnabled({ timeout: 30000 });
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
