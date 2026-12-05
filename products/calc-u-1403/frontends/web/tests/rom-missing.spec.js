const { test, expect } = require('@playwright/test');
const { c } = require('./helpers');

// The ROM lookup on the Calc-U-1403 web client: the worker fetches the
// bundle (dist/files.json) at init and the engine looks the ROMs up there,
// model by model. When no model has all its files (the PC-1403H and
// PC-1403 share theirs, the PC-1401 and PC-1402 theirs) the page shows
// the lookup's text in place of the calculator (the shell's roms-missing:
// no control bar and no Machine menu, Help and About work).

test.describe.configure({ timeout: 45000 });

const fatal = (page) => page.locator(c('roms-missing'));
const ready = (page) => page.locator('.calcu-client[data-ready=true]');
const FILES = ['PC1403-INTROM.bin', 'PC1403-BANK08.bin', 'PC1403-BANK09.bin', 'PC1403-BANK0A.bin', 'PC1403-BANK0B.bin'];

test('an empty bundle names the PC-1403H and the PC-1403, their five files and shows no calculator', async ({ page }) => {
  await page.route('**/files.json', async (route) => {
    const response = await route.fetch();
    const files = await response.json();
    files.bundle = [];
    await route.fulfill({ response, json: files });
  });
  await page.goto('./');
  await expect(fatal(page)).toBeVisible({ timeout: 30000 });
  for (const f of FILES) await expect(fatal(page)).toContainText(f);
  // The models the page draws; the lines left-aligned with their indents.
  const text = await fatal(page).innerText();
  expect(text.startsWith('Calc-U-1403 cannot start: no model has all its ROM files.\n\nThe PC-1403H and the PC-1403 need:\n  PC1403-INTROM.bin  missing\n')).toBe(true);
  expect(await fatal(page).evaluate((e) => [getComputedStyle(e).textAlign, getComputedStyle(e).whiteSpace]))
    .toEqual(['left', 'pre-wrap']);
  if (process.env.CALCU1403_WEB_SHOTS) await page.screenshot({ path: `${process.env.CALCU1403_WEB_SHOTS}/web-roms-missing.png` });
  await expect(ready(page)).toHaveCount(0);
  // No faceplate, no bar, no Machine menu; About works.
  await expect(page.locator('.calcu-face')).toHaveCount(0);
  await expect(page.locator(c('control-bar'))).toHaveCount(0);
  await expect(page.locator(c('menu-machine'))).toHaveCount(0);
  await page.locator(c('menu-help')).click();
  await page.locator(c('item-about')).click();
  await expect(page.locator(c('about-dialog'))).toContainText('Calc-U-1403');
});

test('a bad ROM file is named', async ({ page }) => {
  // Without the PC-1401's files, so that no model runs; a truncated
  // response: the file is there but too short.
  await page.route('**/files.json', async (route) => {
    const response = await route.fetch();
    const files = await response.json();
    files.bundle = files.bundle.filter((f) => !f.startsWith('PC1401-'));
    await route.fulfill({ response, json: files });
  });
  await page.route('**/bundle/PC1403-BANK0A.bin', async (route) => {
    const response = await route.fetch();
    const body = await response.body();
    await route.fulfill({ response, body: body.subarray(0, body.length - 1) });
  });
  await page.goto('./');
  await expect(fatal(page)).toContainText('PC1403-BANK0A.bin  wrong size (16383 bytes, expected 16384 bytes)', { timeout: 30000 });
  await expect(ready(page)).toHaveCount(0);
});

// tests/rom_missing_build.sh (CTest CalcU1403RomMissingBuild, Longer): a
// dist/ built from a ROM folder without one file; CALCU1403_ROM_TAKEN_AWAY
// names it.
test('build_with_one_rom_file_taken_away_names_it', async ({ page }) => {
  const missing = process.env.CALCU1403_ROM_TAKEN_AWAY;
  test.skip(!missing, 'only from tests/rom_missing_build.sh');
  await page.goto('./');
  await expect(fatal(page)).toContainText(missing, { timeout: 30000 });
  await expect(ready(page)).toHaveCount(0);
});
