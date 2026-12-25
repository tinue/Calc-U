const { test, expect } = require('@playwright/test');
const h = require('./helpers-1403');
const { c, items } = h;

// The Web page on an SC61860 model, put together from the React set's shell, found
// by the shell's names (library/shell/ObjectNames.hpp). Chromium and WebKit
// (playwright.config.js: shell-chromium, shell-webkit).

test.describe.configure({ timeout: 90000 });

test('the menus of the PC-1403H', async ({ page }) => {
  await h.gotoReady(page);
  const menus = await page.locator(`${c('menu-bar')} > div > button`).allTextContents();
  expect(menus).toEqual(['File', 'Edit', 'Machine', 'Help']);
  expect(await items(page, 'file')).toEqual(['load-preset', 'examples', 'load-program', 'import-media', 'saved-media', 'settings']);
  // No size of the display known: Copy Screen disabled with the reason.
  const copy = page.locator(c('item-copy-screen'));
  expect(await items(page, 'edit')).toEqual(['copy-screen', 'paste-text']);
  await page.locator(c('menu-edit')).click();
  await expect(copy).toHaveAttribute('aria-disabled', 'true');
  await expect(copy).toHaveAttribute('title', "The size of this model's display is not known.");
  await page.locator(c('menu-edit')).click();
  expect(await items(page, 'machine')).toEqual(['model', 'peripherals', 'reset', 'cold-boot', 'resume']);
  expect(await items(page, 'help')).toEqual(['help', 'show-app-log', 'about']);
});

// The model picker lists every model, each with its faceplate; Machine ▸
// Model too. Picking the PC-1403 or the PC-1401 shows its faceplate.
test('the model picker lists every model', async ({ page }) => {
  await h.gotoReady(page);
  const picker = page.locator(c('bar-model'));
  const label = (row) => row.locator('.calcu-shell-label').allTextContents();
  await picker.click();
  expect(await label(page.locator(c('bar-model-menu')))).toEqual(['PC-1261', 'PC-1350', 'PC-1360', 'PC-1402', 'PC-1403H', 'PC-1421', 'PC-1460', 'PC-1500A', 'PC-1600']);
  await page.keyboard.press('Escape');
  await expect(page.locator(c('bar-model-menu'))).toHaveCount(0);
  await page.locator(c('menu-machine')).click();
  await page.locator(c('item-model')).hover();
  expect(await label(page.locator(c('item-model')).locator(':scope > ul > li > .calcu-shell-row'))).toEqual(
    ['PC-1261', 'PC-1350', 'PC-1360', 'PC-1402', 'PC-1403H', 'PC-1421', 'PC-1460', 'PC-1500A', 'PC-1600']);
  // A group with more models is a submenu: a click only opens it.
  await page.locator(c('item-model-group-PC-1401')).click();
  expect(await label(page.locator(`${c('item-model-group-PC-1401')} > ul`))).toEqual(['PC-1401', 'PC-1402']);
  await page.keyboard.press('Escape');
  await h.pickModel(page, 'PC-1403');
  await h.pickModel(page, 'PC-1401');
  await h.pickModel(page, 'PC-1350J');
  await h.pickModel(page, 'PC-1350');
});

// A switch from one family to the other and back: the faceplate, the slots
// with their media, Module YAML, and F1, the machine's key on one and the
// browser's on the other.
test('the PC-1600 and the SC61860 models in turn', async ({ page }) => {
  await page.setViewportSize({ width: 1280, height: 1000 });
  await h.gotoReady(page, '', 'PC-1600');
  const yaml = page.locator('[data-panel=inspector] button', { hasText: 'Module YAML' });
  const slot2 = page.locator(c('media-picker-slot-2'));
  const f1Taken = () => page.evaluate(() => {
    const e = new KeyboardEvent('keydown', { key: 'F1', code: 'F1', bubbles: true, cancelable: true });
    const root = document.querySelector('.calcu-client');
    root.dispatchEvent(e);
    root.dispatchEvent(new KeyboardEvent('keyup', { key: 'F1', code: 'F1', bubbles: true }));
    return e.defaultPrevented;
  });
  for (const [model, slot, medium, sc61860] of [['PC-1600', 1, 'CE-1600M', false], ['PC-1403H', 0, null, true],
    ['PC-1360', 1, 'RAM card 32 KB', true], ['PC-1460', 0, null, true], ['PC-1350', 0, null, true], ['PC-1500A', 0, null, false]]) {
    if (model !== 'PC-1600') await h.pickModel(page, model);
    await expect(slot2).toHaveCount(slot);
    if (medium) {
      const media = await slot2.locator('option').allTextContents();
      expect(media.some((t) => t.startsWith(medium))).toBe(true);
      expect(media.some((t) => t.startsWith(sc61860 ? 'CE-1600M' : 'RAM card'))).toBe(false);
    }
    if (sc61860) {
      await expect(yaml).toBeDisabled();
      await expect(yaml).toHaveAttribute('title', 'This model has no memory modules.');
    } else {
      await expect(yaml).toBeEnabled();
    }
    expect(await f1Taken()).toBe(!sc61860);
  }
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
