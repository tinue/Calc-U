const { test, expect } = require('@playwright/test');
const h = require('./helpers');
const { c, items } = h;

// The Calc-U-1600 Web page put together from the React set's shell, found
// by the shell's names (library/shell/ObjectNames.hpp). Chromium and WebKit
// (playwright.config.js: shell-chromium, shell-webkit). The Qt6 window's
// cases are CalcU1600QtTests.

test.describe.configure({ timeout: 90000 });

const TALL = { width: 1280, height: 1000 };

test('the web menus', async ({ page }) => {
  await h.gotoReady(page);
  const menus = await page.locator(`${c('menu-bar')} > div > button`).allTextContents();
  expect(menus).toEqual(['File', 'Edit', 'Machine', 'Help']);
  // Load Preset… and Examples ▸ are two items; the program files; the
  // media items; Settings…; no Host Drive…, Unmount, Quit.
  expect(await items(page, 'file')).toEqual(['load-preset', 'examples', 'load-program',
    'import-media', 'saved-media', 'settings']);
  expect(await items(page, 'edit')).toEqual(['copy-screen', 'paste-text']);
  expect(await items(page, 'machine')).toEqual(['model', 'peripherals', 'reset', 'cold-boot', 'resume']);
  expect(await items(page, 'help')).toEqual(['help', 'show-app-log', 'about']);
  // The model's variants on the PC-1500 and the PC-1600 (the variant menu's labels).
  await h.pickModel(page, 'PC-1600');
  await page.locator(c('menu-machine')).click();
  await expect(page.locator(c('item-variants-model'))).toContainText('ROM Version');
  await page.locator(c('menu-machine')).click();
  await h.pickModel(page, 'PC-1500');
  await page.locator(c('menu-machine')).click();
  await expect(page.locator(c('item-variants-model'))).toContainText('ROM Revision');
});

// The page binds no shortcut to a menu item; the
// keys stay the browser's.
test('no shortcut is bound', async ({ page }) => {
  await h.gotoReady(page);
  await h.notBusy(page);
  await page.evaluate(() => {
    const shell = document.querySelector('.calcu-client').calcuShell;
    window.__busySeen = false;
    shell.subscribe(() => { const b = shell.getState().topics.busy; if (b && b.operationRuns) window.__busySeen = true; });
  });
  const prevented = await page.evaluate(() => {
    const mac = /Mac|iPhone|iPad|iPod/.test(navigator.platform || navigator.userAgent);
    const root = document.querySelector('.calcu-client');
    return [['r', 'KeyR', false], ['r', 'KeyR', true], [',', 'Comma', false], ['c', 'KeyC', false]].map(([key, code, shift]) => {
      const e = new KeyboardEvent('keydown', { key, code, shiftKey: shift, ctrlKey: !mac, metaKey: mac, bubbles: true, cancelable: true });
      root.dispatchEvent(e);
      return e.defaultPrevented;
    });
  });
  expect(prevented).toEqual([false, false, false, false]);
  await page.waitForTimeout(500);
  expect(await page.evaluate(() => window.__busySeen)).toBe(false);
  await expect(page.locator(c('settings-dialog'))).toHaveCount(0);
});

// The library's bar fit (calcuShellBarFit, C++ shell::barFit), as on
// Calc-U-59: under a wide faceplate the bar is as wide as the faceplate,
// centred under it, with its labels; where the controls with them need
// more than the faceplate gives, the labels go, and the bar is as wide as
// the faceplate or the controls need, never wider than the window.
test('the control bar fits the faceplate', async ({ page }) => {
  await page.setViewportSize(TALL);
  await h.gotoReady(page);
  await page.locator(c('bar-place-printer')).click();
  await expect(page.locator(c('bar-media-cassette-recorder'))).toBeVisible({ timeout: 30000 });
  const label = page.locator(`${c('bar-media-cassette-recorder')} .calcu-bar-label`);
  const box = async (sel) => page.locator(sel).boundingBox();
  let face = await box('.calcu-face'), bar = await box('.calcu-controlbar');
  expect(Math.abs(bar.width - face.width)).toBeLessThanOrEqual(1);
  expect(Math.abs(bar.x - face.x)).toBeLessThanOrEqual(1);
  await expect(label).toBeVisible();
  await expect(page.locator(c('control-bar'))).not.toHaveClass(/calcu-shell-compact/);
  // Narrow: the faceplate is narrower than the controls with their labels.
  await page.setViewportSize({ width: 560, height: 1000 });
  await expect(page.locator(c('control-bar'))).toHaveClass(/calcu-shell-compact/);
  await expect(label).toBeHidden();
  face = await box('.calcu-face');
  bar = await box('.calcu-controlbar');
  const client = await box('.calcu-client');
  expect(bar.width).toBeGreaterThanOrEqual(face.width - 1);
  expect(bar.width).toBeLessThanOrEqual(client.width + 0.5);
  // Wide again: the labels come back.
  await page.setViewportSize(TALL);
  await expect(label).toBeVisible();
});

// A window too narrow for the whole bar: the CE-158, then the printer, then
// the model leave it (the menus have them), the slots stay where they are;
// wide again, they come back.
test('the control bar drops controls where it is too narrow', async ({ page }) => {
  await page.setViewportSize(TALL);
  await h.gotoReady(page);
  const model = page.locator(c('bar-model')), printer = page.locator(c('bar-place-printer'));
  const ce158 = page.locator(c('bar-place-interface')), slot = page.locator(c('bar-slot-slot-1'));
  await expect(model).toBeVisible();
  await expect(printer).toBeVisible();
  await expect(ce158).toBeVisible();
  const slotX = async () => (await slot.boundingBox()).x - (await page.locator('.calcu-controlbar').boundingBox()).x;
  const wide = await slotX();
  for (let width = 700; width >= 260; width -= 10) {
    await page.setViewportSize({ width, height: 600 });
    await page.evaluate(() => new Promise((r) => requestAnimationFrame(() => requestAnimationFrame(r))));
    const [m, p, i] = [await model.isVisible(), await printer.isVisible(), await ce158.isVisible()];
    // Right to left: a control goes only after every droppable right of it.
    if (!p) expect(i).toBe(false);
    if (!m) expect(p).toBe(false);
    await expect(slot).toBeVisible();
    const bar = await page.locator('.calcu-controlbar').boundingBox();
    const more = await page.locator(c('bar-more')).boundingBox();
    // Nothing cut off while the model is still there to go (narrower than
    // the bar without its droppable controls, it is clipped).
    if (m) expect(more.x + more.width).toBeLessThanOrEqual(bar.x + bar.width + 1);
  }
  await expect(ce158).toBeHidden();
  await expect(printer).toBeHidden();
  await expect(model).toBeHidden();
  await page.setViewportSize(TALL);
  await expect(model).toBeVisible();
  await expect(printer).toBeVisible();
  await expect(ce158).toBeVisible();
  expect(Math.abs((await slotX()) - wide)).toBeLessThanOrEqual(1);
});

// Every width settles: the labels never switch at every render (More's
// label is measured as the others are), nor the droppable controls, with
// the PC-1600's longest bar.
test('the control bar settles at every width', async ({ page }) => {
  const errors = [];
  page.on('pageerror', (e) => errors.push(e.message));
  await page.setViewportSize(TALL);
  await h.gotoReady(page);
  await h.pickModel(page, 'PC-1600');
  await page.locator(c('bar-place-printer')).selectOption({ label: 'CE-1600P' });
  await expect(page.locator(c('media-picker-floppy'))).toBeEnabled({ timeout: 30000 });
  for (let width = 1600; width >= 300; width -= 7) {
    await page.setViewportSize({ width, height: 1000 });
    await page.evaluate(() => new Promise((r) => requestAnimationFrame(() => requestAnimationFrame(r))));
  }
  await expect(page.locator(c('control-bar'))).toBeVisible();
  expect(errors).toEqual([]);
});

test('the control bar per model', async ({ page }) => {
  await page.setViewportSize(TALL);
  await h.gotoReady(page);
  // PC-1500A: the model picker, slot-1 without a number, the buttons CE-150
  // and CE-158; no disk; the tape controls once a CE-150 is plugged in.
  await expect(page.locator(c('bar-model'))).toBeVisible();
  await expect(page.locator(c('bar-slot-slot-1'))).toBeVisible();
  await expect(page.locator(`${c('bar-slot-slot-1')} .calcu-shell-slot-number`)).toHaveCount(0);
  await expect(page.locator(c('bar-slot-slot-2'))).toHaveCount(0);
  await expect(page.locator(c('bar-place-printer'))).toHaveText('CE-150');
  await expect(page.locator(c('bar-place-interface'))).toHaveText('CE-158');
  for (const none of ['bar-place-host-drive', 'bar-place-bus-rom', 'bar-disk-floppy', 'bar-media-cassette-recorder'])
    await expect(page.locator(c(none))).toHaveCount(0);
  await page.locator(c('bar-place-printer')).click();
  await expect(page.locator(c('bar-place-printer'))).toHaveAttribute('aria-pressed', 'true', { timeout: 30000 });
  await expect(page.locator(c('bar-media-cassette-recorder'))).toBeVisible();
  // PC-1600: "1:" and "2:", a printer picker with None, CE-150, CE-1600P,
  // the CE-158's button, no disk controls without the CE-1600P.
  await h.pickModel(page, 'PC-1600');
  await expect(page.locator(`${c('bar-slot-slot-1')} .calcu-shell-slot-number`)).toHaveText('1:');
  await expect(page.locator(`${c('bar-slot-slot-2')} .calcu-shell-slot-number`)).toHaveText('2:');
  await expect(page.locator(`${c('bar-place-printer')} option`)).toHaveText(['No printer', 'CE-150', 'CE-1600P']);
  await expect(page.locator(c('bar-place-interface'))).toHaveText('CE-158');
  await expect(page.locator(c('bar-disk-floppy'))).toHaveCount(0);
  await expect(page.locator(c('bar-media-cassette-recorder'))).toHaveCount(0);
  await page.locator(c('bar-place-printer')).selectOption({ label: 'CE-1600P' });
  await expect.poll(() => page.locator(c('bar-disk-floppy')).evaluate((e) => e.disabled), { timeout: 30000 }).toBe(false);
  await expect(page.locator(c('bar-media-cassette-recorder'))).toBeVisible();
  // The disk after the cassette: the cassette keeps its place.
  const x = async (n) => (await page.locator(c(n)).boundingBox()).x;
  expect(await x('bar-media-cassette-recorder')).toBeLessThan(await x('bar-disk-floppy'));
  // The CE-158 beside the CE-1600P: refused, with the machine's reason.
  await expect(page.locator(c('bar-place-interface'))).toHaveAttribute('aria-disabled', 'true');
});

test('the web settings', async ({ page }) => {
  await h.gotoReady(page);
  await h.menu(page, 'file', 'settings');
  const dialog = page.locator(c('settings-dialog'));
  await expect(dialog).toBeVisible();
  // Two pages: no folders, no serial ports, no debug server.
  await expect(dialog.locator('nav .calcu-settings-entry-text > span:first-child')).toHaveText(['General', 'Models']);
  await expect(dialog.locator('legend')).toHaveText(['Start', 'Sound', 'Saved files', 'App log']);
  await expect(dialog.locator(c('setting-storage-saved-media'))).toContainText("kept in this browser's storage");
  await page.locator(c('settings-page-models')).click();
  await expect(dialog.locator('tbody th'))
    .toHaveText(['PC-1261', 'PC-1350 / 1350J', 'PC-1360', 'PC-1401 / 1402', 'PC-1403 / 1403H', 'PC-1421', 'PC-1460', 'PC-1500 / 1500A', 'PC-1600']);
  // A startup preset by its description; the model by its name.
  const row = dialog.locator(c('setting-preset-PC-1500'));
  await row.selectOption({ label: 'CE-150 + CE-163F' }).catch(async () => {
    const labels = await row.locator('option').allTextContents();
    throw new Error(`options: ${labels.join(' | ')}`);
  });
  await page.locator(c('settings-page-general')).click();
  await dialog.locator(c('setting-startup-model')).selectOption('PC-1600');
  // Sound ▸ Volume: a slider, 50 until moved.
  const volume = dialog.locator(c('setting-sound-volume'));
  await expect(volume).toHaveAttribute('type', 'range');
  await expect(volume).toHaveValue('50');
  await volume.fill('30');
  await expect(dialog.locator(c('setting-sound-volume-shown'))).toHaveText('30');
  await expect.poll(async () => {
    const rows = ((await h.topic(page, 'settings')) || {}).rows || [];
    const v = (s, k) => (rows.find((r) => r.section === s && r.key === k) || {}).value;
    return [v('startup', 'model'), v('preset', 'PC-1500'), v('sound', 'volume')];
  }).toEqual(['PC-1600', 'examples:pc1500/startup/default-pc1500.pc1500', '30']);
  // Kept in Calc-U-1600.ini over a reload, once the file has reached the
  // browser's storage (IndexedDB "/persist", written a moment later).
  await expect.poll(() => page.evaluate(() => new Promise((resolve) => {
    const open = indexedDB.open('/persist');
    open.onsuccess = () => {
      const get = open.result.transaction('FILE_DATA').objectStore('FILE_DATA')
        .get('/persist/settings/Calc-U-1600/Calc-U-1600.ini');
      get.onsuccess = () => resolve(get.result && get.result.contents
        ? new TextDecoder().decode(get.result.contents) : '');
      get.onerror = () => resolve('');
    };
    open.onerror = () => resolve('');
  })), { timeout: 10000 }).toMatch(/PC-1600[\s\S]*default-pc1500|default-pc1500[\s\S]*PC-1600/);
  await page.reload();
  await expect(page.locator('.calcu-client[data-ready=true]')).toHaveCount(1, { timeout: 30000 });
  await expect(page.locator('.calcu-face[data-model="PC-1600"]')).toHaveCount(1, { timeout: 30000 });
  const keys = await page.evaluate(() => Object.keys(window.localStorage));
  expect(keys.filter((k) => k.startsWith('calcu1600/'))).toEqual([]);
});

// Settings ▸ Models ▸ Choose…: the preset is checked first; a file
// it names may come with it or from an earlier upload (the file cache), the
// preset itself is kept only once chosen.
test('a startup preset of my own', async ({ page }) => {
  const bas = { name: 'six.bas', mimeType: 'text/plain', buffer: Buffer.from('10 PRINT 6*7\n') };
  const preset = { name: 'run.pc1600', mimeType: 'text/plain',
    buffer: Buffer.from('format-version: 2\nmodel: PC-1600\nprogram: { file: six.bas }\nkeys:\n  - type: RUN\n  - expect: 42\n') };
  const value = async () => {
    const rows = ((await h.topic(page, 'settings')) || {}).rows || [];
    return (rows.find((r) => r.section === 'preset' && r.key === 'PC-1600') || {}).value;
  };
  const choose = async (files) => {
    await h.menu(page, 'file', 'settings');
    await page.locator(c('settings-page-models')).click();
    const row = page.locator(c('setting-preset-PC-1600'));
    const chooser = page.waitForEvent('filechooser');
    await row.selectOption({ label: 'Choose…' });
    await (await chooser).setFiles(files);
  };
  await h.gotoReady(page);
  await h.notBusy(page);
  const before = await value();
  // Alone, its file never chosen: refused, the setting unchanged.
  await choose([preset]);
  await expect(page.locator(c('notice'))).toContainText('cannot be the startup preset of the PC-1600', { timeout: 30000 });
  await expect(page.locator(c('notice'))).toContainText('which was neither chosen with it nor earlier');
  await page.locator(c('notice-ok')).click();
  expect(await value()).toBe(before);
  await page.locator(c('settings-close')).click();
  // Loaded once with its file: the file is kept, the preset is not.
  const chooser = page.waitForEvent('filechooser');
  await h.menu(page, 'file', 'load-preset');
  await (await chooser).setFiles([bas, preset]);
  await h.waitForScreen(page, /42/);
  await h.notBusy(page);
  // Now the preset alone passes and is kept.
  await choose([preset]);
  await expect.poll(value, { timeout: 30000 }).toBe('/persist/cache/run.pc1600');
  await expect(page.locator(c('notice'))).toHaveCount(0);
  const row = page.locator(c('setting-preset-PC-1600'));
  await expect(row.locator('option:checked')).toHaveText('run.pc1600');
  await page.locator(c('settings-page-general')).click();
  await page.locator(c('setting-startup-model')).selectOption('PC-1600');
  await expect.poll(async () => {
    const rows = ((await h.topic(page, 'settings')) || {}).rows || [];
    return (rows.find((r) => r.section === 'startup' && r.key === 'model') || {}).value;
  }).toBe('PC-1600');
  // A reload starts the PC-1600 with it, from the browser's storage (written a moment later).
  await page.waitForTimeout(1500);
  await page.reload();
  await expect(page.locator('.calcu-client[data-ready=true]')).toHaveCount(1, { timeout: 30000 });
  await h.waitForScreen(page, /42/);
  await expect(page.locator(c('notice'))).toHaveCount(0);
});

test('help and about', async ({ page }) => {
  await page.addInitScript(() => { window.__opened = []; window.open = (u) => { window.__opened.push(u); return null; }; });
  await h.gotoReady(page);
  await h.menu(page, 'help', 'help');
  await expect.poll(() => page.evaluate(() => window.__opened)).toEqual(['https://calc-u.org/1600/']);
  await h.menu(page, 'help', 'about');
  const about = page.locator(c('about-dialog'));
  await expect(about.locator(c('about-name'))).toHaveText('Calc-U-1600');
  await expect(about.locator(c('about-version'))).toContainText(/Version \d+\./);
  expect(await about.locator('a').evaluateAll((as) => as.map((a) => a.href))).toEqual([
    'https://github.com/tinue/Calc-U', 'https://github.com/tinue/Calc-U/issues']);
  await expect(about).toContainText('An emulator of the Sharp PC-1261, PC-1350, PC-1360, PC-1401/1402, PC-1403/1403H, PC-1421, PC-1460, PC-1500/1500A and PC-1600 pocket computers.');
  await about.locator(c('about-close')).click();
  await expect(about).toHaveCount(0);
});

test('panels only with room', async ({ page }) => {
  // A tall window: the faceplate, the bar, then the INSPECTOR and the paper.
  await page.setViewportSize(TALL);
  await h.gotoReady(page);
  const order = await page.locator(`${c('panel-area')} > [data-panel]`).evaluateAll((ps) => ps.map((p) => p.dataset.panel));
  expect(order).toEqual(['inspector', 'paper']);
  const face = await page.locator('.calcu-face').boundingBox();
  const bar = await page.locator(c('control-bar')).boundingBox();
  const panels = await page.locator(c('panel-area')).boundingBox();
  expect(bar.y).toBeGreaterThanOrEqual(face.y + face.height - 1);
  expect(panels.y).toBeGreaterThanOrEqual(bar.y + bar.height - 1);
  // The CE-158's printer panel while a CE-158 is plugged in.
  await page.locator(c('bar-place-interface')).click();
  await expect(page.locator('[data-panel=printer]')).toBeVisible({ timeout: 30000 });
  // A wide, short window: the calculator alone.
  await page.setViewportSize({ width: 1600, height: 700 });
  await expect(page.locator(c('panel-area'))).toHaveCount(0);
});

test('copy screen', async ({ page }) => {
  await page.addInitScript(() => {
    window.__copied = null;
    const clip = navigator.clipboard || {};
    Object.defineProperty(navigator, 'clipboard', { configurable: true, value: Object.assign(Object.create(clip), {
      write: async (list) => {
        const out = {};
        for (const item of list) for (const t of item.types) out[t] = await item.getType(t).then((b) => b.size);
        window.__copied = out;
      },
    }) });
  });
  await h.gotoReady(page);
  await h.waitForScreen(page, /NEW0\?/);
  await h.menu(page, 'edit', 'copy-screen');
  await expect.poll(() => page.evaluate(() => window.__copied), { timeout: 10000 }).not.toBeNull();
  const copied = await page.evaluate(() => window.__copied);
  expect(copied['image/png']).toBeGreaterThan(100);
  expect(copied['text/plain']).toBeGreaterThan(0);
});

// A clipboard that takes nothing: the screen is offered as a download, and
// the app log has the browser's errors.
test('copy screen refused by the browser', async ({ page }) => {
  const log = [];
  page.on('console', (m) => { if (m.type() === 'warning' && m.text().startsWith('[Calc-U] ')) log.push(m.text()); });
  await page.addInitScript(() => {
    const clip = navigator.clipboard || {};
    Object.defineProperty(navigator, 'clipboard', { configurable: true, value: Object.assign(Object.create(clip), {
      write: () => Promise.reject(new DOMException('no pictures', 'NotAllowedError')),
      writeText: () => Promise.reject(new DOMException('no text', 'NotAllowedError')),
    }) });
  });
  await h.gotoReady(page);
  await h.waitForScreen(page, /NEW0\?/);
  const download = page.waitForEvent('download');
  await h.menu(page, 'edit', 'copy-screen');
  expect((await download).suggestedFilename()).toBe('screen.png');
  await expect.poll(() => log).toEqual([
    "[Calc-U] The screen's picture was not copied: NotAllowedError: no pictures; " +
      'its text was not copied either: NotAllowedError: no text; offered as a download.',
  ]);
});

// The session refuses the screen's picture: nothing is copied or
// offered, the app log names the reason, and nothing is left unhandled.
test('copy screen without a picture', async ({ page }) => {
  const log = [];
  const uncaught = [];
  page.on('console', (m) => { if (m.type() === 'warning' && m.text().startsWith('[Calc-U] ')) log.push(m.text()); });
  page.on('pageerror', (e) => uncaught.push(String(e)));
  await page.addInitScript(() => {
    window.__wrote = 0;
    const clip = navigator.clipboard || {};
    Object.defineProperty(navigator, 'clipboard', { configurable: true, value: Object.assign(Object.create(clip), {
      write: async (list) => {
        window.__wrote += 1;
        for (const item of list) for (const t of item.types) await item.getType(t);
      },
    }) });
  });
  await h.gotoReady(page);
  await h.waitForScreen(page, /NEW0\?/);
  await page.evaluate(() => {
    const shell = document.querySelector('.calcu-client').calcuShell;
    const request = shell.request;
    shell.request = (name, args) => (name === 'c1600.screen-image'
      ? Promise.resolve({ done: false, reason: 'No screen to copy.', value: null }) : request(name, args));
  });
  await h.menu(page, 'edit', 'copy-screen');
  await expect.poll(() => log).toEqual(['[Calc-U] Copy Screen: No screen to copy.']);
  expect(uncaught).toEqual([]);
});

// A mouse click in the gap below a key, within 24
// pixels, presses that key; the shell's rule, the product's hit map.
test('a key under the pointer', async ({ page }) => {
  await page.setViewportSize(TALL);
  await h.gotoReady(page, '?model=PC-1600');
  await h.notBusy(page);
  await h.waitForScreen(page, />/);
  const key = await page.locator('.calcu-key[data-key="5"]').boundingBox();
  await page.mouse.move(key.x + key.width / 2, key.y + key.height + 3);
  await page.mouse.down();
  await expect(page.locator('.calcu-key[data-key="5"]')).toHaveAttribute('aria-pressed', 'true');
  await page.waitForTimeout(150);
  await page.mouse.up();
  await expect(page.locator('.calcu-key[data-key="5"]')).toHaveAttribute('aria-pressed', 'false');
  await h.waitForScreen(page, /5/);
});

// While a preset loads, the peripheral buttons and
// pickers, the disk picker and the tape controls are disabled; the model
// picker is not.
test('peripheral buttons, disk picker and tape controls disabled while loading', async ({ page }) => {
  await page.setViewportSize(TALL);
  await h.gotoReady(page, '?model=PC-1600');
  await h.notBusy(page);
  // The states the bar showed while the session said busy.
  await page.evaluate(() => {
    const shell = document.querySelector('.calcu-client').calcuShell;
    window.__whileBusy = [];
    const look = () => {
      const b = shell.getState().topics.busy;
      if (!b || !b.operationRuns) return;
      const q = (n) => document.querySelector(`[data-calcu="${n}"]`);
      const disabled = (n) => { const e = q(n); return e ? (e.disabled || e.getAttribute('aria-disabled') === 'true') : null; };
      window.__whileBusy.push({ printer: disabled('bar-place-printer'), iface: disabled('bar-place-interface'),
        disk: disabled('bar-disk-floppy'), tape: q('bar-media-cassette-recorder') ? !!q('bar-media-cassette-recorder').querySelector('fieldset:disabled') : null,
        model: disabled('bar-model') });
    };
    setInterval(look, 50);
  });
  await h.send(page, 'load-preset', { ref: 'examples:pc1600/plotter/rectangles-1600.pc1600' });
  await h.notBusy(page);
  const seen = await page.evaluate(() => window.__whileBusy.filter((s) => s.disk !== null && s.tape !== null));
  expect(seen.length).toBeGreaterThan(0);
  for (const s of seen) {
    expect(s.disk).toBe(true);
    expect(s.tape).toBe(true);
    expect(s.iface).toBe(true);
    expect(s.model).toBe(false);
  }
});

// Load Program… in File and the files it offers.
test('the program file items', async ({ page }) => {
  await h.gotoReady(page);
  await page.locator(c('menu-file')).click();
  await expect(page.locator(c('item-load-program'))).toHaveText(/Load Program…/);
  await page.locator(c('menu-file')).click();
  const chooser = page.waitForEvent('filechooser');
  await h.menu(page, 'file', 'load-program');
  const fc = await chooser;
  expect(await fc.element().evaluate((e) => e.accept)).toBe('.bas,.bbin,.tap,.img,.wav,.bin,.asm');
});

// The paper in its own window (the app page on a desktop): a popup with the
// same panel, the INSPECTOR alone in the row; closing it puts the paper
// back. Qt6's twin: paper_own_window_inspector_alone_in_the_row.
test('the paper in its own window and back', async ({ page }) => {
  await page.setViewportSize({ width: 1430, height: 1000 });
  await page.goto('app/');
  await expect(page.locator('.calcu-client[data-ready=true]')).toHaveCount(1, { timeout: 30000 });
  const paper = page.locator('[data-panel=paper]');
  await expect(paper).toBeVisible({ timeout: 15000 });
  const button = paper.locator(c('paper-window'));
  await expect(button).toHaveAttribute('aria-label', 'Open in Own Window');
  const [popup] = await Promise.all([page.waitForEvent('popup'), button.click()]);
  await expect(popup.locator(c('paper-panel'))).toBeVisible();
  await expect(popup.locator(c('paper-window'))).toHaveAttribute('aria-label', 'Back to Main Window');
  await expect(paper).toHaveCount(0);
  await expect(page.locator('[data-panel=inspector]')).toBeVisible();
  // The button puts it back too. It closes the window it is in, so the
  // click may not see its own end; the window's close is the proof.
  await Promise.all([popup.waitForEvent('close'),
                     popup.locator(c('paper-window')).click().catch(() => {})]);
  await expect(paper).toBeVisible();
  await expect(page.locator('[data-panel=inspector]')).toBeVisible();
});
