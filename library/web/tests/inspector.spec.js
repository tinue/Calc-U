const { test, expect } = require('@playwright/test');
const { open, request, send } = require('./helpers');

// The INSPECTOR of the React component set, ShellInspector, on the test
// product's session with the library's DebuggerPart and the machine's test
// views (TestMachine::offerInspector): the pills from `inspector-menu`, a
// view's text from `inspector-view`, the product's button before Clear.
// Chromium and WebKit.

test('the inspector draws the machine\'s views and shows them as text', async ({ page }) => {
  await open(page, 'Test-A', 'width=480&height=1200');
  const panel = page.locator('.calcu-test-inspector [data-panel=inspector]');
  const out = panel.locator('.calcu-inspector-output');
  // Left to right: the view pill, Memory, Dump, the product's, Clear.
  await expect(panel.locator('.calcu-panel-buttons > *')).toHaveText(['Presses', 'Memory ▾', 'Dump ▾', '', 'Own', '']);
  await expect(panel.locator('button[title=Clear]')).toBeVisible();
  await panel.locator('button', { hasText: 'Memory' }).click();
  await expect(panel.locator('.calcu-pillmenu-list .calcu-menu-item')).toHaveText(['Keys Down']);
  await page.keyboard.press('Escape');
  await panel.locator('button', { hasText: 'Dump' }).click();
  const program = panel.locator('.calcu-pillmenu-list .calcu-menu-item');
  await expect(program).toHaveText(['Program']);
  await expect(program).toHaveAttribute('aria-disabled', 'true');   // the machine runs no program
  await page.keyboard.press('Escape');
  await panel.locator('button[data-view=presses]').click();
  await expect(out).toHaveText('── Presses ──\npresses: 0');
  await panel.locator('[data-calcu=test-inspector-own]').click();
  await expect(out).toHaveText('── Presses ──\npresses: 0\nown text');
  await panel.locator('button[title=Clear]').click();
  await expect(out).toHaveText('');
  // The requests themselves.
  const menu = (await request(page, 'inspector-menu')).value;
  expect(menu.entries.map((e) => `${e.name}:${e.group}:${e.enabled}`)).toEqual(['presses:pill:true', 'keys:memory:true', 'program:dump:false']);
  expect((await request(page, 'inspector-view', { view: 'nothing' })).reason).toBe('No view nothing. The views: presses, keys, program.');
});

test('the inspector\'s text shrinks to its width, between its size and 7 px', async ({ page }) => {
  await open(page, 'Test-A', 'width=480&height=1200');
  const panel = page.locator('.calcu-test-inspector [data-panel=inspector]');
  const out = panel.locator('.calcu-inspector-output');
  await panel.locator('button[data-view=presses]').click();
  await expect(out).toHaveText('── Presses ──\npresses: 0');
  const size = () => out.evaluate((el) => parseFloat(getComputedStyle(el).fontSize));
  expect(await size()).toBe(11);
  const fitsAt = (width) => panel.evaluate((el, w) => { el.style.width = w; el.style.flex = 'none'; }, width);
  // "── Presses ──" is 13 characters, 0.6 em each: 85.8 px at 11 px.
  await fitsAt('96px');   // 96 less the padding (16) and borders: room for about 10 px
  await expect.poll(size).toBeLessThan(11);
  expect(await size()).toBeGreaterThanOrEqual(7);
  await fitsAt('40px');
  await expect.poll(size).toBe(7);
  await fitsAt('400px');
  await expect.poll(size).toBe(11);
});

test('the inspector shows the log, behind a clear that came with it', async ({ page }) => {
  await open(page, 'Test-A', 'width=480&height=1200');
  const out = page.locator('.calcu-test-inspector .calcu-inspector-output');
  await send(page, 'tp.log', { text: 'one' });
  await send(page, 'tp.log', { text: 'two' });
  await expect(out).toHaveText('one\ntwo');
  await send(page, 'tp.log', { text: 'Preset p.yaml: model-a', clear: 'yes' });
  await expect(out).toHaveText('Preset p.yaml: model-a');
});
