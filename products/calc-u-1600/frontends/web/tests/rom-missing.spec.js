const { test, expect } = require('@playwright/test');
const { c } = require('./helpers');

// The ROM lookup on the Calc-U-1600 web client: the worker
// fetches the bundle (dist/files.json) at init and the engine looks the ROMs
// up there, model by model. A model, variant or peripheral whose files are
// not all good is left out. When no model runs the page shows the lookup's
// text in place of the calculator (the shell's roms-missing: no control bar
// and no Machine menu, Help and About work, no "stopped" title).

test.describe.configure({ timeout: 45000 });

const fatal = (page) => page.locator('[data-calcu=roms-missing]');
const ready = (page) => page.locator('.calcu-client[data-ready=true]');
const models = async (page) => (await page.locator(c('bar-model')).locator('option').allTextContents());

// The page with the bundle's file list changed by `keep`.
const bundleOf = (page, keep) => page.route('**/files.json', async (route) => {
  const response = await route.fetch();
  const files = await response.json();
  files.bundle = files.bundle.filter(keep);
  await route.fulfill({ response, json: files });
});

test('no_model_runs_shows_the_text_and_no_calculator', async ({ page }) => {
  // Only the PC-1500A04's ROM, and that truncated: the file is there but too short.
  await bundleOf(page, (f) => !/^PC1600-|^PC-1500_A0[13]|^PC1403-|^PC1401-|^PC1360-/.test(f));
  await page.route('**/bundle/PC-1500_A04.ROM', async (route) => {
    const response = await route.fetch();
    const body = await response.body();
    await route.fulfill({ response, body: body.subarray(0, body.length - 1) });
  });
  await page.goto('./');
  await expect(fatal(page)).toContainText('PC-1500_A04.ROM  wrong size (16383 bytes, expected 16384 bytes)', { timeout: 30000 });
  await expect(fatal(page)).toContainText('PC1600-P0-B0-new.bin  missing');
  await expect(fatal(page)).toContainText('The PC-1403H and the PC-1403 need:\n  PC1403-INTROM.bin  missing');
  await expect(fatal(page)).toContainText('Calc-U-1600 cannot start: no model has all its ROM files.');
  expect(await fatal(page).evaluate((e) => getComputedStyle(e).textAlign)).toBe('left');
  await expect(ready(page)).toHaveCount(0);
  // No faceplate, no bar, no Machine menu; About works.
  await expect(page.locator('.calcu-face')).toHaveCount(0);
  await expect(page.locator('[data-calcu=control-bar]')).toHaveCount(0);
  await expect(page.locator('[data-calcu=menu-machine]')).toHaveCount(0);
  await expect(page.getByText('Calc-U-1600 stopped')).toHaveCount(0);
  await page.locator('[data-calcu=menu-help]').click();
  await page.locator('[data-calcu=item-about]').click();
  await expect(page.locator('[data-calcu=about-dialog]')).toContainText('Calc-U-1600');
});

test('model_without_its_rom_files_is_left_out', async ({ page }) => {
  await bundleOf(page, (f) => !/^PC1600-P0-B0-/.test(f));
  await page.goto('./');
  await expect(ready(page)).toHaveCount(1, { timeout: 30000 });
  await expect(fatal(page)).toHaveCount(0);
  expect(await models(page)).toEqual(['1500', '1500A', '1403H', '1403', '1401', '1402', '1360']);
});

// tests/rom_missing_build.sh (CTest CalcU1600RomMissingBuild, Longer): a
// dist/ built from a ROM folder without the PC-1600's files of P0-B0.
test('build_with_rom_files_taken_away_leaves_the_model_out', async ({ page }) => {
  test.skip(!process.env.CALCU1600_ROM_TAKEN_AWAY, 'only from tests/rom_missing_build.sh');
  await page.goto('./');
  await expect(ready(page)).toHaveCount(1, { timeout: 30000 });
  expect(await models(page)).toEqual(['1500', '1500A', '1403H', '1403', '1401', '1402', '1360']);
});
