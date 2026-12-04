// What the Web tests of a page on the React set's shell share (Calc-U-1600,
// Calc-U-1403). Elements are found by the shell's names (library/shell/
// ObjectNames.hpp: data-calcu); the session through the test hook, the
// root element's `calcuShell` (the React set's createShell): its commands,
// requests and topics. `expect` is the caller's (each product runs its own
// @playwright/test); `screen(page)` the display as text, the product's.
//
//   const h = clientHelpers(expect, screen)
//     → {gotoReady, send, ask, topic, busy, notBusy, takesKeys, waitForScreen, items, c,
//        recordMessages}

function clientHelpers(expect, screen) {
  const root = '.calcu-client';

  async function gotoReady(page, query = '') {
    await page.goto(`./${query}`);
    await expect(page.locator(`${root}[data-ready=true]`)).toHaveCount(1, { timeout: 30000 });
  }

  // A command or request of the session: its reply {done, reason, value}.
  const send = (page, name, args = null) =>
    page.evaluate(([n, a]) => document.querySelector('.calcu-client').calcuShell.send(n, a), [name, args]);
  const ask = (page, name, args = null) =>
    page.evaluate(([n, a]) => document.querySelector('.calcu-client').calcuShell.request(n, a), [name, args]);
  const topic = (page, name) =>
    page.evaluate((n) => document.querySelector('.calcu-client').calcuShell.getState().topics[n] || null, name);

  const busy = async (page) => !!((await topic(page, 'busy')) || {}).operationRuns;
  const notBusy = (page) => expect.poll(() => busy(page), { timeout: 30000 }).toBe(false);
  // Until the machine has taken keys for `stretchMs` on end (the presets'
  // `idle-state`), as the presets' IdleWatch waits: a ROM can pass its key
  // scan once and still be at work, so a key pressed then is dropped (the
  // PC-1403H after ENTER at MEMORY ALL CLEAR, for about 20 ms).
  async function takesKeys(page, stretchMs = 400) {
    let since = null;
    await expect.poll(async () => {
      const yes = !!((await ask(page, 'idle-state')).value || {}).takesKeys;
      const now = Date.now();
      if (!yes) since = null;
      else if (since === null) since = now;
      return since !== null && now - since >= stretchMs;
    }, { timeout: 30000, intervals: [50] }).toBe(true);
  }

  async function waitForScreen(page, re, timeout = 20000) {
    await expect.poll(() => screen(page), { timeout }).toMatch(re);
  }

  const c = (name) => `[data-calcu="${name}"]`;

  // The ids of a menu bar menu's items (data-calcu without `item-`).
  async function items(page, menuId) {
    await page.locator(c(`menu-${menuId}`)).click();
    const ids = await page.locator(`${c(`menu-${menuId}`)} + ul > li[data-calcu]`)
      .evaluateAll((ls) => ls.map((l) => l.getAttribute('data-calcu').replace(/^item-/, '')));
    await page.locator(c(`menu-${menuId}`)).click();
    return ids;
  }

  // Records what crosses postMessage between the page and the worker, from
  // the next page load on: window.__calcuSent, window.__calcuReceived.
  async function recordMessages(page) {
    await page.addInitScript(() => {
      window.__calcuSent = [];
      window.__calcuReceived = [];
      const Base = window.Worker;
      window.Worker = class extends Base {
        constructor(...args) {
          super(...args);
          this.addEventListener('message', (e) => window.__calcuReceived.push(e.data));
        }
        postMessage(m, t) {
          window.__calcuSent.push(m);
          return super.postMessage(m, t);
        }
      };
    });
  }

  return { gotoReady, send, ask, topic, busy, notBusy, takesKeys, waitForScreen, items, c, recordMessages };
}

module.exports = { clientHelpers };
