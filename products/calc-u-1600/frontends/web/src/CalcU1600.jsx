// CalcU1600 -- the web client, and the one global calc.js exposes
// (docs/developer/Web-Client.md has the props). Put together from the React
// set's shell: the shell's menu bar, the faceplate
// scaled to the width with the shell's pointer (useShellFaceplate), the
// shell's control bar with the product's disk controls (product entry
// `c1600.disk-controls`) and the cassette controls, and the
// shell's area for panels with the paper panel, the INSPECTOR and the
// CE-158's printer panel; the shell's settings, About, notices and
// "Loading…". The session is the React set's (useShell); everything sent is a
// library command or one of the product's (`c1600.*`), nothing decided here.
// The page owns the physical keyboard while focused, the drop, and the
// dialog-led flows of the program files (Load BASIC Program…, Load Machine
// Code…). It binds no shortcut to a menu item: those keys are the
// browser's; the paste event still types.
//
// Test hook: the root element's `calcuShell` is the shell (createShell).

// calc.css: the menu bar is taller on a touch screen (pointer: coarse).
const MENU_HEIGHT = typeof matchMedia !== "undefined" && matchMedia("(pointer: coarse)").matches ? 40 : 26;
const BAR_HEIGHT_UNTIL_CHROME = 40;   // the control bar before the engine answered
const SHIFT_TAP_MS = 400;
const SHIFT_TAP_POINTER = 1000;   // the screen press a SHIFT tap is sent as (no pointer of the faceplate)
const IS_MAC = CALCU_HOST_IS_MAC;
const DEFAULT_MODEL = "PC-1500A";

// A grey image (Copy Screen) as a PNG Blob.
function grayPng(image) {
  const canvas = document.createElement("canvas");
  canvas.width = image.width;
  canvas.height = image.height;
  const ctx = canvas.getContext("2d");
  const data = ctx.createImageData(image.width, image.height);
  for (let i = 0; i < image.pixels.length; i++) {
    const v = image.pixels[i];
    data.data[4 * i] = v;
    data.data[4 * i + 1] = v;
    data.data[4 * i + 2] = v;
    data.data[4 * i + 3] = 255;
  }
  ctx.putImageData(data, 0, 0);
  return canvasPng(canvas);
}

// The standard "save" glyph: a diskette.
function SaveIcon() {
  return (
    <svg className="calcu-save-icon" viewBox="0 0 16 16" aria-hidden="true">
      <path d="M2.5 1.5h9l2.5 2.5v9.5a1 1 0 0 1-1 1h-10.5a1 1 0 0 1-1-1v-11a1 1 0 0 1 1-1z" fill="#3d6fb6" />
      <rect x="4" y="1.5" width="7" height="4.5" fill="#e9eef6" />
      <rect x="8.5" y="2.3" width="1.6" height="2.9" fill="#3d6fb6" />
      <rect x="3.5" y="8.5" width="9" height="6" rx="0.5" fill="#fff" />
    </svg>
  );
}

// The module picker of a slot (the library's ShellSlotPicker), with its
// Name & Save button (the product's nameAndSave.slotButtons).
function SlotControls(props) {
  return <ShellSlotPicker {...props} icon={<SaveIcon />} />;
}

// The cassette's controls (the shell's media control of the kind
// `cassette`): the tape picker (Blank records into memory), Name & Save,
// the counter with the motor (`c1600.lamps`, read here: a running tape
// re-renders these controls only).
function TapeControls({ shell, entry }) {
  const lamps = useTopic(shell.shell, "c1600.lamps");
  const place = calcuMediaPlace(shell.inputs.media, "cassette");
  const ok = calcuShellAvailability(entry, "insert");
  return (
    <fieldset className="calcu-bar-fieldset" disabled={!ok.now} title={ok.now ? undefined : ok.reason}>
      <span className="calcu-bar-label">Cassette:</span>
      <CalcuMediaPicker place={place} send={(c, a) => shell.shell.send(c, a)} />
      <ShellNameAndSaveButton shell={shell} place="cassette" icon={<SaveIcon />} />
      <span className={`calcu-tape-counter${lamps && lamps.tapeMotor ? " on" : ""}${!lamps || lamps.tapeEmpty ? " empty" : ""}`}
        data-lamp="tape" title={lamps ? lamps.tapeTip : "No cassette"}>
        {lamps ? lamps.tapeCounter : "0:00"}
      </span>
    </fieldset>
  );
}

// The CE-1600F's disk controls:
// shown while a PC-1600 has the CE-1600P (the product entry
// `c1600.disk-controls`), last on the bar; usable while no operation runs
// (the media place's insert, its reason the tooltip).
function DiskControls({ s }) {
  const lamps = useTopic(s.shell, "c1600.lamps");
  const cs = s.inputs.controlState;
  const entry = cs && cs.product ? cs.product["c1600.disk-controls"] : null;
  if (!entry || !entry.shown) return null;
  const floppy = calcuShellList(cs, "mediaPlaces").find((m) => calcuShellText(m, "id") === "floppy");
  const insert = floppy ? calcuShellAvailability(floppy, "insert") : { now: true, reason: "" };
  const place = insert.now ? calcuMediaPlace(s.inputs.media, "floppy") : null;
  const side = place && place.holds && place.holds.side ? 1 : 0;
  const send = (c, a) => s.shell.send(c, a);
  return (
    <fieldset className="calcu-bar-fieldset" data-calcu="bar-disk" disabled={!insert.now} title={insert.now ? undefined : insert.reason}>
      <span className="calcu-bar-label">Disk:</span>
      {place ? <CalcuMediaPicker place={place} send={send} />
        : <select className="calcu-media-picker" data-calcu="media-picker-floppy" disabled><option>(empty)</option></select>}
      <button type="button" className="calcu-button calcu-compact" disabled={!place || !place.holds}
        title="Eject and turn the disk over" data-calcu="disk-side" aria-label="Disk side"
        onClick={() => send("media.turn", { place: "floppy" })}>
        {String(side)}
      </button>
      <ShellNameAndSaveButton shell={s} place="floppy" label="disk" icon={<SaveIcon />} />
      <span className={`calcu-lamp${lamps && lamps.floppyMotor ? " on" : ""}`} data-lamp="floppy"
        title="Drive active -- wait for this to go dark before turning the disk over">●</span>
    </fieldset>
  );
}

const C1600_MEDIA_CONTROLS = { cassette: TapeControls };

// The paper panel is placed by the product's layout (the INSPECTOR,
// the paper, the CE-158's printer, in this order; only with room), so the
// shell's area draws none of its own.
const C1600_PANELS = { paper: () => null };

// Before `c1600.shell-product` answered: the shell's frame with nothing of
// the product's yet.
const C1600_NO_PRODUCT = { name: "Calc-U-1600", items: [], variantLabels: {}, barModelLabels: {}, moduleSlotPinOuts: [], placesWithoutControl: [], placesOnPaper: [] };

// The props: the shared ones of embedProps
// (width, keyboard, layout, preset, height, model, workerUrl, paperWindow).
// One layout:
// `layout` takes "auto" only (the default); embedProps ignores another value
// with an app log warning. `model` is the model's name (PC-1600); `preset` a
// path of the bundle, with or without `examples:`.
function CalcU1600(props) {
  const embedded = embedProps(props, { name: "CalcU1600", layouts: ["auto"], layout: "auto" });
  const { width, height, keyboard } = embedded;
  const modelProp = embedded.model ? String(embedded.model) : "";
  const shell = useShell("Calc-U-1600", { ...embedded, model: modelProp, preset: bundlePathOf(embedded.preset) });
  const rootRef = React.useRef(null);
  const hostKeys = React.useRef(null);        // the host keys held (the library's calcuHostKeys)
  if (!hostKeys.current) hostKeys.current = calcuHostKeys();
  const [shiftFlash, setShiftFlash] = React.useState(0);   // SHIFT taps, drawn as a flash
  const shiftTap = React.useRef(null);        // time the bare Shift went down
  const programFlow = React.useRef(false);    // a program flow runs (one at a time)
  const dialogs = useDialogs();
  const sRef = React.useRef(null);

  React.useEffect(() => { if (rootRef.current) rootRef.current.calcuShell = shell; }, [shell]);

  const start = useShellState(shell, (st) => st.start);
  const failure = useShellState(shell, (st) => st.failure);
  const programs = useStream(shell, "c1600.program-opened");

  const tell = (text) => { if (sRef.current) sRef.current.notify(text); };
  const sendChecked = (name, args) => (sRef.current ? sRef.current.sendChecked(name, args) : Promise.resolve({ done: false }));
  const send = (name, args) => (shell ? shell.send(name, args || null) : Promise.resolve({ done: false, reason: "" }));

  // A drop and Load Preset… are the session's `open`: it decides what the
  // files are (several are one folder in /uploads, its preset opened),
  // keeps them while busy, refuses with a notice and asks before a medium
  // of the same name is replaced (the shell's question). A program file comes back as the stream c1600.program-opened.
  const openFiles = (files, way) => calcuOpenFiles(sendChecked, files, way);

  // Load BASIC Program / Load Machine Code on a file: the session's file kind, the WAV's choice, then the load.
  // `index`: the file of a WAV already chosen (from 1); otherwise asked when
  // it holds several.
  // The file of a WAV that holds several (from 1); 0 when
  // there is nothing to choose, null when the user cancels.
  const pickWavFile = async (title, name, tapeFiles) => {
    if (!tapeFiles || tapeFiles.length <= 1) return 0;
    const names = tapeFiles.map((n, i) => `${i + 1}. ${n}`);
    const picked = await dialogs.ask("choice", { title, text: `${name} holds ${names.length} files. Load which one?`, options: names });
    return picked === null ? null : picked + 1;
  };
  const openProgram = async (kind, name, bytes, index) => {
    const title = kind === "basic" ? "Load BASIC Program" : "Load Machine Code";
    if (!index) {
      const k = await shell.request("c1600.file-kind", { bytes });
      index = await pickWavFile(title, name, k.done && k.value ? k.value.tapeFiles : null);
      if (index === null) return;
    }
    index = index || 0;
    if (kind === "basic") {
      await sendChecked("c1600.load-basic", { name, bytes, file: index });
      return;
    }
    const planned = await shell.request("c1600.code-plan", { bytes, file: index, address: "" });
    const plan = planned.done ? planned.value : { refusal: planned.reason };
    let address = "";
    if (plan.needsAddress) {
      address = await dialogs.ask("address", { shell, plan, bytes, index });
      if (address === null) return;
    } else if (plan.refusal) { tell(`${name}: ${plan.refusal}`); return; }
    const r = await sendChecked("c1600.load-code", { name, bytes, file: index, address });
    if (!r.done) return;
    await dialogs.ask("loaded", { result: r.value });
    // Type the proposed CALL, ready to run: the user presses ENTER.
    send("paste", { text: r.value.callCommand });
  };
  const pickProgram = async (kind) => {
    const [f] = await calcuPickFiles(kind === "basic" ? ".bas,.bbin,.wav" : ".bin,.wav", false);
    if (f) openProgram(kind, f.name, await fileBytes(f));
  };

  // A program file the session opened runs the flow
  // of Load BASIC Program… or Load Machine Code… without its file dialog.
  // A WAV with several files asks which one; the file chosen goes to the
  // flow of its own kind. One flow at a time: one that comes meanwhile is
  // dropped with an app log line. The last program taken marks the place in the
  // stream (which keeps only its last items and starts anew on a reset).
  const programTaken = React.useRef(null);
  React.useEffect(() => {
    if (!shell || dialogs.open) return;
    const fresh = calcuStreamAfter(programs, programTaken.current);
    if (!fresh.length) return;
    const p = fresh[0];
    programTaken.current = p;
    if (programFlow.current) { calcuAppLog("info", `Open: a program flow runs; ${p.name} is dropped.`); return; }
    programFlow.current = true;
    (async () => {
      let flow = p.kind === "machine-code-program" ? "code" : "basic";
      const k = await shell.request("c1600.file-kind", { bytes: p.bytes });
      const { tapeFiles, tapeKinds } = (k.done && k.value) || {};
      const index = await pickWavFile("Open", p.name, tapeFiles);
      if (index === null) return;
      if (index && tapeKinds && tapeKinds[index - 1]) flow = tapeKinds[index - 1].startsWith("code-") ? "code" : "basic";
      await openProgram(flow, p.name, p.bytes, index);
    })().finally(() => { programFlow.current = false; });
  }, [shell, programs, dialogs.open]);

  const copyScreen = () => {
    // Armed in the click, as the paper's Copy; a refused picture disarms it:
    // nothing is copied, and the app log names the session's reason.
    armClipboard({ text: true });
    const notMade = (why) => {
      calcuDisarmClipboard();
      calcuAppLog("warn", `Copy Screen: ${why}`);
    };
    shell.request("c1600.screen-image", null).then(async (r) => {
      if (!r.done || !r.value) return notMade(r.reason || "the screen's picture did not come");
      const bytes = new Uint8Array(await (await grayPng(r.value)).arrayBuffer());
      const ignored = () => {};   // the app log has told the outcome
      return calcuCopyPicture({ bytes, text: r.value.text, name: "screen.png" }, ignored, ignored, "The screen's");
    }).catch((e) => notMade(calcuErrorText(e)));
  };

  // The product's shell data with the page's acts. Load Preset…: the
  // picked files through the session's `open` (a preset with the files it
  // names, as one folder).
  const { product, ready: productReady, chrome } = useShellProduct(shell, {
    request: "c1600.shell-product", fallback: C1600_NO_PRODUCT, version: CalcU1600.version, build: CalcU1600.build,
    buildTime: CalcU1600.buildTime, copyScreen, openFiles,
    acts: { "load-basic-program": () => pickProgram("basic"), "load-machine-code": () => pickProgram("code") },
  });

  const s = useCalcuShell(shell, product, CALCU_SHELL_WEB_TRAITS);
  sRef.current = s;
  // The paper's own window: never in the row then.
  const paperWindow = useCalcuPaperWindow(shell, { paperWindow: embedded.paperWindow, product: "Calc-U-1600", notify: tell });
  const ownWindow = paperWindow.ownWindow;
  // The product's chrome (app/SharpChrome) as the root's custom properties,
  // light or dark with the system.
  const dark = useColourScheme();
  const chromeStyle = React.useMemo(() => calcuChromeStyle(chrome, dark), [chrome, dark]);
  // The colours the LCD is painted in (its glass and ink).
  const chromeColours = chrome ? (dark && chrome.dark ? chrome.dark : chrome.light) : null;
  const cs = s.inputs.controlState;
  const busy = !!(s.inputs.busy && s.inputs.busy.operationRuns);
  const model = (cs && cs.model) || modelProp || DEFAULT_MODEL;

  // The faceplate maps, one request per model.
  const maps = useFaceplateMaps(shell, "c1600.faceplate-map", model);

  // Ready once the start (an operation: the model, then its preset) is
  // over: keys pressed while an operation runs are dropped.
  const [started, setStarted] = React.useState(false);
  React.useEffect(() => { if (!started && s.started && s.inputs.busy && !busy) setStarted(true); }, [s.started, busy, s.inputs.busy]);
  const ready = start === "running" && started && !!maps[model] && productReady;

  // The keyboard reaches the calculator without a click first: the client
  // takes the focus once it runs and after each dialog, unless the host
  // page has put it elsewhere.
  const modalOpen = dialogs.open || !!s.open || !!s.notice;
  React.useEffect(() => {
    const el = rootRef.current;
    if (!keyboard || !ready || modalOpen || !el) return;
    const active = document.activeElement;
    if (!active || active === document.body) el.focus({ preventScroll: true });
  }, [keyboard, ready, modalOpen]);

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
      if (active && active !== el && /^(INPUT|SELECT|TEXTAREA)$/.test(active.tagName)) return;
      el.focus({ preventScroll: true });
    }, 0);
  };
  // A button in the client never keeps the focus: every key, Tab included,
  // goes to the calculator. iOS moves the focus there on its own (a tapped
  // button after the tap, a menu title on its first letter typed on a
  // hardware keyboard).
  const onFocusCapture = (e) => {
    if (e.target.tagName === "BUTTON" && !e.target.closest(".calcu-shell-modal")) reclaimFocus();
  };

  // ── Keyboard (MainWindow::keyPressEvent / keyReleaseEvent) ──────────
  const releaseHeldKeys = () => {
    if (hostKeys.current.focusLost() && shell) send("focus-lost");   // every held key comes up
    shiftTap.current = null;
  };
  const onKeyDown = (e) => {
    if (!keyboard || !shell || !s.started || modalOpen) return;
    shell.unlockAudio();
    // A key with ⌘ (Ctrl elsewhere) is the browser's: no menu item has a
    // shortcut here; ⌘V / Ctrl+V comes as the paste event.
    if (IS_MAC ? e.metaKey : e.ctrlKey && !e.altKey) { shiftTap.current = null; return; }
    if (e.repeat) { e.preventDefault(); return; }
    if (e.key === "Shift") { shiftTap.current = performance.now(); return; }
    shiftTap.current = null;
    if (e.key === "Dead" || e.isComposing) return;
    // Function keys past F6 and the like stay the browser's.
    if (/^F([7-9]|1\d)$/.test(e.key)) return;
    e.preventDefault();
    const down = hostKeys.current.down(e);   // through the keyboard map; none while held
    if (down) send("host-key-down", down);
  };
  const onKeyUp = (e) => {
    if (!shell) return;
    if (e.key === "Shift") {
      const tapped = shiftTap.current !== null && performance.now() - shiftTap.current <= SHIFT_TAP_MS;
      shiftTap.current = null;
      // A SHIFT tap is one press of the machine's shift key (the wall-time
      // rule stays here; the engine holds it its minimum).
      if (tapped) {
        send("screen-key-down", { key: "shift", pointer: SHIFT_TAP_POINTER });
        send("screen-key-up", { key: "shift", pointer: SHIFT_TAP_POINTER });
        setShiftFlash((n) => n + 1);   // too short for the held keys to show
      }
    }
    // The engine keeps a quick tap down long enough to be scanned.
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
  const W = measured.w || 900, H = measured.h || 600;
  const mobile = !!s.traits.mobile;
  const menuHeight = mobile ? 0 : MENU_HEIGHT;   // mobile has no menu bar
  // The library's view rule on app/'s chrome: the faceplate as large as
  // the window allows; the panels' row below it where the room below takes
  // it, else the calculator alone (a phone in landscape); a phone upright
  // (mobile, the faceplate too narrow to use) the panels alone.
  const sizes = (chrome && chrome.sizes) || {};
  const view = calcuShellView({
    width: W, height: H, faceplateAspect: FACE_ASPECT[model] || FACE_ASPECT[DEFAULT_MODEL],
    fixedHeight: menuHeight + (sizes.barHeight || BAR_HEIGHT_UNTIL_CHROME),
    panelsMinWidth: sizes.panelsMinWidth || 0, panelsMinHeight: sizes.panelsMinHeight || 0,
    debuggerMinWidth: sizes.debuggerMinWidth || 0, debuggerMinHeight: sizes.debuggerMinHeight || 0,
    mobile, faceplateUsableWidth: sizes.faceplateUsableWidth || 0,
  });
  const faceWidth = Math.max(200, view.faceplateWidth);
  // The bar below the faceplate by the library's rule: its labels
  // ("Cassette:", "Disk:") and its width, centred under the faceplate.
  const barRef = React.useRef(null);
  const barFit = useShellBarFit(barRef, faceWidth, W);
  const panelRoom = view.panelsAlone || (view.side === "below" && view.panelsFit);
  const paperPanel = s.panels.find((p) => p.kind === "paper") || {};
  const paperOwner = paperPanel.owner || "";
  const printerEntry = cs && cs.product ? cs.product["c1600.ce158-printer-panel"] : null;
  // The paper panel with or without a plotter, the inspector beside it
  // where the view rule's debugger fits. Narrower, the paper gives way to
  // the inspector while no plotter is plugged in. The panels alone (mobile)
  // are the paper, with its hint without a plotter, and never the inspector.
  const showPaper = panelRoom && !paperWindow.own && (view.panelsAlone || view.debuggerFits || !!paperOwner);
  const showPrinter = panelRoom && !!(printerEntry && printerEntry.shown);
  const showInspector = panelRoom && !view.panelsAlone && (view.debuggerFits || !(showPaper || showPrinter));
  const anyPanel = showInspector || showPaper || showPrinter;
  // The panels alone: the paper over the whole width; the keys are too
  // small to use there, so the calculator is used turned. The bar goes
  // with the faceplate: turned, the calculator has it.
  const panelsOnly = view.panelsAlone && anyPanel;

  const romsMissing = !!s.romsMissing && !s.started;
  const failed = start === "failed";
  const faceHidden = panelsOnly && !romsMissing && !failed;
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
      <div className="calcu-face-row" style={faceHidden ? { display: "none" } : undefined}>
        {romsMissing && <ShellRomsMissing shell={s} />}
        {failed && !romsMissing && <div className="calcu-shell-roms-missing" data-calcu="start-failed" role="alert">{failure}</div>}
        {!romsMissing && !failed && <Faceplate shell={shell} model={model} map={maps[model] || null} width={faceWidth} colours={chromeColours} shiftFlash={shiftFlash} />}
      </div>
      <div className="calcu-controlbar" ref={barRef}
        style={faceHidden ? { display: "none" } : { width: barFit.width, alignSelf: "center" }}>
        <ShellControlBar shell={s} compact={!barFit.labels} slotPicker={SlotControls} mediaControls={C1600_MEDIA_CONTROLS}
          extra={{ Media: [<DiskControls key="disk" s={s} />] }} />
      </div>
      {anyPanel && s.started && (
        <div className="calcu-panels">
          <ShellPanelArea shell={s} panels={C1600_PANELS}>
            {showInspector && <Inspector shell={shell} />}
            {showPaper && <PaperDock shell={shell} owner={paperOwner} hint={paperPanel.hint} ownWindow={ownWindow} />}
            {showPrinter && <Ce158Printer shell={shell} />}
          </ShellPanelArea>
        </div>
      )}
      <ShellDialogs shell={s} savedMedia={ShellSavedMedia} />
      {dialogs.element}
      {paperWindow.portal(<PaperDock shell={shell} owner={paperOwner} hint={paperPanel.hint} ownWindow={ownWindow} />, chromeStyle)}
    </div>
  );
}

CalcU1600.version = "__CALC_VERSION__";
CalcU1600.build = "__CALC_BUILD__";   // tools/build-id.cmake
CalcU1600.buildTime = "__CALC_BUILD_TIME__";
if (typeof window !== "undefined") window.CalcU1600 = CalcU1600;
