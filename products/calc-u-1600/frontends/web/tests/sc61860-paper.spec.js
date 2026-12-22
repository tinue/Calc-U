const { test, expect } = require('@playwright/test');
const h = require('./helpers-1403');
const { c } = h;

// The panels' row of a desktop window: the INSPECTOR (Pointers shows the
// system RAM's pointers) and the paper beside it, at 2:1. The CE-126P comes in with its place control on
// the paper's header; it owns the paper then, FEED on the paper's row;
// LPRINT puts its line on the paper, the text view shows it.

test.describe.configure({ timeout: 90000 });

test('the INSPECTOR and the CE-126P on the paper', async ({ page }) => {
  await page.setViewportSize({ width: 1280, height: 1000 });
  await h.gotoReady(page);
  const inspector = page.locator('[data-panel=inspector]');
  const paper = page.locator('[data-panel=paper]');
  await expect(inspector).toBeVisible();
  await expect(inspector.locator('button[title=Clear]')).toBeVisible();
  await inspector.locator('button', { hasText: 'Pointers' }).click();
  await expect(page.locator('.calcu-inspector-output')).toContainText('BASIC start');
  await expect(paper).toBeVisible();
  const i = await inspector.boundingBox();
  const p = await paper.boundingBox();
  expect(i.x).toBeLessThan(p.x);
  expect(i.width).toBeGreaterThan(p.width);
  await expect(page.locator(c('paper-hint'))).toHaveText('No printer attached.');

  await page.locator(c('bar-place-printer')).click();
  await expect(paper).toHaveAttribute('data-owner', 'CE-126P', { timeout: 30000 });
  await expect(page.locator(c('paper-control-FEED'))).toBeVisible();

  await h.waitForScreen(page, /MEMORY ALL CLEAR/);
  await h.click(page, 'enter');
  await h.waitForScreen(page, /^\s*0\.\s*$/);
  await h.takesKeys(page);
  await h.click(page, 'basic');
  await expect.poll(() => h.indicators(page)).toContain('RUN');
  await h.takesKeys(page);   // RUN lights before the mode change ends
  await page.locator('.calcu-client').focus();
  await page.keyboard.type('LPRINT "AB"', { delay: 300 });
  await page.keyboard.press('Enter');
  await expect(paper).toHaveAttribute('data-empty', 'false', { timeout: 30000 });
  await page.locator(c('paper-view')).click();
  await expect(page.locator(c('paper-text'))).toContainText('AB');
  // Out again: the paper stays under the printer's name, dimmed; FEED goes.
  await page.locator(c('bar-place-printer')).click();
  await expect(page.locator(c('paper-owner'))).toHaveAttribute('data-connected', 'false', { timeout: 30000 });
  await expect(page.locator(c('paper-owner'))).toHaveText('CE-126P');
  await expect(page.locator(c('paper-text'))).toContainText('AB');
  await expect(page.locator(c('paper-control-FEED'))).toHaveCount(0);
});

// File ▸ Examples ▸ Printer ▸ the character table: the preset plugs the
// CE-126P in, loads its listing and runs it; the header line comes first.
test('an example prints on the CE-126P', async ({ page }) => {
  await page.setViewportSize({ width: 1280, height: 1000 });
  await h.gotoReady(page);
  await page.locator(c('menu-file')).click();
  await page.locator(c('item-examples')).hover();
  await page.locator(c('item-examples-Printer')).hover();
  await page.locator(c('item-example-examples:printer/ce126p-charset.pc1403h')).click();
  await expect(page.locator('[data-panel=paper]')).toHaveAttribute('data-owner', 'CE-126P', { timeout: 30000 });
  await page.locator(c('paper-view')).click();
  await expect(page.locator(c('paper-text'))).toContainText('0123456789ABCDEF', { timeout: 60000 });
});

// The CE-126P brings its cassette onto the bar: the Blank tape goes in, CSAVE
// of a line records onto it while the relay runs (the counter lit), then the counter
// stands at the recording's length and Name & Save is there. Taken out, the
// printer takes its cassette with it.
test('the CE-126P records CSAVE on its cassette', async ({ page }) => {
  await page.setViewportSize({ width: 1280, height: 1000 });
  await h.gotoReady(page);
  const tape = page.locator(c('bar-tape-cassette'));
  await expect(tape).toHaveCount(0);
  await page.locator(c('bar-place-printer')).click();
  await expect(tape).toBeVisible({ timeout: 30000 });
  await expect(tape.locator('.calcu-bar-label')).toHaveText('Cassette:');
  const counter = tape.locator('.calcu-tape-counter');
  await expect(counter).toHaveText('0:00');
  await expect(page.locator(c('name-and-save-cassette'))).toBeDisabled();
  await page.locator(c('media-picker-cassette')).selectOption({ label: 'Blank' });
  await expect(page.locator(c('name-and-save-cassette'))).toBeEnabled({ timeout: 30000 });

  await h.waitForScreen(page, /MEMORY ALL CLEAR/);
  await h.click(page, 'enter');
  await h.waitForScreen(page, /^\s*0\.\s*$/);
  await h.takesKeys(page);
  // A line to save (with no program CSAVE does nothing), typed in PRO mode.
  const toMode = async (m) => {
    for (let i = 0; i < 3 && !(await h.indicators(page)).includes(m); ++i) {
      await h.click(page, 'basic');
      await h.takesKeys(page);
    }
    await expect.poll(() => h.indicators(page)).toContain(m);
  };
  await toMode('PRO');
  await page.locator('.calcu-client').focus();
  await page.keyboard.type('10 END', { delay: 300 });
  await page.keyboard.press('Enter');
  await h.takesKeys(page);
  await toMode('RUN');
  await page.locator('.calcu-client').focus();
  await page.keyboard.type('CSAVE "A"', { delay: 300 });
  await page.keyboard.press('Enter');
  await expect(counter).toHaveClass(/\bon\b/, { timeout: 30000 });
  await expect(counter).not.toHaveClass(/\bon\b/, { timeout: 60000 });
  await expect(counter).toHaveText(/● 0:0[89]/);

  await page.locator(c('bar-place-printer')).click();
  await expect(tape).toHaveCount(0, { timeout: 30000 });
});
