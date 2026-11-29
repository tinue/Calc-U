// CalcU1600 -- the web client, and the one global calc.js exposes
// (docs/developer/Web-Client.md has the props). Put together from the React
// set's shell by the library's useShellClient and ShellClient: the shell's
// menu bar, the faceplate scaled to the width with the shell's pointer
// (ShellFaceplate), the
// shell's control bar with the product's disk controls (product entry
// `c1600.disk-controls`) and the cassette controls, and the
// shell's area for panels with the paper panel, the INSPECTOR and the
// CE-158's printer panel; the shell's settings, About, notices and
// "Loading…". The session is the React set's (useShell); everything sent is a
// library command or one of the product's (`c1600.*`), nothing decided here.
// The page owns the dialog-led flows of the program files (Load BASIC
// Program…, Load Machine Code…).

// The art of each model and its width / height, known before the session
// is (layout and prerender need it): app/KeyLayout's imageWidth /
// imageHeight. The faceplate map of `c1600.faceplate-map` has app/KeyLayout's
// key and LCD rectangles in art pixels, 24 px around a key, app/LcdLayout's LCD.
const FACE_ART = { "PC-1500": "pc1500.png", "PC-1500A": "pc1500A.png", "PC-1600": "pc1600.png" };
const FACE_ASPECT = { "PC-1500": 4000 / 1760, "PC-1500A": 4000 / 1760, "PC-1600": 4000 / 1777 };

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
  const programFlow = React.useRef(false);    // a program flow runs (one at a time)
  const dialogs = useDialogs();
  // A program file the session opened comes back as the stream
  // c1600.program-opened. Copy Screen and the program items are defined
  // below.
  const client = useShellClient(props, {
    name: "CalcU1600", product: "Calc-U-1600", prefix: "c1600", component: CalcU1600, noProduct: C1600_NO_PRODUCT,
    defaultModel: "PC-1500A", faceArt: FACE_ART, faceAspect: FACE_ASPECT, fallbackSize: { w: 900, h: 600 },
    // Function keys past F6 and the like stay the browser's.
    browserKeys: /^F([7-9]|1\d)$/,
    modalOpen: dialogs.open,
    copyScreen: () => copyScreen(),
    acts: { "load-basic-program": () => pickProgram("basic"), "load-machine-code": () => pickProgram("code") },
  });
  const { embedded, shell, s, send, sendChecked, notify: tell, chromeStyle, view } = client;
  const cs = client.controlState;
  const programs = useStream(shell, "c1600.program-opened");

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

  // The paper's own window: never in the row then.
  const paperWindow = useCalcuPaperWindow(shell, { paperWindow: embedded.paperWindow, product: "Calc-U-1600", notify: tell });
  const ownWindow = paperWindow.ownWindow;

  // The library's view rule: the panels' row below the faceplate where the
  // room below takes it, else the calculator alone (a phone in landscape);
  // a phone upright (mobile, the faceplate too narrow to use) the panels
  // alone.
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
  const faceHidden = panelsOnly && !client.romsMissing && !client.failed;
  return (
    <ShellClient client={client} faceHidden={faceHidden} savedMedia={ShellSavedMedia}
      barProps={{ slotPicker: SlotControls, mediaControls: C1600_MEDIA_CONTROLS, extra: { Media: [<DiskControls key="disk" s={s} />] } }}
      after={<React.Fragment>
        {dialogs.element}
        {paperWindow.portal(<PaperDock shell={shell} owner={paperOwner} hint={paperPanel.hint} ownWindow={ownWindow} />, chromeStyle)}
      </React.Fragment>}>
      {anyPanel && s.started && (
        <div className="calcu-panels">
          <ShellPanelArea shell={s} panels={C1600_PANELS}>
            {showInspector && <Inspector shell={shell} />}
            {showPaper && <PaperDock shell={shell} owner={paperOwner} hint={paperPanel.hint} ownWindow={ownWindow} />}
            {showPrinter && <Ce158Printer shell={shell} />}
          </ShellPanelArea>
        </div>
      )}
    </ShellClient>
  );
}

CalcU1600.version = "__CALC_VERSION__";
CalcU1600.build = "__CALC_BUILD__";   // tools/build-id.cmake
CalcU1600.buildTime = "__CALC_BUILD_TIME__";
if (typeof window !== "undefined") window.CalcU1600 = CalcU1600;
