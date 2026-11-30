const { test, expect } = require('@playwright/test');
const path = require('path');
const { prerender } = require('../../../../../library/web/tests/dist-helpers');

// A host site may prerender CalcU1403 server-side, in a sandbox whose
// fetch() and Worker throw: rendering must have no side effects -- those
// belong in effects, which a static render never runs. This renders
// dist/calc.js the same way, in Node.

test('CalcU1403 renders server-side without fetch or Worker', async () => {
  const ctx = prerender(path.join(__dirname, '..', 'dist', 'calc.js'));

  expect(Object.keys(ctx).filter((k) => /^(ShellClient|useShellClient|FACE_ART|FACE_ASPECT|C1403_NO_PRODUCT)$/.test(k)),
         'calc.js leaks its internals into the global scope').toEqual([]);
  const html = ctx.ReactDOMServer.renderToStaticMarkup(ctx.React.createElement(ctx.CalcU1403, { width: 1000, height: 500 }));
  expect(html).toContain('calcu-client');
  expect(html).toContain('calcu-shell-menubar');
  expect(html).toContain('calcu-face');
  expect(ctx.CalcU1403.version).toMatch(/^\d+\.\d+\.\d+/);
});
