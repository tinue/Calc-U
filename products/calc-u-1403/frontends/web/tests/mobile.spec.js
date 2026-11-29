const { test, expect } = require('@playwright/test');
const h = require('./helpers');
const { c } = h;

// The mobile page (?mobile=1: the installed app, a browser asking for the
// mobile site) in the faceplate's own orientation, a phone in landscape:
// no menu bar, the whole faceplate, the bar below it with the model picker
// and More, which holds every menu item.

test.describe.configure({ timeout: 90000 });

test('a phone in landscape shows the whole faceplate and the bar', async ({ page }) => {
  await page.setViewportSize({ width: 844, height: 390 });
  await page.goto('./app/?mobile=1');
  await expect(page.locator('.calcu-client[data-ready=true]')).toHaveCount(1, { timeout: 30000 });
  await expect(page.locator(c('menu-bar'))).toHaveCount(0);
  const client = await page.locator('.calcu-client').boundingBox();
  const face = await page.locator('.calcu-face').boundingBox();
  const bar = await page.locator('.calcu-controlbar').boundingBox();
  // The faceplate in the window whole, its proportions kept; the bar below it.
  expect(face.x).toBeGreaterThanOrEqual(client.x - 1);
  expect(face.x + face.width).toBeLessThanOrEqual(client.x + client.width + 1);
  expect(face.y + face.height).toBeLessThanOrEqual(bar.y + 1);
  expect(bar.y + bar.height).toBeLessThanOrEqual(client.y + client.height + 1);
  expect(face.width / face.height).toBeCloseTo(2576 / 1150, 1);
  await expect(page.locator(c('bar-model'))).toBeVisible();
  // More holds the menus' items: Load Preset… and Settings… among them.
  await page.locator(c('bar-more')).click();
  const menu = page.locator(c('more-menu'));
  await expect(menu.locator(c('more-item-load-preset'))).toHaveCount(1);
  await expect(menu.locator(c('more-item-settings'))).toHaveCount(1);
  await expect(menu.locator(c('more-item-cold-boot'))).toHaveCount(1);
  // A tap on a key reaches the machine.
  await page.keyboard.press('Escape');
  await h.waitForScreen(page, /MEMORY ALL CLEAR/);
});
