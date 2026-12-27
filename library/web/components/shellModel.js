// The shell's rules that run on the page's own clock and measurements, in
// plain JS: the same rules as library/shell/ (barFit, paperRowCompact, view, LoadingRule,
// NoticeQueue, the hit rule, PointerTracker, fitTextSize), rule by rule, and About's rows
// of where the page runs. The menus, the bar, the panels, the settings
// dialog and About are the C++ models', which the worker serves (topic
// `web.shell`, shell::ModelHost). No React,
// no DOM: loadable by `node --test` (library/web/tests/shell_model.test.js,
// whose cases carry the C++ cases' names). A classic script of the component
// set's closure; every top-level name starts with `calcuShell` or `CALCU_SHELL`.
//
//   calcuShellBarFit(faceplate, withoutLabels, withLabels, room?, droppable?) → {width, labels, dropped}
//   calcuShellPaperRowCompact(sizes, rowWidth) → bool
//   calcuShellView(inputs) → {side, panelsFit, panelsAlone, debuggerFits, faceplateWidth, faceplateHeight, room}
//   calcuShellPanelRow(view, {paperOwned, paperOwnWindow, otherPanel}) → {room, paper, inspector, other, any}
//   calcuShellLamp() → {lit(active, now), offAt()}: a media place's lamp
//   calcuShellFitTextSize(upper, room, widthAt) → px: fixed-width text fitted to its width
//   calcuShellLoading() → {busy(runs, full, now), shown(now), due()}
//   calcuShellNotices() → {push, refusal, current, close, answer, waiting}; current() is
//     {seq, text, question, command}, seq numbering the notices queued
//   calcuShellKeyAt(map, scale, x, y); calcuShellPointer(map, scale) → {down, move, up, secondary, wheel, releaseAll}
//   calcuShellHostRows(nav, hints, loc) → [[label, value]]: Page, Browser, OS, Hardware
//   calcuShellDisplayFacts(win) → {reported, scale, window}: About's Display facts
//   calcuShellList, calcuShellText, calcuShellAvailability: reading the topics' Values

const CALCU_SHELL_ACTIONS = {
  loadPreset: "load-preset", loadProgram: "load-program", savedMedia: "saved-media", settings: "settings", quit: "quit",
  copyScreen: "copy-screen", pasteText: "paste-text", help: "help", showAppLog: "show-app-log", about: "about",
  nameAndSavePrefix: "media-name-and-save-",
};
const CALCU_SHELL_LOADING_MS = 500;
// The notice queue's question rule, as shell::kAsksPrefix (Notices.cpp): "asks:"
// and the spaces after it dropped. Every sender writes CALCU_ASKS ("asks: ",
// MediaPicker.jsx; C++ media::kAsks), which this reads the same.
const CALCU_SHELL_ASKS = "asks:";
const CALCU_SHELL_STOPPED = "Stopped.";

function calcuShellList(v, key) {
  const x = v && v[key];
  return Array.isArray(x) ? x : [];
}
function calcuShellText(v, key) {
  const x = v && v[key];
  return typeof x === "string" ? x : "";
}
function calcuShellAvailability(entry, key) {
  let holder = entry;
  if (key && key !== "available") holder = entry ? entry[key] : null;
  if (!holder) return { now: true, reason: "" };
  const now = holder.available !== false;
  return { now, reason: now ? "" : calcuShellText(holder, "reason") };
}
function calcuShellBarFit(faceplate, withoutLabels, withLabels, room = Infinity, droppable = []) {
  let needed = withoutLabels, dropped = 0;
  while (needed > room && dropped < droppable.length) needed -= droppable[dropped++];
  const labels = dropped === 0 && withLabels <= faceplate;
  return { labels, width: Math.min(room, Math.max(faceplate, labels ? withLabels : needed)), dropped };
}

// The paper panel's control row (C++ shell::paperRowCompact): compact below
// the chrome's paperRowCompactWidth; 0: never.
function calcuShellPaperRowCompact(sizes, rowWidth) {
  const least = (sizes && sizes.paperRowCompactWidth) || 0;
  return least > 0 && rowWidth < least;
}

// The view rule (C++ shell::view): the faceplate as large as the window
// allows, its proportions kept; the room left over lies "beside" it (the
// window relatively wider) or "below" it, and picks the view. The panels go
// there only when that room is at least their minimum on that side (0: no
// panels there); else the product's fallback. A window in the faceplate's
// orientation always shows it; a mobile one turned the other way shows the
// panels alone where the faceplate would be narrower than
// faceplateUsableWidth (a phone).
// inputs: {width, height, faceplateAspect, fixedWidth, fixedHeight,
// panelsMinWidth, panelsMinHeight, debuggerMinWidth, debuggerMinHeight,
// panelsAreDebugger, mobile, faceplateUsableWidth}; debuggerFits: the
// debugger beside the panels (panelsAreDebugger: the panels are the
// debugger alone, it fits where they do and the window is high enough).
function calcuShellView(inputs) {
  const i = inputs;
  const boxWidth = Math.max(0, i.width - (i.fixedWidth || 0));
  const boxHeight = Math.max(0, i.height - (i.fixedHeight || 0));
  const aspect = i.faceplateAspect > 0 ? i.faceplateAspect : 1;
  const faceplateWidth = Math.min(boxWidth, boxHeight * aspect);
  const faceplateHeight = faceplateWidth / aspect;
  const side = boxWidth > boxHeight * aspect ? "beside" : "below";
  const room = side === "beside" ? boxWidth - faceplateWidth : boxHeight - faceplateHeight;
  const least = (side === "beside" ? i.panelsMinWidth : i.panelsMinHeight) || 0;
  const panelsFit = least > 0 && room >= least;
  // The natural orientation always shows the faceplate; turned, only a
  // faceplate too narrow to use gives way to the panels, and only to
  // panels there are (panelsToShow false: none, the faceplate stays).
  const turned = (aspect >= 1) !== (i.width >= i.height);
  const panelsAlone = i.panelsToShow !== false && !!i.mobile && turned && side === "below" && panelsFit &&
    faceplateWidth < (i.faceplateUsableWidth || 0);
  const across = side === "beside" ? room : i.width;
  const besideThem = !!i.panelsAreDebugger ||
    ((i.debuggerMinWidth || 0) > 0 && across >= (i.panelsMinWidth || 0) + i.debuggerMinWidth);
  const debuggerFits = panelsFit && !panelsAlone && besideThem && i.height >= (i.debuggerMinHeight || 0);
  return { side, panelsFit, panelsAlone, debuggerFits, faceplateWidth, faceplateHeight, room };
}

// The panel row (C++ shell::panelRow) below a wide faceplate:
// which of its panels show, by the view and what there is.
// inputs: {paperOwned, paperOwnWindow, otherPanel} → {room, paper, inspector, other, any}
function calcuShellPanelRow(view, inputs) {
  const i = inputs || {};
  const room = !!view.panelsAlone || (view.side === "below" && !!view.panelsFit);
  const paper = room && !i.paperOwnWindow && (!!view.panelsAlone || !!view.debuggerFits || !!i.paperOwned);
  const other = room && !!i.otherPanel;
  const inspector = room && !view.panelsAlone && (!!view.debuggerFits || !(paper || other));
  return { room, paper, inspector, other, any: paper || inspector || other };
}

// Fixed-width text shrunk to fit its width (C++ shell::fitTextSize): the
// largest whole pixel size at which the widest line, widthAt(px) wide, fits
// `room`, between 7 px (every platform) and `upper`; smaller sizes are tried while
// a size's hinting makes it wider than its share.
const CALCU_SHELL_TEXT_FIT_LEAST_PX = 7;
function calcuShellTextFitLeast(upper) { return Math.max(1, Math.min(upper, CALCU_SHELL_TEXT_FIT_LEAST_PX)); }
function calcuShellFitTextSize(upper, room, widthAt) {
  const full = widthAt(upper);
  if (full <= room || full <= 0 || room <= 0) return full <= room ? upper : calcuShellTextFitLeast(upper);
  const least = calcuShellTextFitLeast(upper);
  let px = Math.min(upper, Math.max(least, Math.floor(upper * room / full)));
  while (px > least && widthAt(px) > room) px--;
  return px;
}

// A media place's lamp (C++ shell::LampHold): lit while the place is in
// `media-activity` and at least CALCU_SHELL_LAMP_HOLD_MS after, in wall time.
// calcuShellLamp() → {lit(active, now), offAt()}
const CALCU_SHELL_LAMP_HOLD_MS = 250;
function calcuShellLamp() {
  let offAt = -1;
  return {
    lit(active, now) {
      if (active) offAt = now + CALCU_SHELL_LAMP_HOLD_MS;
      return active || now < offAt;
    },
    offAt() { return offAt; },
  };
}

// "Loading…": shown when an operation has run at full speed for 500 ms
// without a break; the next full-speed stretch counts from its start.
function calcuShellLoading() {
  let since = null;
  return {
    busy(operationRuns, full, now) {
      if (operationRuns && full) { if (since === null) since = now; } else since = null;
    },
    shown(now) { return since !== null && now - since >= CALCU_SHELL_LOADING_MS; },
    due() { return since === null ? null : since + CALCU_SHELL_LOADING_MS; },
  };
}

// The notices one after the other, none lost; a refusal whose reason starts
// with "asks:" is a question (Yes sends the command again confirmed).
function calcuShellNotices() {
  const queue = [];
  let last = "";
  let seq = 0;
  const push = (sentence) => { last = sentence; queue.push({ seq: ++seq, text: sentence, question: false, command: null }); };
  return {
    push,
    refusal(reason, sent) {
      const r = reason || "";
      if (r.startsWith(CALCU_SHELL_ASKS)) {
        queue.push({ seq: ++seq, text: r.slice(CALCU_SHELL_ASKS.length).replace(/^ +/, ""), question: true,
          command: sent || null });
        return;
      }
      if (!r || r === last || r === CALCU_SHELL_STOPPED) return;
      push(r);
    },
    current() { return queue.length ? queue[0] : null; },
    close() { queue.shift(); },
    answer(yes) {
      const s = queue.shift();
      if (!s || !yes || !s.question || !s.command) return null;
      return { name: s.command.name, args: Object.assign({}, s.command.args || {}, { confirmed: true }) };
    },
    waiting() { return queue.length; },
  };
}

// The hit rule: inside an area (edges included) the first such key; else the
// nearest key within `distance`; else none. A hit map {keys: [[key, {x, y, w,
// h}]], display: {x, y, w, h} | null, distance}, in its own units times scale.
function calcuShellKeyAt(map, scale, px, py) {
  const scaled = (r) => ({ x: r.x * scale, y: r.y * scale, w: r.w * scale, h: r.h * scale });
  const inside = (r) => px >= r.x && px <= r.x + r.w && py >= r.y && py <= r.y + r.h;
  for (const [key, r] of map.keys) if (inside(scaled(r))) return key;
  let best = null;
  let bestDistance = 0;
  for (const [key, r0] of map.keys) {
    const r = scaled(r0);
    const dx = Math.max(r.x - px, 0, px - (r.x + r.w));
    const dy = Math.max(r.y - py, 0, py - (r.y + r.h));
    const d = Math.sqrt(dx * dx + dy * dy);
    if (d <= (map.distance || 0) && (best === null || d < bestDistance)) { best = key; bestDistance = d; }
  }
  return best;
}

function calcuShellOnDisplay(map, scale, px, py) {
  const d = map.display;
  return !!d && px >= d.x * scale && px <= (d.x + d.w) * scale && py >= d.y * scale && py <= (d.y + d.h) * scale;
}

// The pointers: {down, move, up, secondary, wheel, releaseAll}, each giving [{name, args}].
// A key is fixed at down; down on the display holds full speed until the
// last pointer on it goes up or leaves. secondary: the right button on a key,
// its second function. wheel: notches of a mouse wheel, up positive, over the
// display; fractions add up to whole steps.
function calcuShellPointer(map, scale) {
  const held = new Map();
  let wheelRest = 0;   // notches not yet a step
  const s = () => (typeof scale === "function" ? scale() : scale || 1);
  const onDisplayCount = () => [...held.values()].filter((h) => h.display).length;
  const endDisplay = (h, out) => {
    if (!h.display) return;
    h.display = false;
    if (onDisplayCount() === 0) out.push({ name: "speed", args: { full: false } });
  };
  const up = (pointer) => {
    const out = [];
    const h = held.get(pointer);
    if (!h) return out;
    if (h.key !== null) out.push({ name: "screen-key-up", args: { key: h.key, pointer } });
    endDisplay(h, out);
    held.delete(pointer);
    return out;
  };
  return {
    down(pointer, px, py) {
      const out = held.has(pointer) ? up(pointer) : [];
      const h = { key: null, display: false };
      if (calcuShellOnDisplay(map, s(), px, py)) {
        if (onDisplayCount() === 0) out.push({ name: "speed", args: { full: true } });
        h.display = true;
      } else {
        const k = calcuShellKeyAt(map, s(), px, py);
        if (k !== null) { h.key = k; out.push({ name: "screen-key-down", args: { key: k, pointer } }); }
      }
      held.set(pointer, h);   // no key: nothing held, also when it moves onto one
      return out;
    },
    move(pointer, px, py) {   // a move changes no key
      const out = [];
      const h = held.get(pointer);
      if (h && h.display && !calcuShellOnDisplay(map, s(), px, py)) endDisplay(h, out);
      return out;
    },
    up,
    secondary(px, py) {
      const k = calcuShellOnDisplay(map, s(), px, py) ? null : calcuShellKeyAt(map, s(), px, py);
      return k === null ? [] : [{ name: "screen-key-shifted", args: { key: k } }];
    },
    wheel(px, py, notches) {
      if (!calcuShellOnDisplay(map, s(), px, py)) { wheelRest = 0; return []; }
      if (notches * wheelRest < 0) wheelRest = 0;   // turned round: the rest of the other way is void
      wheelRest += notches;
      const steps = Math.trunc(wheelRest);
      if (steps === 0) return [];
      wheelRest -= steps;
      return [{ name: "wheel", args: { steps } }];
    },
    releaseAll() {
      const out = [];
      for (const id of [...held.keys()].sort((a, b) => a - b)) out.push(...up(id));
      return out;
    },
  };
}

// A browser's wheel event in notches of a mouse wheel, up positive. A notch is
// about 100 pixels, 3 lines or a page; but a browser on a Mac reports a slow
// notch as few pixels, so the first event after a pause (`sinceLast`, ms) is
// a whole notch, unless it is as small as a finger resting on a trackpad.
function calcuShellWheelNotches(e, sinceLast) {
  const perNotch = e.deltaMode === 2 ? 1 : e.deltaMode === 1 ? 3 : 100;
  const n = -e.deltaY / perNotch;
  const first = sinceLast > 150 && Math.abs(n) >= 0.04;
  return first ? Math.sign(n) * Math.max(1, Math.abs(n)) : n;
}

// About's Display facts (shell::DisplayFacts) of the window `win`: the
// screen as the browser reports it (CSS pixels), its scale
// (devicePixelRatio, which the page's zoom changes too) and the window's
// inner size. A browser names no screen and tells no panel mode.
function calcuShellDisplayFacts(win) {
  const size = (w, h) => ({ width: Math.round(w || 0), height: Math.round(h || 0) });
  return {
    reported: size(win.screen && win.screen.width, win.screen && win.screen.height),
    scale: win.devicePixelRatio || 0,
    window: size(win.innerWidth, win.innerHeight),
  };
}

// Where the page runs: Page (`loc`, the page's location: host and path,
// where it was loaded from), then what the browser tells: Browser, OS,
// Hardware. `nav`: the navigator; `hints`: the answer of userAgentData's
// getHighEntropyValues (Chromium), or null. Without hints the user agent
// string gives the browser and the OS's name only: Safari and Firefox
// freeze the rest, so a version there would be made up. A browser shows no
// CPU model; the architecture only with hints.
function calcuShellHostRows(nav, hints, loc) {
  const page = loc && loc.host ? `${loc.host}${loc.pathname || ""}` : "";
  const ua = (nav && nav.userAgent) || "";
  let browser = "";
  const brands = hints && (hints.fullVersionList || hints.brands);
  if (brands && brands.length) {
    const real = brands.filter((b) => !/Not.?A.?Brand/i.test(b.brand));
    const pick = real.find((b) => b.brand !== "Chromium") || real[0];
    if (pick) browser = `${pick.brand.replace(/^Google /, "")} ${pick.version}`;
  }
  if (!browser) {
    for (const [name, re] of [["Edge", /Edg[A-Za-z]*\/([\d.]+)/], ["Opera", /OPR\/([\d.]+)/], ["Firefox", /(?:Firefox|FxiOS)\/([\d.]+)/],
                              ["Chrome", /(?:Chrome|CriOS)\/([\d.]+)/], ["Safari", /Version\/([\d.]+).*Safari\//]]) {
      const m = re.exec(ua);
      if (m) { browser = `${name} ${m[1]}`; break; }
    }
  }
  let os = "";
  const platform = (hints && hints.platform) || "";
  if (platform) {
    const v = hints.platformVersion || "";
    if (platform === "Windows") os = v ? `Windows ${parseInt(v, 10) >= 13 ? "11" : "10"}` : "Windows";
    else os = v ? `${platform} ${v}` : platform;
  } else if (/iPhone|iPad|iPod/.test(ua)) os = "iOS";
  else if (/Android/.test(ua)) os = "Android";
  else if (/Mac OS X|Macintosh/.test(ua)) os = "macOS";
  else if (/Windows/.test(ua)) os = "Windows";
  else if (/CrOS/.test(ua)) os = "ChromeOS";
  else if (/Linux/.test(ua)) os = "Linux";
  let hardware = "";
  if (hints && hints.architecture) {
    const a = hints.architecture === "x86" ? (hints.bitness === "64" ? "x86_64" : "x86")
                                           : (hints.bitness === "64" ? `${hints.architecture}64` : hints.architecture);
    hardware = hints.model ? `${hints.model}, ${a}` : a;
  } else if (hints && hints.model) hardware = hints.model;
  return [["Page", page], ["Browser", browser], ["OS", os], ["Hardware", hardware]];
}

if (typeof module !== "undefined" && module.exports) {
  module.exports = {
    calcuShellBarFit, calcuShellPaperRowCompact, calcuShellView, calcuShellFitTextSize, calcuShellTextFitLeast, calcuShellPanelRow, calcuShellLamp, calcuShellLoading, calcuShellNotices, calcuShellKeyAt,
    calcuShellPointer, calcuShellWheelNotches, calcuShellHostRows, calcuShellDisplayFacts, calcuShellAvailability, CALCU_SHELL_LOADING_MS, CALCU_SHELL_LAMP_HOLD_MS,
  };
}
