// A dot-matrix LCD on a canvas, as Qt's DotMatrixLcd draws it:
//
//   paintDotMatrix(ctx, layout, display, width, height, colour)
//     layout: the Web form of shell::DotMatrixLayout (the `lcd` of a
//     product's faceplate map); display: the library's `display` topic
//     ({on, frame: {width, height, dots, brightness}, indicators: [{name, on,
//     brightness}]}; null: a blank panel); width × height: the canvas in CSS
//     pixels; colour(name): the chrome's colour of that name as CSS. The
//     background always, the indicators and the dots while the display is
//     on, each in its ink at the ink's alpha times its brightness (none: 1),
//     as shell::DotMatrixLayout says.
//   calcuLitIndicators(indicators, display) → [{text, slot, brightness}]
//     the indicators lit in `display`, in drawing order
//     (shell::litIndicators)
//   calcuMonoFontLoaded(weight) → a promise, resolved once the bundled
//     fixed-width font (the indicators', the INSPECTOR's) of that weight is
//     ready (a canvas does not ask for a web font by itself, and keeps what
//     it drew in the fallback)

// The client's bundled fixed-width font (fonts.css), as the Qt LCD's.
const CALCU_MONO = '"Calc-U Mono"';
const CALCU_LCD_FONT = `${CALCU_MONO}, ui-monospace, Menlo, Consolas, monospace`;

function calcuMonoFontLoaded(weight) {
  if (typeof document === "undefined" || !document.fonts) return Promise.resolve();
  return document.fonts.load(`${weight} 12px ${CALCU_MONO}`).catch(() => {});
}

function calcuLitIndicators(indicators, display) {
  const all = (display && display.indicators) || [];
  const lit = (name) => all.some((i) => i.name === name && (i.on || i.brightness > 0));
  const brightness = (name) => {
    const i = all.find((x) => x.name === name);
    return i && typeof i.brightness === "number" ? i.brightness : 1;
  };
  const out = [];
  for (const s of indicators || []) {
    if (s.kind === "flag") {
      if (s.names.length && lit(s.names[0])) out.push({ text: s.caption, slot: s, brightness: brightness(s.names[0]) });
    } else if (s.kind === "join") {
      const names = s.names.filter(lit);
      if (names.length) out.push({ text: names.join(""), slot: s, brightness: Math.max(...names.map(brightness)) });
    } else if (s.kind === "first") {
      const first = s.names.find(lit);
      if (first) out.push({ text: first, slot: s, brightness: brightness(first) });
    } else if (s.kind === "always") {
      out.push({ text: s.caption, slot: s, brightness: 1 });
    }
  }
  return out;
}

const calcuClampUnit = (b) => Math.min(1, Math.max(0, b));

function calcuPaintDots(ctx, g, frame, left, sx, sy, ink) {
  const cells = g.cellColumns > 0 && g.cellStride >= g.cellColumns;
  // The pitch cell of frame column `col`, character gaps counted.
  const cellColumn = (col) => (cells ? Math.floor(col / g.cellColumns) * g.cellStride + (col % g.cellColumns) : col);
  const areaX = left + g.x * sx, areaY = g.y * sy;
  const pitchX = g.pitchX > 0 ? g.pitchX * sx : g.w * sx / (cellColumn(frame.width - 1) + 1);
  const pitchY = g.pitchY > 0 ? g.pitchY * sy : g.h * sy / frame.height;
  const sized = g.dotW > 0 && g.dotH > 0;
  const dotW = sized ? g.dotW * sx : Math.min(pitchX, pitchY) * g.dotFill;
  const dotH = sized ? g.dotH * sy : dotW;
  ctx.fillStyle = ink;
  const dots = frame.dots;
  const light = frame.brightness && frame.brightness.length === dots.length ? frame.brightness : null;
  for (let row = 0; row < frame.height; row++) {
    for (let col = 0; col < frame.width; col++) {
      const at = row * frame.width + col;
      if (light ? !(light[at] > 0) : !dots[at]) continue;
      // The ink's alpha times the dot's brightness, over the glass.
      if (light) ctx.globalAlpha = calcuClampUnit(light[at]);
      const cx = areaX + (cellColumn(col) + 0.5) * pitchX;
      const cy = areaY + (row + 0.5) * pitchY;
      ctx.fillRect(cx - dotW / 2, cy - dotH / 2, dotW, dotH);
    }
  }
  ctx.globalAlpha = 1;
}

function paintDotMatrix(ctx, layout, display, width, height, colour) {
  if (!layout) return;
  const L = layout;
  const background = colour(L.background), ink = colour(L.ink);
  // Cleared first: a glass with some transparency shows the art below it.
  ctx.clearRect(0, 0, width, height);
  ctx.fillStyle = background;
  ctx.fillRect(0, 0, width, height);
  if (!display || !display.on) return;
  const left = L.padX;
  const sx = (width - 2 * L.padX) / L.width, sy = height / L.height;
  const fontSize = L.fontSize * sy;
  for (const { text, slot: s, brightness } of calcuLitIndicators(L.indicators, display)) {
    // Its ink blended over the glass by its brightness.
    ctx.globalAlpha = calcuClampUnit(brightness);
    const c = s.colour ? colour(s.colour) : ink;
    const x = left + s.x * sx, y = s.y * sy, w = s.w * sx, h = s.h * sy;
    if (s.style === "dot") {
      ctx.fillStyle = c;
      ctx.beginPath();
      ctx.ellipse(x + h / 2, y + h / 2, h / 2, h / 2, 0, 0, Math.PI * 2);
      ctx.fill();
      continue;
    }
    if (s.style === "bar") {
      ctx.fillStyle = c;
      ctx.fillRect(x, y, w, h);
      continue;
    }
    const size = Math.max(1, Math.floor(fontSize * s.scale));
    ctx.font = `${L.fontWeight} ${size}px ${CALCU_LCD_FONT}`;
    const textColour = s.textColour ? colour(s.textColour) : background;
    if (s.fitBox) {
      // The text's ink stretched to the box less its inset; an inverted one on the box itself.
      if (s.style === "inverted") {
        ctx.fillStyle = c;
        ctx.fillRect(x, y, w, h);
      }
      ctx.textAlign = "left";
      ctx.textBaseline = "alphabetic";
      const m = ctx.measureText(text);
      const inkW = m.actualBoundingBoxLeft + m.actualBoundingBoxRight;
      const inkH = m.actualBoundingBoxAscent + m.actualBoundingBoxDescent;
      if (!(inkW > 0 && inkH > 0)) continue;
      const ix = s.insetX * sx, iy = s.insetY * sy;
      const kx = (w - 2 * ix) / inkW, ky = (h - 2 * iy) / inkH;
      ctx.save();
      ctx.translate(x + ix + m.actualBoundingBoxLeft * kx, y + iy + m.actualBoundingBoxAscent * ky);
      ctx.scale(kx, ky);
      ctx.fillStyle = s.style === "inverted" ? textColour : c;
      ctx.fillText(text, 0, 0);
      ctx.restore();
      continue;
    }
    if (s.fitWidth) {
      // Scaled across the box's width, centred in it; an inverted one on the box itself.
      if (s.style === "inverted") {
        ctx.fillStyle = c;
        ctx.beginPath();
        if (ctx.roundRect) ctx.roundRect(x, y, w, h, 2);
        else ctx.rect(x, y, w, h);
        ctx.fill();
      }
      const advance = ctx.measureText(text).width;
      if (advance <= 0) continue;
      ctx.save();
      ctx.translate(x + w / 2, y + h / 2);
      ctx.scale(w / advance, 1);
      ctx.textAlign = "center";
      ctx.textBaseline = "middle";
      ctx.fillStyle = s.style === "inverted" ? textColour : c;
      ctx.fillText(text, 0, 0);
      ctx.restore();
      continue;
    }
    const centre = s.align === "centre";
    ctx.textAlign = centre ? "center" : "start";
    ctx.textBaseline = s.align === "top" ? "top" : "middle";
    const tx = centre ? x + w / 2 : x;
    const ty = s.align === "top" ? y : y + h / 2;
    if (s.style === "inverted") {
      // A filled rounded box in the colour, the text in the background colour.
      const tw = ctx.measureText(text).width;
      const top = (s.align === "top" ? ty : ty - size / 2) - 2;
      const bx = (centre ? tx - tw / 2 : tx) - 2;
      ctx.fillStyle = c;
      ctx.beginPath();
      if (ctx.roundRect) ctx.roundRect(bx, top, tw + 4, size + 4, 2);
      else ctx.rect(bx, top, tw + 4, size + 4);
      ctx.fill();
      ctx.fillStyle = textColour;
    } else {
      ctx.fillStyle = c;
    }
    ctx.fillText(text, tx, ty);
  }
  ctx.globalAlpha = 1;
  const f = display.frame;
  if (f && f.width > 0 && f.height > 0) calcuPaintDots(ctx, L.dots, f, left, sx, sy, ink);
}
