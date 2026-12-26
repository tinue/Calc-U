const { test, expect } = require('@playwright/test');
const h = require('./helpers');
const { c } = h;

// The Settings window: not modal, its pages, the reset buttons, the page
// remembered; in a narrow client the list, then the page.

const dialog = (page) => page.locator(c('settings-dialog'));
const open = async (page) => { await h.menu(page, 'file', 'settings'); await expect(dialog(page)).toBeVisible(); };
const value = async (page, section, key) => {
  const rows = ((await h.topic(page, 'settings')) || {}).rows || [];
  return (rows.find((r) => r.section === section && r.key === key) || {}).value;
};
const box = (page, name) => page.locator(c(name)).boundingBox();

test('the calculator stays usable beside the open window', async ({ page }) => {
  await h.gotoReady(page);
  await h.pickModel(page, 'PC-1600');
  await h.waitForScreen(page, />/);
  await open(page);
  const before = await h.screen(page);
  await expect(page.locator(c('settings-page-general'))).toBeFocused();
  await page.keyboard.type('77', { delay: 60 });   // the window's own keys
  await page.waitForTimeout(300);
  expect(await h.screen(page)).toBe(before);
  // A picker of the window keeps the focus; a click beside it gives it back.
  await page.locator(c('setting-startup-model')).selectOption('PC-1600');
  await page.locator('.calcu-client').click({ position: { x: 3, y: 300 } });
  await page.keyboard.type('88', { delay: 60 });
  await h.waitForScreen(page, /88/);
  await expect(dialog(page)).toBeVisible();
  await dialog(page).locator('h2').click();
  await page.keyboard.press('Escape');
  await expect(dialog(page)).toHaveCount(0);
  await page.keyboard.type('99', { delay: 60 });   // closed, the keys are the calculator's
  await h.waitForScreen(page, /8899/);
});

test('a change is marked, the reset takes it back and nothing moves', async ({ page }) => {
  await h.gotoReady(page);
  await open(page);
  const reset = page.locator(c('setting-sound-volume-reset'));
  const volume = page.locator(c('setting-sound-volume'));
  await expect(reset).toBeHidden();
  const at = await box(page, 'setting-sound-volume');
  await volume.fill('30');
  await expect(reset).toBeVisible();
  await expect(reset).toHaveAttribute('title', 'Reset to 50');
  expect(await box(page, 'setting-sound-volume')).toEqual(at);
  await reset.click();
  await expect(volume).toHaveValue('50');
  await expect(volume).toBeFocused();
  await expect(reset).toBeHidden();
  await expect(page.locator(c('settings-message'))).toHaveText('Changes apply at once and are saved.');
  await expect(page.locator(c('setting-startup-model-hint'))).toContainText('ran last');
  await page.locator(c('setting-startup-model')).selectOption('PC-1403');
  await expect(page.locator(c('setting-startup-model-hint'))).toHaveText('Starts the PC-1403H, the default model of its group.');
});

test('the page shown last comes back, the title bar moves the window', async ({ page }) => {
  await page.setViewportSize({ width: 1200, height: 900 });
  await h.gotoReady(page);
  await open(page);
  const size = await box(page, 'settings-dialog');
  expect([size.width, size.height]).toEqual([880, 620]);
  await page.locator(c('settings-page-models')).click();
  await expect(dialog(page).locator('h2')).toHaveText('Models');
  await expect.poll(async () => (await h.topic(page, 'settings')).window['settings-section']).toBe('models');
  expect((await box(page, 'settings-dialog')).height).toBe(620);
  await page.mouse.move(size.x + 440, size.y + 12);
  await page.mouse.down();
  await page.mouse.move(size.x + 540, size.y + 62, { steps: 4 });
  await page.mouse.up();
  const now = await box(page, 'settings-dialog');
  expect([Math.round(now.x - size.x), Math.round(now.y - size.y)]).toEqual([100, 50]);
  await page.locator(c('settings-close')).click();
  await open(page);
  await expect(dialog(page).locator('h2')).toHaveText('Models');
  await expect(page.locator(c('setting-preset-PC-1600'))).toBeVisible();
});

test('the table of models', async ({ page }) => {
  await page.setViewportSize({ width: 1200, height: 900 });
  await h.gotoReady(page);
  await open(page);
  await page.locator(c('settings-page-models')).click();
  await expect(dialog(page).locator('thead th')).toHaveText(['Models', 'Default model', 'ROM', 'Startup preset']);
  // The PC-1500A has one ROM, the PC-1500 three: the control stays where it is.
  const off = page.locator(c('setting-rom-PC-1500A'));
  await expect(off).toBeDisabled();
  await expect(off).toHaveAttribute('title', 'The PC-1500A has one ROM');
  const at = await box(page, 'setting-rom-PC-1500A');
  await expect(page.locator(c('settings-group-PC-1401'))).toContainText('One ROM');
  await expect(page.locator(c('setting-default-model-PC-1600'))).toHaveCount(0);
  await page.locator(c('setting-default-model-PC-1500')).selectOption({ label: 'PC-1500' });
  const rom = page.locator(c('setting-rom-PC-1500'));
  await expect(rom).toBeEnabled();
  expect(await box(page, 'setting-rom-PC-1500')).toEqual(at);
  await rom.selectOption('A01');
  await expect.poll(() => value(page, 'rom', 'PC-1500')).toBe('A01');
  await expect(page.locator(c('setting-rom-PC-1500-reset'))).toHaveAttribute('title', 'Reset to A04');
  await page.locator(c('setting-default-model-PC-1500-reset')).click();
  await expect(off).toBeDisabled();
  await expect(page.locator(c('setting-default-model-PC-1500'))).toBeFocused();
});

test('the menu titles are readable in the dark', async ({ page }) => {
  await page.emulateMedia({ colorScheme: 'dark' });
  await h.gotoReady(page);
  const colours = await page.evaluate(() => {
    const of = (el) => getComputedStyle(el).color;
    const title = document.querySelector('[data-calcu="menu-file"]');
    const button = title.closest('.calcu-shell-menu').querySelector('.calcu-shell-menu-title') || title;
    return [of(button), of(document.querySelector('.calcu-shell-menubar'))];
  });
  expect(colours[0]).toBe(colours[1]);
  expect(Math.min(...colours[0].match(/\d+/g).slice(0, 3).map(Number))).toBeGreaterThan(120);   // light on the dark bar
});

test.describe('a phone', () => {
  test.use({ hasTouch: true, isMobile: true, viewport: { width: 390, height: 844 } });
  const openOnPhone = async (page) => {
    await page.locator(c('bar-more')).tap();
    await page.locator(c('more-item-settings')).tap();
    await expect(dialog(page)).toBeVisible();
  };

  test('first the list, then the page', async ({ page }) => {
    await h.gotoReady(page, 'app/?mobile=1');
    // Upright a phone may show the panels alone; the bar with More goes with the faceplate.
    await page.setViewportSize({ width: 844, height: 390 });
    await openOnPhone(page);
    await expect(page.locator(c('settings-pages'))).toBeVisible();   // side by side
    await expect(page.locator(c('setting-startup-model'))).toBeVisible();
    await page.setViewportSize({ width: 390, height: 844 });
    await expect(page.locator(c('settings-pages'))).toBeVisible();
    await expect(page.locator(c('setting-startup-model'))).toBeHidden();
    const size = await box(page, 'settings-dialog');
    expect([size.width, size.height]).toEqual([390, 844]);
    expect((await box(page, 'settings-page-general')).height).toBe(64);
    await page.locator(c('settings-page-general')).tap();
    await expect(page.locator(c('settings-pages'))).toBeHidden();
    const model = page.locator(c('setting-startup-model'));
    await expect(model).toBeVisible();
    expect((await model.boundingBox()).height).toBe(44);
    expect(await model.evaluate((e) => parseFloat(getComputedStyle(e).fontSize))).toBeGreaterThanOrEqual(16);
    await model.selectOption('PC-1600');
    await expect.poll(() => value(page, 'startup', 'model')).toBe('PC-1600');
    const reset = await box(page, 'setting-startup-model-reset');
    expect(reset.x + reset.width).toBeLessThanOrEqual(390);   // nothing beside the screen
    await page.locator(c('settings-back')).tap();
    await expect(page.locator(c('settings-pages'))).toBeVisible();
    // The models in boxes, without what is never a choice.
    await page.locator(c('settings-page-models')).tap();
    await expect(dialog(page).locator('table')).toHaveCount(0);
    await expect(page.locator(c('settings-group-PC-1360')).locator('.calcu-settings-label')).toHaveText(['ROM', 'Preset']);
    await expect(page.locator(c('settings-group-PC-1500')).locator('.calcu-settings-label')).toHaveText(['Default', 'ROM', 'Preset']);
    await expect(page.locator(c('settings-group-PC-1600')).locator('.calcu-settings-label')).toHaveText(['ROM', 'Preset']);
    const last = await box(page, 'setting-preset-PC-1600-reset');
    expect(last.x + last.width).toBeLessThanOrEqual(390);
    await page.setViewportSize({ width: 844, height: 390 });   // two columns
    await expect.poll(async () => {
      const [a, b] = [await box(page, 'settings-group-PC-1261'), await box(page, 'settings-group-PC-1350')];
      return a.y === b.y && b.x > a.x + a.width;
    }).toBe(true);
    await page.setViewportSize({ width: 390, height: 844 });
    await page.locator(c('settings-back')).tap();
    await page.locator(c('settings-close')).tap();
    await expect(dialog(page)).toHaveCount(0);
  });
});
