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

const CARD_FONT = '"Calc-U Archivo", "Helvetica Neue", Helvetica, Arial, sans-serif';

/// One line elided to `width` with "…", like SwiftUI's lineLimit(1).
function elide(ctx, text, width) {
  if (ctx.measureText(text).width <= width) return text;
  const chars = [...text];
  while (chars.length && ctx.measureText(chars.join("") + "…").width > width) chars.pop();
  return chars.join("") + "…";
}

function paintCueCard(ctx, card, onImage) {
  ctx.clearRect(0, 0, card.width, card.height);
  const img = calcImage(`${card.template}.png`, onImage);
  if (img) ctx.drawImage(img, 0, 0, card.width, card.height);
  ctx.textBaseline = "middle";
  for (const it of card.items) {
    if (it.kind === "rect") {
      const [x, y, w, h] = it.rect;
      ctx.globalAlpha = it.alpha;
      ctx.fillStyle = it.color;
      ctx.fillRect(x, y, w, h);
      ctx.globalAlpha = 1;
    } else if (it.kind === "corner") {
      const [x, y, w, h] = it.rect;
      const r = it.radius;
      ctx.fillStyle = it.color;
      ctx.beginPath();
      ctx.roundRect(x, y, w, h, it.side === 0 ? [r, 0, 0, 0] : [0, r, 0, 0]);
      ctx.fill();
      ctx.fillStyle = "#000";
      ctx.beginPath();
      ctx.moveTo(it.arrow[0], it.arrow[1]);
      for (let i = 2; i < it.arrow.length; i += 2) ctx.lineTo(it.arrow[i], it.arrow[i + 1]);
      ctx.closePath();
      ctx.fill();
    } else if (it.kind === "badge") {
      const [x, y, w, h] = it.frame;
      ctx.save();
      ctx.beginPath();
      ctx.rect(x, y, w, h);
      ctx.clip();
      ctx.font = `700 ${Math.round(it.size)}px ${CARD_FONT}`;
      ctx.fillStyle = "#000";
      ctx.textAlign = "center";
      ctx.fillText(it.text, x + w / 2, y + h / 2);
      ctx.restore();
    } else {
      ctx.font = `700 ${Math.max(1, Math.round(it.size))}px ${CARD_FONT}`;
      ctx.fillStyle = it.color;
      ctx.strokeStyle = it.color;
      ctx.textAlign = it.align;
      const left = it.cx - it.width / 2;
      const x = it.align === "left" ? left : it.align === "right" ? left + it.width : it.cx;
      ctx.fillText(elide(ctx, it.text, it.width), x, it.cy);
      if (it.box) {
        const lineH = it.size * 1.2, [padX, padY] = it.box;
        ctx.lineWidth = 1;
        ctx.strokeRect(left - padX, it.cy - lineH / 2 - padY, it.width + 2 * padX, lineH + 2 * padY);
      }
    }
  }
}
