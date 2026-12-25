const { test, expect } = require('@playwright/test');
const h = require('./helpers');
const every = require('./models');
const { c } = h;

// The control bar's model picker: one entry per model group, its models in a
// second level.

const face = (page, model) => page.locator(`.calcu-face[data-model="${model}"]`);
const list = (page) => page.locator(c('bar-model-menu'));
const second = (page) => page.locator(c('bar-model-group-PC-1403-menu'));
const entry = (page) => page.locator(c('bar-model-group-PC-1403'));

test('a click starts the default model, the picker shows the running one', async ({ page }) => {
  await h.gotoReady(page);
  const width = (await page.locator(c('bar-model')).boundingBox()).width;
  await page.locator(c('bar-model')).click();
  await entry(page).locator('.calcu-shell-label').click();
  await expect(face(page, 'PC-1403H')).toHaveCount(1, { timeout: 30000 });
  await expect(list(page)).toHaveCount(0);
  await expect(page.locator(c('bar-model'))).toHaveText('PC-1403H');
  await h.notBusy(page);
  await h.pickModel(page, 'PC-1403');   // not its group's default
  await expect(page.locator(c('bar-model'))).toHaveText('PC-1403');
  expect((await page.locator(c('bar-model')).boundingBox()).width).toBeCloseTo(width, 0);
  // The mark is in the second level alone.
  await page.locator(c('bar-model')).click();
  await expect(entry(page)).toHaveAttribute('aria-checked', 'false');
  await page.locator(c('bar-model-group-PC-1403-more')).hover();   // pointing at it is enough
  await expect(page.locator(c('bar-model-PC-1403'))).toHaveAttribute('aria-checked', 'true');
  await expect(face(page, 'PC-1403')).toHaveCount(1);
});

test('the second level opens after half a second and survives the way to it', async ({ page }) => {
  await h.gotoReady(page);
  await page.locator(c('bar-model')).click();
  await page.evaluate(() => {
    const row = document.querySelector('[data-calcu="bar-model-group-PC-1403"]');
    row.addEventListener('pointerenter', () => { window.__entered = performance.now(); }, { once: true });
    new MutationObserver(() => {
      if (!window.__opened && document.querySelector('[data-calcu="bar-model-group-PC-1403-menu"]')) window.__opened = performance.now();
    }).observe(document.body, { childList: true, subtree: true });
  });
  await entry(page).locator('.calcu-shell-label').hover();
  await expect(second(page)).toBeVisible();
  const waited = await page.evaluate(() => window.__opened - window.__entered);
  expect(waited).toBeGreaterThan(450);
  expect(waited).toBeLessThan(900);
  // Across the next entry to the second level's last one.
  const from = await entry(page).boundingBox();
  const to = await page.locator(c('bar-model-PC-1403H')).boundingBox();
  const next = await page.locator(c('bar-model-group-PC-1500')).boundingBox();
  await page.mouse.move(from.x + from.width / 2, next.y + 3, { steps: 3 });
  await page.mouse.move(to.x + 20, to.y + to.height / 2, { steps: 8 });
  await page.waitForTimeout(500);
  await expect(second(page)).toBeVisible();
  // Resting on another entry closes it.
  await page.locator(c('bar-model-PC-1360')).hover();
  await expect(second(page)).toHaveCount(0);
});

test('an entry the pointer has left opens nothing and closes nothing', async ({ page }) => {
  await h.gotoReady(page);
  await page.locator(c('bar-model')).click();
  const other = page.locator(c('bar-model-group-PC-1500'));
  await page.locator(c('bar-model-group-PC-1403-more')).hover();
  await expect(second(page)).toBeVisible();
  // Across another entry onto the second level's rim, beside its models.
  await other.locator('.calcu-shell-label').hover();
  const box = await second(page).boundingBox();
  await page.mouse.move(box.x + box.width / 2, box.y + 2);
  await page.waitForTimeout(1000);
  await expect(second(page)).toBeVisible();
  // Across it and out of the list.
  await other.locator('.calcu-shell-label').hover();
  const all = await list(page).boundingBox();
  await page.mouse.move(all.x + all.width / 2, all.y - 60);
  await page.waitForTimeout(1000);
  await expect(page.locator(c('bar-model-group-PC-1500-menu'))).toHaveCount(0);
});

test('More ▸ Model starts the default model by a click, its ▸ opens the group', async ({ page }) => {
  await h.gotoReady(page);
  const group = page.locator(c('more-item-model-group-PC-1403'));
  const open = async () => {
    await page.locator(c('bar-more')).click();
    await page.locator(c('more-item-model')).click();
  };
  await open();
  await page.locator(c('more-item-model-group-PC-1403-more')).click();
  await expect(group.locator(c('more-item-model-PC-1403'))).toBeVisible();
  await group.locator('.calcu-shell-label').first().click();   // with the group open
  await expect(face(page, 'PC-1403H')).toHaveCount(1, { timeout: 30000 });
  await expect(page.locator(c('more-menu'))).toHaveCount(0);
  await h.notBusy(page);
  await open();
  await page.locator(c('more-item-model-group-PC-1403-more')).click();
  await group.locator(c('more-item-model-PC-1403')).click();
  await expect(face(page, 'PC-1403')).toHaveCount(1, { timeout: 30000 });
  await h.notBusy(page);
  await open();
  await group.locator('.calcu-shell-label').first().click();   // with the group closed
  await expect(face(page, 'PC-1403H')).toHaveCount(1, { timeout: 30000 });
});

test('the keys move in the list and do not reach the machine', async ({ page }) => {
  await h.gotoReady(page);
  const before = await h.screen(page);
  await page.locator(c('bar-model')).click();
  const down = every.groups.findIndex((g) => g.standsFor === 'PC-1403H') + 1;
  for (let i = 0; i < down; ++i) await page.keyboard.press('ArrowDown');
  await page.keyboard.press('ArrowRight');
  await expect(second(page)).toBeVisible();
  await page.keyboard.press('ArrowLeft');
  await expect(second(page)).toHaveCount(0);
  await page.keyboard.press('Escape');
  await expect(list(page)).toHaveCount(0);
  expect(await h.screen(page)).toBe(before);
  await page.locator(c('bar-model')).click();
  await page.keyboard.press('ArrowUp');   // the last: the PC-1600
  await page.keyboard.press('Enter');
  await expect(face(page, 'PC-1600')).toHaveCount(1, { timeout: 30000 });
});

test.describe('touch', () => {
  test.use({ hasTouch: true, isMobile: true, viewport: { width: 844, height: 390 } });
  test('the second level is a second page of the list', async ({ page }) => {
    await h.gotoReady(page, 'app/?mobile=1');
    await page.locator(c('bar-model')).tap();
    const more = page.locator(c('bar-model-group-PC-1403-more'));
    const box = await more.boundingBox();
    expect(box.width).toBeGreaterThanOrEqual(44);
    expect(box.height).toBeGreaterThanOrEqual(44);
    await more.tap();
    await expect(page.locator(c('bar-model-PC-1360'))).toHaveCount(0);
    await page.locator(c('bar-model-back')).tap();
    await expect(page.locator(c('bar-model-PC-1360'))).toBeVisible();
    await more.tap();
    await page.locator(c('bar-model-PC-1403')).tap();
    await expect(face(page, 'PC-1403')).toHaveCount(1, { timeout: 30000 });
  });
});
