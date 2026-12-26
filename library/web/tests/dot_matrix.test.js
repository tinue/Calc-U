// paintDotMatrix and calcuLitIndicators (components/dotMatrix.js) under
// `node --test` (CTest LibraryWebNodeTests, Frequent), on a context that
// records each fill with its globalAlpha: a frame without brightness draws
// its lit dots and indicators at full strength; with brightness, each dot
// and indicator at the ink's alpha times its brightness, a dot or an
// indicator that is 0 at the reading but was lit for moments faintly.
const test = require("node:test");
const assert = require("node:assert/strict");
const fs = require("fs");
const path = require("path");
const vm = require("vm");

const ctx = vm.createContext({ Math });
vm.runInContext(fs.readFileSync(path.join(__dirname, "..", "components", "dotMatrix.js"), "utf8"), ctx);

function recorder() {
  const fills = [];
  const c = {
    globalAlpha: 1, fillStyle: "", font: "", textAlign: "", textBaseline: "",
    clearRect() {},
    fillRect(x, y, w, h) { fills.push({ kind: "rect", x, y, alpha: this.globalAlpha, style: this.fillStyle }); },
    beginPath() {}, ellipse() {}, rect() {}, roundRect() {},
    fill() { fills.push({ kind: "path", alpha: this.globalAlpha, style: this.fillStyle }); },
    measureText: (t) => ({ width: t.length * 5 }),
    save() {}, restore() {}, translate() {}, scale() {},
    fillText(text) { fills.push({ kind: "text", text, alpha: this.globalAlpha, style: this.fillStyle }); },
  };
  return { c, fills };
}

// 3 x 1 dots; one indicator BUSY drawn as a bar.
const layout = {
  width: 30, height: 10, padX: 0, background: "glass", ink: "ink",
  dots: { x: 0, y: 5, w: 30, h: 5, pitchX: 10, pitchY: 5, dotW: 8, dotH: 4, dotFill: 0.9, cellColumns: 0, cellStride: 0 },
  fontSize: 4, fontWeight: 400,
  indicators: [{ kind: "flag", names: ["BUSY"], caption: "BUSY", x: 0, y: 0, w: 10, h: 4, align: "top", scale: 1, style: "bar", colour: "", fitWidth: false, textColour: "" }],
};
const colour = (name) => name;
const paint = (display) => {
  const r = recorder();
  ctx.paintDotMatrix(r.c, layout, display, 30, 10, colour);
  return r.fills.filter((f) => f.style === "ink");   // what is drawn in the ink: not the glass
};

test("a_frame_without_brightness_draws_its_lit_dots_at_full_strength", () => {
  const fills = paint({ on: true, frame: { width: 3, height: 1, dots: [1, 0, 1], brightness: [] }, indicators: [{ name: "BUSY", on: true, brightness: null }] });
  assert.deepEqual(fills.map((f) => f.alpha), [1, 1, 1]);   // BUSY, then two dots
  assert.deepEqual(fills.filter((f) => f.kind === "rect").map((f) => f.x), [0, 1, 21]);
});

test("a_frame_with_brightness_draws_each_dot_and_indicator_at_it", () => {
  const fills = paint({
    on: true,
    frame: { width: 3, height: 1, dots: [1, 0, 0], brightness: [1, 0.004, 0] },
    indicators: [{ name: "BUSY", on: false, brightness: 0.5 }],
  });
  // BUSY lit for half the time, the first dot all of it, the second for moments; the third not.
  assert.deepEqual(fills.map((f) => f.alpha), [0.5, 1, 0.004]);
});

test("lit_indicators_carry_their_brightness", () => {
  const lit = ctx.calcuLitIndicators(
    [
      { kind: "join", names: ["DE", "G"], caption: "" },
      { kind: "flag", names: ["RUN"], caption: "RUN" },
      { kind: "always", names: [], caption: "X" },
    ],
    { indicators: [{ name: "DE", on: true, brightness: 0.25 }, { name: "G", on: true, brightness: 0.75 }, { name: "RUN", on: true, brightness: null }] },
  );
  assert.deepEqual(Array.from(lit, (l) => [l.text, l.brightness]), [["DEG", 0.75], ["RUN", 1], ["X", 1]]);
});

test("a_display_that_is_off_draws_no_ink", () => {
  assert.equal(paint({ on: false, frame: { width: 3, height: 1, dots: [1, 1, 1], brightness: [1, 1, 1] }, indicators: [] }).length, 0);
});

test("cells_may_be_spaced_by_a_fraction_of_a_pitch", () => {
  const r = recorder();
  const cells = { ...layout, indicators: [], dots: { ...layout.dots, w: 0, pitchX: 1, pitchY: 5, dotW: 1, dotH: 4, cellColumns: 2, cellStride: 2.5 } };
  ctx.paintDotMatrix(r.c, cells, { on: true, frame: { width: 4, height: 1, dots: [1, 1, 1, 1], brightness: [] }, indicators: [] }, 30, 10, colour);
  // Columns 0 and 1 in the first cell, 2 and 3 two and a half pitches on.
  assert.deepEqual(r.fills.filter((f) => f.style === "ink").map((f) => f.x), [0, 1, 2.5, 3.5]);
});

test("an_art_indicator_is_its_box_cut_from_the_art_at_its_brightness", () => {
  const r = recorder();
  const draws = [];
  r.c.drawImage = (img, ...a) => draws.push([img, ...a, r.c.globalAlpha]);
  const art = { name: "segments" };
  const drawn = { ...layout, art: "segments.png", artScale: 2,
    indicators: [{ ...layout.indicators[0], x: 3, y: 1, w: 10, h: 4, style: "art" }] };
  const busy = (brightness) => ({ on: true, frame: { width: 0, height: 0, dots: [], brightness: [] }, indicators: [{ name: "BUSY", on: true, brightness }] });
  ctx.paintDotMatrix(r.c, drawn, busy(0.5), 30, 10, colour, art);
  // The box in art pixels (2 to a unit) onto the box on the canvas (1 to a unit), at the brightness.
  assert.deepEqual(draws, [[art, 6, 2, 20, 8, 3, 1, 10, 4, 0.5]]);
  // While the art loads, nothing.
  draws.length = 0;
  ctx.paintDotMatrix(r.c, drawn, busy(1), 30, 10, colour, null);
  assert.deepEqual(draws, []);
});

test("lines_of_cells_are_spaced_as_cells_are", () => {
  const r = recorder();
  const lines = { ...layout, indicators: [], dots: { ...layout.dots, y: 0, h: 0, pitchX: 10, pitchY: 1, dotW: 1, dotH: 1, cellRows: 2, cellStrideY: 2.5 } };
  ctx.paintDotMatrix(r.c, lines, { on: true, frame: { width: 1, height: 4, dots: [1, 1, 1, 1], brightness: [] }, indicators: [] }, 30, 10, colour);
  assert.deepEqual(r.fills.filter((f) => f.style === "ink").map((f) => f.y), [0, 1, 2.5, 3.5]);
});
