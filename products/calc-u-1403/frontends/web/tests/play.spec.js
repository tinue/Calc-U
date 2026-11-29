const { test, expect } = require('@playwright/test');
const h = require('./helpers');

// The PC-1403H on the Web page: a cold boot asks to clear the memory, ENTER
// answers it, a BASIC line typed from the host keyboard reaches the
// machine. At the server root, the first one also under the sub-path
// (playwright.config.js).

test.describe.configure({ timeout: 90000 });

test('cold boot, ENTER, a typed line', async ({ page }) => {
  await h.gotoReady(page);
  // A fresh start is a cold boot: the machine asks first.
  await h.waitForScreen(page, /MEMORY ALL CLEAR O\.K\.\?/);
  await expect(page.locator('.calcu-face[data-model="PC-1403H"]')).toHaveCount(1);
  // ENTER on the faceplate answers it: the calculator's 0.
  await h.click(page, 'enter');
  await h.waitForScreen(page, /^\s*0\.\s*$/);
  // BASIC mode (RUN), then a line typed on the host keyboard.
  await h.click(page, 'basic');
  await h.waitForScreen(page, />/);
  await expect.poll(() => h.indicators(page)).toContain('RUN');
  await page.locator('.calcu-client').focus();
  await page.keyboard.type('10 PRINT 1', { delay: 80 });
  await h.waitForScreen(page, /10 PRINT 1/);
});

test('the indicators: DRG, SHIFT and the mode', async ({ page }) => {
  await h.gotoReady(page);
  await h.waitForScreen(page, /MEMORY ALL CLEAR/);
  await h.click(page, 'enter');
  await h.waitForScreen(page, /0\./);
  await expect.poll(() => h.indicators(page)).toEqual(expect.arrayContaining(['CAL', 'DE', 'G']));
  // SHIFT lights its indicator; with ·, DRG turns the angle mode to RAD.
  await h.click(page, 'shift');
  await expect.poll(() => h.indicators(page)).toContain('SHIFT');
  await h.click(page, 'dot');
  await expect.poll(() => h.indicators(page)).toContain('RAD');
  await expect.poll(() => h.indicators(page)).not.toContain('DE');
  // The faceplate draws the lit LCD: its canvas over the art's glass.
  await expect(page.locator('[data-calcu=lcd]')).toHaveCount(1);
});
