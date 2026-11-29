const { test, expect } = require('@playwright/test');
const path = require('path');
const { serveDist, stop } = require('../../../../../library/web/tests/dist-helpers');
const h = require('./helpers');

// The installed app started without a connection: a new page after the
// server is gone, so the worker, its scripts, the WASM, the ROMs and the
// art can only come from the service worker. Its own server (no-store),
// since with setOffline() the HTTP cache would still answer. Also in
// WebKit, the engine of an iPad's installed app (playwright.config.js).

const DIST = path.join(__dirname, '..', 'dist');
const PREFIX = '/anything/calc/';
test('the installed app starts without a connection', async ({ page, context }) => {
  test.setTimeout(120000);
  const server = await serveDist(DIST, PREFIX);
  const appUrl = `http://localhost:${server.address().port}${PREFIX}app/`;

  await page.goto(appUrl);
  await expect(page.locator('.calcu-client[data-ready=true]')).toHaveCount(1, { timeout: 30000 });
  await page.evaluate(() => navigator.serviceWorker.ready);
  await page.close();
  await stop(server);

  const app = await context.newPage();
  await app.goto(appUrl);
  await expect(app.locator('.calcu-client[data-ready=true]')).toHaveCount(1, { timeout: 30000 });
  await expect(app.locator('.calcu-face[data-model="PC-1403H"]')).toHaveCount(1);
  await h.waitForScreen(app, /MEMORY ALL CLEAR/);
  await expect(app.locator(h.c('notice'))).toHaveCount(0);
});
