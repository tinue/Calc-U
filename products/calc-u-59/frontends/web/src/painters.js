// Canvas painters — drawing only; every shape, size and colour comes from
// app/ through the worker:
//   LED       — the Classic style of Qt6/app/LedRenderer.cpp: app/
//               LedGeometry's bars per segment, with a blurred glow
//               (Canvas 2D filter). Never a font.
//   cue card  — the draw list bindings.cpp builds from app/CueCard
//               (CueCardRenderer.cpp in Qt): template image, text frames,
//               badges, dividers and the top wash.
//   printer   — PC-100C dots from core/PC100CPaper (PrinterWidget.cpp).

// The artwork and the canvases: the library's calcImage (img/<name>) and
// sizeCanvas (library/web/src/canvas.js).

// ── LED ─────────────────────────────────────────────────────────────────────

const rgbaOf = (rgb, a) => `rgba(${rgb[0]},${rgb[1]},${rgb[2]},${a})`;

// Per geometry, built once: each segment of each cell and the decimal points
// as {path, glow}, two Path2D in their place.
function ledPaths(width, height, g) {
  const w = width / 12;
  const placed = (shapes, x) => {
    const path = new Path2D();
    for (const s of shapes) {
      path.moveTo(x + s[0], s[1]);
      for (let k = 2; k < s.length; k += 2) path.lineTo(x + s[k], s[k + 1]);
      path.closePath();
    }
    return path;
  };
  const segments = [];
  const dps = [];
  for (let i = 0; i < 12; i++) {
    const x = (11 - i) * w;
    const part = (p) => ({ path: placed(p.shapes, x), glow: placed(p.glow, x) });
    segments.push(g.segments.map(part));
    dps.push(part(g.dp));
  }
  return { segments, dps };
}

/// cells: Float32Array [segments, level, dp] × 12, cell 0 rightmost.
function paintLed(ctx, width, height, cells, g, paths) {
  ctx.fillStyle = rgbaOf(g.background, 1);
  ctx.fillRect(0, 0, width, height);
  if (!cells) return;
  // Parts with the same brightness, in 1/64 steps, share one blurred glow
  // pass: brightness is continuous, and a blur per distinct level is expensive.
  const byLevel = new Map();
  const light = (part, exact) => {
    const level = Math.round(exact * 64) / 64;
    if (level <= 0) return;
    if (!byLevel.has(level)) byLevel.set(level, { path: new Path2D(), glow: new Path2D() });
    byLevel.get(level).path.addPath(part.path);
    byLevel.get(level).glow.addPath(part.glow);
  };
  for (let i = 0; i < 12; i++) {
    for (let bit = 0; bit < 7; bit++) if ((cells[i * 3] >> bit) & 1) light(paths.segments[i][bit], cells[i * 3 + 1]);
    light(paths.dps[i], cells[i * 3 + 2]);
  }
  for (const [level, { glow }] of byLevel) {
    ctx.save();
    ctx.filter = `blur(${g.glowBlur}px)`;
    ctx.fillStyle = rgbaOf(g.glow, g.glowOpacity * level);
    ctx.fill(glow);
    ctx.restore();
  }
  for (const [level, { path }] of byLevel) {
    ctx.fillStyle = rgbaOf(g.active, level);
    ctx.fill(path);
  }
}

// ── Cue card ────────────────────────────────────────────────────────────────

// The cards' own font (calc.css), the same in every frontend; the system's
// for a character it lacks.
const CARD_FONT = '"Calc-U 59 Card", "Helvetica Neue", Helvetica, Arial, sans-serif';

// A canvas does not ask for a web font by itself, and keeps what it drew in the fallback.
function cardFontLoaded() {
  if (typeof document === "undefined" || !document.fonts) return Promise.resolve();
  return document.fonts.load('700 21px "Calc-U 59 Card"').catch(() => {});
}

function cardPath(ctx, points, closed) {
  ctx.beginPath();
  ctx.moveTo(points[0], points[1]);
  for (let i = 2; i < points.length; i += 2) ctx.lineTo(points[i], points[i + 1]);
  if (closed) ctx.closePath();
}

// The template's artwork, and on it the drawing of app/CueCardDrawing.
function paintCueCard(ctx, card, onImage) {
  ctx.clearRect(0, 0, card.width, card.height);
  const img = calcImage(`${card.template}.png`, onImage);
  if (img) ctx.drawImage(img, 0, 0, card.width, card.height);
  ctx.textBaseline = "alphabetic";
  ctx.textAlign = "left";
  for (const it of card.items) {
    ctx.fillStyle = it.color;
    if (it.kind === "text") {
      ctx.save();
      ctx.translate(it.x, it.y);
      ctx.scale(it["scale-x"], 1);
      ctx.font = `700 ${it.size}px ${CARD_FONT}`;
      ctx.fillText(it.text, 0, 0);
      ctx.restore();
    } else if (it.kind === "line") {
      cardPath(ctx, it.points, it.closed);
      ctx.strokeStyle = it.color;
      ctx.lineWidth = it.width;
      ctx.stroke();
    } else if (it.kind === "polygon") {
      cardPath(ctx, it.points, true);
      ctx.fill();
    } else {
      const [x, y, w, h] = it.rect;
      ctx.globalAlpha = it.alpha;
      ctx.beginPath();
      ctx.roundRect(x, y, w, h, [it.radii[0], it.radii[1], 0, 0]);
      ctx.fill();
      ctx.globalAlpha = 1;
    }
  }
}
