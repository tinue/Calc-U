const { test, expect } = require('@playwright/test');
const h = require('./helpers-1403');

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
  await h.takesKeys(page);
  // BASIC mode (RUN), then a line typed on the host keyboard.
  await h.click(page, 'basic');
  await h.waitForScreen(page, />/);
  await expect.poll(() => h.indicators(page)).toContain('RUN');
  await h.takesKeys(page);   // RUN lights before the mode change ends
  await page.locator('.calcu-client').focus();
  await page.keyboard.type('10 PRINT 1', { delay: 80 });
  await h.waitForScreen(page, /10 PRINT 1/);
});

// The POWER switch: a click draws its OFF overlay and the machine, waiting
// for a key, powers down (the display goes off); a second click sets it ON:
// the art as it is, and the machine wakes.
test('the POWER switch off and on', async ({ page }) => {
  await h.gotoReady(page);
  await h.clearMemory(page);
  const power = page.locator('.calcu-key[data-switch="power"]');
  await expect(power).toHaveAttribute('aria-pressed', 'true');
  const box = await power.boundingBox();
  const at = { x: box.x + box.width / 2, y: box.y + box.height / 2 };
  // The art's pixel where the slider is at ON.
  const pixel = () => page.evaluate(({ x, y }) => {
    const c = document.querySelector('.calcu-face-art');
    const r = c.getBoundingClientRect();
    const k = c.width / r.width;
    return Array.from(c.getContext('2d').getImageData(Math.round((x - r.left) * k), Math.round((y - r.top) * k), 1, 1).data);
  }, { x: at.x, y: box.y + box.height * 0.3 });
  const on = await pixel();
  await page.mouse.click(at.x, at.y);
  await expect(power).toHaveAttribute('aria-pressed', 'false');
  await expect.poll(pixel).not.toEqual(on);
  await expect.poll(async () => (await h.display(page)).on).toBe(false);
  await page.mouse.click(at.x, at.y);
  await expect(power).toHaveAttribute('aria-pressed', 'true');
  await expect.poll(pixel).toEqual(on);
  await expect.poll(async () => (await h.display(page)).on).toBe(true);
  await h.waitForScreen(page, /0\./);
});

// The PC-1261's slide switch: each click moves it one position on, turning at
// its ends, and draws that position's overlay; at OFF the machine is off.
test('the slide switch of the PC-1261', async ({ page }) => {
  await h.gotoReady(page);
  await h.pickModel(page, 'PC-1261');
  const slide = page.locator('.calcu-key[data-switch="slide"]');
  await expect(slide).toHaveAttribute('data-position', 'run');
  const box = await slide.boundingBox();
  const art = () => page.evaluate(({ x, y, w, h: height }) => {
    const c = document.querySelector('.calcu-face-art');
    const r = c.getBoundingClientRect();
    const k = c.width / r.width;
    return c.getContext('2d').getImageData(Math.round((x - r.left) * k), Math.round((y - r.top) * k),
      Math.round(w * k), Math.round(height * k)).data.join();
  }, { x: box.x, y: box.y, w: box.width, h: box.height });
  const seen = { run: await art() };
  for (const at of ['pro', 'rsv', 'pro', 'run', 'off', 'run']) {
    await page.mouse.click(box.x + box.width / 2, box.y + box.height / 2);
    await expect(slide).toHaveAttribute('data-position', at);
    await expect.poll(async () => (await h.display(page)).on).toBe(at !== 'off');
    if (seen[at]) await expect.poll(art).toBe(seen[at]);
    else {
      await expect.poll(async () => Object.values(seen).includes(await art())).toBe(false);
      seen[at] = await art();
    }
    if (at !== 'off') await expect.poll(() => h.indicators(page)).toContain(at.toUpperCase());
  }
});

test('the indicators: DRG, SHIFT and the mode', async ({ page }) => {
  await h.gotoReady(page);
  await h.clearMemory(page);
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

// File ▸ Load Program… through More: the chooser offers the program files;
// a BASIC program loads at once and runs.
test('Load Program… through More loads', async ({ page }) => {
  await h.gotoReady(page);
  await h.clearMemory(page);
  await h.click(page, 'basic');   // RUN
  await expect.poll(() => h.indicators(page)).toContain('RUN');
  const fc = await h.chooseProgram(page);
  expect(await fc.element().evaluate((e) => e.accept)).toBe('.bas,.bbin,.tap,.img,.wav,.bin,.asm');
  await fc.setFiles({ name: 'six.bas', mimeType: 'text/plain', buffer: Buffer.from('10 PRINT 6*7\n') });
  await expect(page.locator(h.c('notice'))).toHaveCount(0);
  await page.locator('.calcu-client').focus();
  await page.keyboard.type('RUN', { delay: 80 });
  await page.keyboard.press('Enter');
  await h.waitForScreen(page, /42/);
});

// An assembly source chosen in Load Program…: assembled in the page's
// engine into the file with the CE-140F header, which loads as that file does.
test('Load Program… assembles a source', async ({ page }) => {
  await page.setViewportSize({ width: 1280, height: 1000 });
  await h.gotoReady(page);
  await h.clearMemory(page);
  const chooser = await h.chooseProgram(page);
  const source = '.cpu sc61860\n.machine pc1403, pc1403h\n.org 0xE030\n        lidp 0xE100\n        lia 0x5A\n        std\n        rtn\n';
  await chooser.setFiles({ name: 'store.asm', mimeType: 'text/plain', buffer: Buffer.from(source) });
  const loaded = page.locator('.calcu-inspector-output');
  await expect(loaded).toContainText('store.ce140f.bin: Loaded');
  await expect(loaded).toContainText('CALL &E030');
  await expect(page.locator(h.c('notice'))).toHaveCount(0);
});

// A preset chosen together with the .bas it names loads both.
test('a preset with an uploaded .bas loads', async ({ page }) => {
  const bas = { name: 'six.bas', mimeType: 'text/plain', buffer: Buffer.from('10 PRINT 6*7\n') };
  const preset = { name: 'six.pc1403h', mimeType: 'text/plain',
    buffer: Buffer.from('format-version: 2\nmodel: PC-1403H\nkeys:\n  - key: enter\nprogram: { file: six.bas }\n') };
  await h.gotoReady(page);
  await h.notBusy(page);
  const chooser = page.waitForEvent('filechooser');
  await page.locator(h.c('menu-file')).click();
  await page.locator(h.c('item-load-preset')).click();
  const fc = await chooser;
  expect(await fc.element().evaluate((e) => e.accept)).toBe('.pc1500,.pc1500a,.pc1600,.pc1403h,.pc1403,.pc1401,.pc1402,.pc1421,.pc1360,.pc1261,.pc1460,.pc1350,.pc1350j,.bas,.bbin,.bin,.tap,.img,.wav,.yaml');
  await fc.setFiles([bas, preset]);
  await h.waitForScreen(page, /^\s*0\.\s*$/);
  await h.notBusy(page);
  await expect(page.locator(h.c('notice'))).toHaveCount(0);
  await h.click(page, 'basic');   // RUN
  await expect.poll(() => h.indicators(page)).toContain('RUN');
  await h.takesKeys(page);   // RUN lights before the mode change ends
  await page.locator('.calcu-client').focus();
  await page.keyboard.type('RUN', { delay: 80 });
  await page.keyboard.press('Enter');
  await h.waitForScreen(page, /42/);
});

// BEEP reaches the page as sound at the machine's rate: the session opens
// the sink on the first sound after silence (the library's audio worklet
// plays it; it takes the samples over, so only their messages are counted).
test('BEEP sounds', async ({ page }) => {
  await h.recordMessages(page);
  await h.gotoReady(page);
  await h.clearMemory(page);
  await h.click(page, 'basic');
  await h.waitForScreen(page, />/);
  await page.locator('.calcu-client').focus();
  await page.keyboard.type('BEEP 2', { delay: 80 });
  await page.keyboard.press('Enter');
  const sounds = () => page.evaluate(() => window.__calcuReceived.filter((m) => m && m.kind === 'sound').length);
  await expect.poll(sounds, { timeout: 20000 }).toBeGreaterThan(0);
  const rates = await page.evaluate(() =>
    window.__calcuReceived.filter((m) => m && m.kind === 'sound-start').map((m) => m.value));
  expect(rates).toContain(48000);
});
