// CalcU1403 -- the web client, and the one global calc.js exposes. Put
// together from the React set's shell: the shell's menu bar (desktop), the
// faceplate scaled to the window with the shell's pointer (ShellFaceplate:
// the PC-1403H's art, its LCD painted by paintDotMatrix), the shell's
// control bar below it, the shell's settings, About, notices and
// "Loading…". The session is the React set's (useShell); everything sent is
// a library command, nothing decided here. The page owns the physical
// keyboard while focused and the drop. It binds no shortcut to a menu item:
// those keys are the browser's; the paste event still types.
//
// The product has no media and no panel: the faceplate and its bar fill
// the window by the library's view rule, in every orientation.
//
// Test hook: the root element's `calcuShell` is the shell (createShell).

// calc.css: the menu bar is taller on a touch screen (pointer: coarse).
const MENU_HEIGHT = typeof matchMedia !== "undefined" && matchMedia("(pointer: coarse)").matches ? 40 : 26;
const BAR_HEIGHT_UNTIL_CHROME = 40;   // the control bar before the engine answered
const SHIFT_TAP_MS = 400;
const SHIFT_TAP_POINTER = 1000;   // the screen press a SHIFT tap is sent as (no pointer of the faceplate)
const IS_MAC = CALCU_HOST_IS_MAC;
const DEFAULT_MODEL = "PC-1403H";

// The art of each model with a faceplate and its width / height, known
// before the session is (layout and prerender need it): app/Faceplate1403Layout's
// image size.
const FACE_ART = { "PC-1403H": "pc1403h.png" };
const FACE_ASPECT = { "PC-1403H": 2576 / 1150 };

// Before `c1403.shell-product` answered: the shell's frame with nothing of
// the product's yet.
const C1403_NO_PRODUCT = { name: "Calc-U-1403", items: [], variantLabels: {}, barModelLabels: {}, moduleSlotPinOuts: [], placesWithoutControl: [], placesOnPaper: [] };

// The calculator face: the library's ShellFaceplate with the model's art,
// and a host SHIFT tap (down and up at once, too short for the held keys)
// drawn pressed for a moment: `shiftFlash` counts the taps.
function C1403Face({ shell, model, map, width, colours, shiftFlash }) {
  const [flashing, setFlashing] = React.useState(false);
  React.useEffect(() => {
    if (!shiftFlash) return undefined;
    setFlashing(true);
    const t = setTimeout(() => setFlashing(false), 150);
    return () => clearTimeout(t);
  }, [shiftFlash]);
  return (
    <ShellFaceplate shell={shell} model={model} map={map} width={width} colours={colours}
      art={FACE_ART[model] || FACE_ART[DEFAULT_MODEL]} aspect={FACE_ASPECT[model] || FACE_ASPECT[DEFAULT_MODEL]}
      flashed={flashing ? ["shift"] : null} />
  );
}

// The props: the shared ones of embedProps
// (width, keyboard, layout, preset, height, model, workerUrl). One layout:
// `layout` takes "auto" only (the default). `model` is the model's name
// (PC-1403H); `preset` a path of the bundle, with or without `examples:`.
function CalcU1403(props) {
  const embedded = embedProps(props, { name: "CalcU1403", layouts: ["auto"], layout: "auto" });
  const { width, height, keyboard } = embedded;
  const modelProp = embedded.model ? String(embedded.model) : "";
  const shell = useShell("Calc-U-1403", { ...embedded, model: modelProp, preset: bundlePathOf(embedded.preset) });
  const rootRef = React.useRef(null);
  const hostKeys = React.useRef(null);        // the host keys held (the library's calcuHostKeys)
  if (!hostKeys.current) hostKeys.current = calcuHostKeys();
  const [shiftFlash, setShiftFlash] = React.useState(0);   // SHIFT taps, drawn as a flash
  const shiftTap = React.useRef(null);        // time the bare Shift went down
  const sRef = React.useRef(null);

  React.useEffect(() => { if (rootRef.current) rootRef.current.calcuShell = shell; }, [shell]);

  const start = useShellState(shell, (st) => st.start);
  const failure = useShellState(shell, (st) => st.failure);

  const sendChecked = (name, args) => (sRef.current ? sRef.current.sendChecked(name, args) : Promise.resolve({ done: false }));
  const send = (name, args) => (shell ? shell.send(name, args || null) : Promise.resolve({ done: false, reason: "" }));

  // A drop and Load Preset… are the session's `open`: it decides what the
  // files are and refuses with a notice.
  const openFiles = (files, way) => calcuOpenFiles(sendChecked, files, way);

  const { product, ready: productReady, chrome } = useShellProduct(shell, {
    request: "c1403.shell-product", fallback: C1403_NO_PRODUCT, version: CalcU1403.version, build: CalcU1403.build,
    buildTime: CalcU1403.buildTime, copyScreen: null, openFiles,
  });

  const s = useCalcuShell(shell, product, CALCU_SHELL_WEB_TRAITS);
  sRef.current = s;
  // The product's chrome (app/Chrome1403) as the root's custom properties,
  // light or dark with the system.
  const dark = useColourScheme();
  const chromeStyle = React.useMemo(() => calcuChromeStyle(chrome, dark), [chrome, dark]);
  // The colours the LCD is painted in.
  const chromeColours = chrome ? (dark && chrome.dark ? chrome.dark : chrome.light) : null;
  const cs = s.inputs.controlState;
  const busy = !!(s.inputs.busy && s.inputs.busy.operationRuns);
  const model = (cs && cs.model) || modelProp || DEFAULT_MODEL;

  const maps = useFaceplateMaps(shell, "c1403.faceplate-map", model);

  // Ready once the start (an operation: the model, then its preset) is
  // over: keys pressed while an operation runs are dropped.
  const [started, setStarted] = React.useState(false);
  React.useEffect(() => { if (!started && s.started && s.inputs.busy && !busy) setStarted(true); }, [s.started, busy, s.inputs.busy]);
  const ready = start === "running" && started && !!maps[model] && productReady;

  // The keyboard reaches the calculator without a click first: the client
  // takes the focus once it runs and after each dialog, unless the host
  // page has put it elsewhere.
  const modalOpen = !!s.open || !!s.notice;
  React.useEffect(() => {
    const el = rootRef.current;
    if (!keyboard || !ready || modalOpen || !el) return;
    const active = document.activeElement;
    if (!active || active === document.body) el.focus({ preventScroll: true });
  }, [keyboard, ready, modalOpen]);

  // After a tap or click anywhere but a text field or picker, the keyboard
  // goes back to the calculator; a dialog keeps its own focus, and so does
  // a host page element outside the client.
  const reclaimFocus = () => {
    const el = rootRef.current;
    if (!keyboard || !el) return;
    setTimeout(() => {
      if (el.querySelector(".calcu-shell-modal")) return;
      const active = document.activeElement;
      if (active && active !== document.body && !el.contains(active)) return;
      if (active && active !== el && /^(INPUT|SELECT|TEXTAREA)$/.test(active.tagName)) return;
      el.focus({ preventScroll: true });
    }, 0);
  };
  // A button in the client never keeps the focus: every key goes to the
  // calculator.
  const onFocusCapture = (e) => {
    if (e.target.tagName === "BUTTON" && !e.target.closest(".calcu-shell-modal")) reclaimFocus();
  };

  // ── Keyboard: the session's keyboard map (app/Product1403 KeyboardMap1403)
  const releaseHeldKeys = () => {
    if (hostKeys.current.focusLost() && shell) send("focus-lost");   // every held key comes up
    shiftTap.current = null;
  };
  const onKeyDown = (e) => {
    if (!keyboard || !shell || !s.started || modalOpen) return;
    shell.unlockAudio();
    // A key with ⌘ (Ctrl elsewhere) is the browser's; ⌘V / Ctrl+V comes as
    // the paste event.
    if (IS_MAC ? e.metaKey : e.ctrlKey && !e.altKey) { shiftTap.current = null; return; }
    if (e.repeat) { e.preventDefault(); return; }
    if (e.key === "Shift") { shiftTap.current = performance.now(); return; }
    shiftTap.current = null;
    if (e.key === "Dead" || e.isComposing) return;
    // Function keys stay the browser's.
    if (/^F\d+$/.test(e.key)) return;
    e.preventDefault();
    const down = hostKeys.current.down(e);   // through the keyboard map; none while held
    if (down) send("host-key-down", down);
  };
  const onKeyUp = (e) => {
    if (!shell) return;
    if (e.key === "Shift") {
      const tapped = shiftTap.current !== null && performance.now() - shiftTap.current <= SHIFT_TAP_MS;
      shiftTap.current = null;
      // A SHIFT tap is one press of the machine's SHIFT key (the wall-time
      // rule stays here; the engine holds it its minimum).
      if (tapped) {
        send("screen-key-down", { key: "shift", pointer: SHIFT_TAP_POINTER });
        send("screen-key-up", { key: "shift", pointer: SHIFT_TAP_POINTER });
        setShiftFlash((n) => n + 1);
      }
    }
    const up = hostKeys.current.up(e);
    if (up) send("host-key-up", up);
  };

  // ── Layout ──────────────────────────────────────────────────────────
  const [measured, setMeasured] = React.useState({ w: width || 0, h: height || 0 });
  React.useEffect(() => {
    if (width && height) { setMeasured({ w: width, h: height }); return undefined; }
    const el = rootRef.current && rootRef.current.parentElement;
    if (!el) return undefined;
    const ro = new ResizeObserver(() => setMeasured({ w: width || el.clientWidth, h: height || el.clientHeight }));
    ro.observe(el);
    return () => ro.disconnect();
  }, [width, height]);
  const W = measured.w || 900, H = measured.h || 500;
  const mobile = !!s.traits.mobile;
  const menuHeight = mobile ? 0 : MENU_HEIGHT;   // mobile has no menu bar
  // The library's view rule on app/'s chrome: the faceplate as large as
  // the window allows. The panels are the ones the control state lists;
  // with none to show, the rule keeps the faceplate in every window.
  const sizes = (chrome && chrome.sizes) || {};
  const panelsToShow = !!(cs && Array.isArray(cs.panels) && cs.panels.length > 0);
  const view = calcuShellView({
    width: W, height: H, faceplateAspect: FACE_ASPECT[model] || FACE_ASPECT[DEFAULT_MODEL],
    fixedHeight: menuHeight + (sizes.barHeight || BAR_HEIGHT_UNTIL_CHROME),
    panelsMinWidth: sizes.panelsMinWidth || 0, panelsMinHeight: sizes.panelsMinHeight || 0,
    mobile, faceplateUsableWidth: sizes.faceplateUsableWidth || 0, panelsToShow,
  });
  const faceWidth = Math.max(200, view.faceplateWidth);
  // The bar below the faceplate by the library's rule, centred under it.
  const barRef = React.useRef(null);
  const barFit = useShellBarFit(barRef, faceWidth, W);

  const romsMissing = !!s.romsMissing && !s.started;
  const failed = start === "failed";
  return (
    <div className="calcu-client" ref={rootRef} tabIndex={0} style={{ ...chromeStyle, width: W, height: H }}
      data-ready={ready ? "true" : "false"} data-model={model}
      onKeyDown={onKeyDown} onKeyUp={onKeyUp} onBlur={releaseHeldKeys}
      onPointerDown={() => { shiftTap.current = null; if (shell) shell.unlockAudio(); }}
      onPointerUp={reclaimFocus}
      onFocusCapture={onFocusCapture}
      onChange={(e) => {
        if (e.target.tagName === "SELECT" && !e.target.closest(".calcu-shell-modal")) { e.target.blur(); reclaimFocus(); }
      }}
      onPaste={(e) => {
        const text = e.clipboardData && e.clipboardData.getData("text/plain");
        if (text && shell) { e.preventDefault(); send("paste", { text }); }
      }}
      {...calcuFileDrop(shell ? openFiles : null)}>
      {!mobile && <ShellMenuBar shell={s} />}
      {/* The library's storage sentence. */}
      <ShellStorageBanner shell={shell} />
      <div className="calcu-face-row">
        {romsMissing && <ShellRomsMissing shell={s} />}
        {failed && !romsMissing && <div className="calcu-shell-roms-missing" data-calcu="start-failed" role="alert">{failure}</div>}
        {!romsMissing && !failed && <C1403Face shell={shell} model={model} map={maps[model] || null} width={faceWidth} colours={chromeColours} shiftFlash={shiftFlash} />}
      </div>
      <div className="calcu-controlbar" ref={barRef} style={{ width: barFit.width, alignSelf: "center" }}>
        <ShellControlBar shell={s} compact={!barFit.labels} />
      </div>
      <ShellDialogs shell={s} />
    </div>
  );
}

CalcU1403.version = "__CALC_VERSION__";
CalcU1403.build = "__CALC_BUILD__";   // tools/build-id.cmake
CalcU1403.buildTime = "__CALC_BUILD_TIME__";
if (typeof window !== "undefined") window.CalcU1403 = CalcU1403;
