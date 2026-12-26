// A product page whose faceplate is a picture (ShellFaceplate), the shell's
// control bar below it and its panels under both: the glue such pages
// share. The session is the React set's
// (useShell); everything sent is a library command or one of the product's,
// nothing decided here. The page owns the physical keyboard while focused
// and the drop. It binds no shortcut to a menu item: those keys are the
// browser's; the paste event still types.
//
//   useShellClient(props, options) → client
//     props: the component's, the shared ones of embedProps (width,
//     keyboard, layout, preset, height, model, workerUrl, paperWindow; one
//     layout, "auto"). options:
//       name          the component's name (for embedProps); its version,
//                     build and buildTime are `component`'s
//       product       the product's name (useShell's)
//       prefix        its requests' prefix (`<prefix>.shell-product`,
//                     `<prefix>.faceplate-map`)
//       noProduct     the shell's frame before the product's data came
//       defaultModel  the model drawn before the control state names one
//       faceArt, faceAspect  each model's art and its width / height
//       fallbackSize  {w, h}: the room before it was measured
//       browserKeys   (key, model) → whether the key stays the browser's
//                     (function keys the model has no use for)
//       modalOpen     a dialog of the product's own is open
//       copyScreen, acts  useShellProduct's
//       (File ▸ Load Program… and the program flows are the library's,
//       useProgramLoading, where the product has a program loader: no acts)
//       panelsToShow  (controlState) → whether there are panels to show
//                     (the view rule's panelsToShow; absent: not passed)
//     client: {embedded, shell, s, rootRef, send, sendChecked, notify,
//     openFiles, chrome, chromeStyle, controlState, model, view, faceWidth,
//     mobile, ready, romsMissing, failed, ...} — what <ShellClient> draws
//     and what the product's own parts read.
//
//   <ShellClient client faceHidden barProps savedMedia after>{panels}</ShellClient>
//     the client's root (calcu-client calcu-shell-client): the menu bar
//     (desktop), the storage banner, the faceplate (or ROMs missing, or
//     the failed start), the control bar
//     (ShellControlBar with `barProps`) centred under the faceplate,
//     `children` (the panels), the shell's dialogs, the program flows'
//     dialogs, `after`. `faceHidden`:
//     the panels alone, faceplate and bar out of sight.
//
// Test hook: the root element's `calcuShell` is the shell (createShell).

// shell.css: the menu bar, 26 px, is taller on a touch screen (pointer: coarse).
const CALCU_CLIENT_MENU_HEIGHT = typeof matchMedia !== "undefined" && matchMedia("(pointer: coarse)").matches ? 40 : 26;
const CALCU_CLIENT_BAR_HEIGHT_UNTIL_CHROME = 40;   // the control bar before the engine answered
const CALCU_SHIFT_TAP_MS = 400;
const CALCU_SHIFT_TAP_POINTER = 1000;   // the screen press a SHIFT tap is sent as (no pointer of the faceplate)

function useShellClient(props, o) {
  const embedded = embedProps(props, { name: o.name, layouts: ["auto"], layout: "auto" });
  const { width, height, keyboard } = embedded;
  const modelProp = embedded.model ? String(embedded.model) : "";
  const shell = useShell(o.product, { ...embedded, model: modelProp, preset: bundlePathOf(embedded.preset) });
  const rootRef = React.useRef(null);
  const hostKeys = React.useRef(null);        // the host keys held (the library's calcuHostKeys)
  if (!hostKeys.current) hostKeys.current = calcuHostKeys();
  const [shiftFlash, setShiftFlash] = React.useState(0);   // SHIFT taps, drawn as a flash
  const shiftTap = React.useRef(null);        // time the bare Shift went down
  const sRef = React.useRef(null);

  React.useEffect(() => { if (rootRef.current) rootRef.current.calcuShell = shell; }, [shell]);

  const start = useShellState(shell, (st) => st.start);
  const failure = useShellState(shell, (st) => st.failure);

  const notify = (text) => { if (sRef.current) sRef.current.notify(text); };
  const sendChecked = (name, args) => (sRef.current ? sRef.current.sendChecked(name, args) : Promise.resolve({ done: false }));
  const send = (name, args) => (shell ? shell.send(name, args || null) : Promise.resolve({ done: false, reason: "" }));

  // A drop and Load Preset… are the session's `open`: it decides what the
  // files are (several are one folder in /uploads, its preset opened),
  // keeps them while busy, refuses with a notice and asks before a medium
  // of the same name is replaced (the shell's question).
  const openFiles = (files, way) => calcuOpenFiles(sendChecked, files, way);

  const { component } = o;
  const { product, ready: productReady, chrome } = useShellProduct(shell, {
    request: `${o.prefix}.shell-product`, fallback: o.noProduct, version: component.version, build: component.build,
    buildTime: component.buildTime, copyScreen: o.copyScreen || null, openFiles, acts: o.acts,
    loadProgram: () => programs.loadProgram(),
  });
  // The program flows, where the product has a program loader.
  const programs = useProgramLoading(shell, product, { sendChecked, notify });

  const s = useCalcuShell(shell, product, CALCU_SHELL_WEB_TRAITS);
  sRef.current = s;
  // The product's chrome (app/'s) as the root's custom properties, light or
  // dark with the system.
  const dark = useColourScheme();
  const chromeStyle = React.useMemo(() => calcuChromeStyle(chrome, dark), [chrome, dark]);
  // The colours the LCD is painted in (its glass and ink).
  const chromeColours = chrome ? (dark && chrome.dark ? chrome.dark : chrome.light) : null;
  const cs = s.inputs.controlState;
  const busy = !!(s.inputs.busy && s.inputs.busy.operationRuns);
  const model = (cs && cs.model) || modelProp || o.defaultModel;

  // The faceplate maps, one request per model.
  const maps = useFaceplateMaps(shell, `${o.prefix}.faceplate-map`, model);

  // Ready once the start (an operation: the model, then its preset) is
  // over: keys pressed while an operation runs are dropped.
  const [started, setStarted] = React.useState(false);
  React.useEffect(() => { if (!started && s.started && s.inputs.busy && !busy) setStarted(true); }, [s.started, busy, s.inputs.busy]);
  const ready = start === "running" && started && !!maps[model] && productReady;

  // The keyboard reaches the calculator without a click first: the client
  // takes the focus once it runs and after each dialog, unless the host
  // page has put it elsewhere.
  const modalOpen = !!o.modalOpen || programs.open || !!s.open || !!s.notice;
  React.useEffect(() => {
    const el = rootRef.current;
    if (!keyboard || !ready || modalOpen || !el) return;
    const active = document.activeElement;
    if (!active || active === document.body) (el.querySelector(".calcu-settings") || el).focus({ preventScroll: true });
  }, [keyboard, ready, modalOpen, s.settingsOpen]);

  // After a tap or click anywhere but a text field or picker, the keyboard
  // goes back to the calculator. A control-bar button that kept it would be
  // pressed again by ENTER or SPACE. A dialog keeps its own focus, and so
  // does a host page element outside the client.
  const reclaimFocus = () => {
    const el = rootRef.current;
    if (!keyboard || !el) return;
    setTimeout(() => {
      if (el.querySelector(".calcu-shell-modal")) return;
      const active = document.activeElement;
      if (active && active !== document.body && !el.contains(active)) return;
      if (active && active.closest(".calcu-settings")) return;   // opened by this very click
      if (active && active !== el && /^(INPUT|SELECT|TEXTAREA)$/.test(active.tagName)) return;
      el.focus({ preventScroll: true });
    }, 0);
  };

  // ── Keyboard: the session's keyboard map (MainWindow::keyPressEvent /
  // keyReleaseEvent)
  const onKeyDown = (e) => {
    if (!keyboard || !shell || !s.started || modalOpen) return;
    shell.unlockAudio();
    // A key with ⌘ (Ctrl elsewhere) is the browser's: no menu item has a
    // shortcut here; ⌘V / Ctrl+V comes as the paste event.
    if (CALCU_HOST_IS_MAC ? e.metaKey : e.ctrlKey && !e.altKey) { shiftTap.current = null; return; }
    if (e.repeat) { e.preventDefault(); return; }
    if (e.key === "Shift") { shiftTap.current = performance.now(); return; }
    shiftTap.current = null;
    if (e.key === "Dead" || e.isComposing) return;
    if (o.browserKeys(e.key, model)) return;
    e.preventDefault();
    const down = hostKeys.current.down(e);   // through the keyboard map; none while held
    if (down) send("host-key-down", down);
  };
  const onKeyUp = (e) => {
    if (!shell) return;
    if (e.key === "Shift") {
      const tapped = shiftTap.current !== null && performance.now() - shiftTap.current <= CALCU_SHIFT_TAP_MS;
      shiftTap.current = null;
      // A SHIFT tap is one press of the machine's SHIFT key (the wall-time
      // rule stays here; the engine holds it its minimum).
      if (tapped) {
        send("screen-key-down", { key: "shift", pointer: CALCU_SHIFT_TAP_POINTER });
        send("screen-key-up", { key: "shift", pointer: CALCU_SHIFT_TAP_POINTER });
        setShiftFlash((n) => n + 1);   // too short for the held keys to show
      }
    }
    // The engine keeps a quick tap down long enough to be scanned.
    const up = hostKeys.current.up(e);
    if (up) send("host-key-up", up);
  };

  // The root's handlers: the keys, the focus, audio, the paste and the drop.
  const rootHandlers = {
    onKeyDown, onKeyUp,
    onBlur: () => {
      if (hostKeys.current.focusLost() && shell) send("focus-lost");   // every held key comes up
      shiftTap.current = null;
    },
    onPointerDown: (e) => {
      shiftTap.current = null;
      if (shell) shell.unlockAudio();
      // Beside the Settings window: the keys are the calculator's again.
      const active = document.activeElement;
      if (keyboard && active && active.closest(".calcu-settings") && !e.target.closest(".calcu-settings"))
        rootRef.current.focus({ preventScroll: true });
    },
    onPointerUp: reclaimFocus,
    // A button in the client never keeps the focus: every key, Tab included,
    // goes to the calculator. iOS moves the focus there on its own (a tapped
    // button after the tap, a menu title on its first letter typed on a
    // hardware keyboard).
    onFocusCapture: (e) => {
      if (e.target.tagName === "BUTTON" && !e.target.closest(".calcu-shell-modal, .calcu-settings")) reclaimFocus();
    },
    onChange: (e) => {
      if (e.target.tagName === "SELECT" && !e.target.closest(".calcu-shell-modal")) { e.target.blur(); reclaimFocus(); }
    },
    onPaste: (e) => {
      const text = e.clipboardData && e.clipboardData.getData("text/plain");
      if (text && shell) { e.preventDefault(); send("paste", { text }); }
    },
    ...calcuFileDrop(shell ? openFiles : null),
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
  const W = measured.w || o.fallbackSize.w, H = measured.h || o.fallbackSize.h;
  const mobile = !!s.traits.mobile;
  const menuHeight = mobile ? 0 : CALCU_CLIENT_MENU_HEIGHT;   // mobile has no menu bar
  // The library's view rule on app/'s chrome: the faceplate as large as
  // the window allows; the panels below it where the room below takes
  // them, else by the product's fallback.
  const sizes = (chrome && chrome.sizes) || {};
  const faceAspect = o.faceAspect[model] || o.faceAspect[o.defaultModel];
  const view = calcuShellView({
    width: W, height: H, faceplateAspect: faceAspect,
    fixedHeight: menuHeight + (sizes.barHeight || CALCU_CLIENT_BAR_HEIGHT_UNTIL_CHROME),
    panelsMinWidth: sizes.panelsMinWidth || 0, panelsMinHeight: sizes.panelsMinHeight || 0,
    debuggerMinWidth: sizes.debuggerMinWidth || 0, debuggerMinHeight: sizes.debuggerMinHeight || 0,
    mobile, faceplateUsableWidth: sizes.faceplateUsableWidth || 0,
    ...(o.panelsToShow && { panelsToShow: o.panelsToShow(cs) }),
  });
  const faceWidth = Math.max(200, view.faceplateWidth);
  // The bar below the faceplate by the library's rule: its labels and its
  // width, centred under the faceplate.
  const barRef = React.useRef(null);
  const barFit = useShellBarFit(barRef, faceWidth, W);

  return {
    embedded, shell, s, rootRef, rootHandlers, send, sendChecked, notify, openFiles, start, failure,
    chrome, chromeStyle, chromeColours, controlState: cs, model, map: maps[model] || null, ready, mobile, W, H, menuHeight,
    view, faceWidth, faceArt: o.faceArt[model] || o.faceArt[o.defaultModel], faceAspect, barRef, barFit, shiftFlash,
    romsMissing: !!s.romsMissing && !s.started, failed: start === "failed", programDialogs: programs.element,
  };
}

function ShellClient({ client: c, faceHidden, barProps, savedMedia, after, children }) {
  const { s, shell } = c;
  return (
    <div className="calcu-client calcu-shell-client" ref={c.rootRef} tabIndex={0} style={{ ...c.chromeStyle, width: c.W, height: c.H }}
      data-ready={c.ready ? "true" : "false"} data-model={c.model} {...c.rootHandlers}>
      {!c.mobile && <ShellMenuBar shell={s} />}
      {/* The library's storage sentence. */}
      <ShellStorageBanner shell={shell} />
      <div className="calcu-face-row" style={faceHidden ? { display: "none" } : undefined}>
        <ShellRomsMissing shell={s} start={c.start} failure={c.failure} />
        {!c.romsMissing && !c.failed && (
          <ShellFaceplate shell={shell} model={c.model} map={c.map} width={c.faceWidth} colours={c.chromeColours}
            art={c.faceArt} aspect={c.faceAspect} flashKey="shift" flashCount={c.shiftFlash}
            switches={c.controlState && c.controlState.machineControls}
            wheel={c.embedded.paperWindow /* the full app; in a page around the demo the wheel scrolls that page */} />
        )}
      </div>
      <div className="calcu-controlbar" ref={c.barRef}
        style={faceHidden ? { display: "none" } : { width: c.barFit.width, alignSelf: "center" }}>
        <ShellControlBar shell={s} compact={!c.barFit.labels} dropped={c.barFit.dropped} {...barProps} />
      </div>
      {children}
      <ShellDialogs shell={s} savedMedia={savedMedia} room={{ width: c.W, height: c.H, top: c.menuHeight }} />
      {c.programDialogs}
      {after}
    </div>
  );
}
