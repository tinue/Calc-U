// CalcU1403 -- the web client, and the one global calc.js exposes. Put
// together from the React set's shell by the library's useShellClient and
// ShellClient: the shell's menu bar (desktop), the faceplate scaled to the
// window with the shell's pointer (ShellFaceplate: the running model's art,
// its LCD painted by paintDotMatrix), the shell's control bar below it (the
// CE-140F's drives X: and Y: the library's disk control), the shell's
// settings, About, Saved Media, notices and "Loading…". Everything sent is a
// library command, nothing decided here.
//
// Below them, where the view rule gives the panels room, the INSPECTOR
// (empty for now) and the library's paper panel for the CE-126P, at 2:1, in
// the frame of Calc-U-1600's; the paper may have its own window
// (useCalcuPaperWindow). An upright phone shows the paper alone.

// The art of each model with a faceplate and its width / height, known
// before the session is (layout and prerender need it): app/Faceplate1403Layout's
// image size.
const FACE_ART = { "PC-1403H": "pc1403h.png", "PC-1403": "pc1403.png" };
const FACE_ASPECT = { "PC-1403H": 2576 / 1150, "PC-1403": 2576 / 1150 };

// Before `c1403.shell-product` answered: the shell's frame with nothing of
// the product's yet.
const C1403_NO_PRODUCT = { name: "Calc-U-1403", items: [], variantLabels: {}, barModelLabels: {}, moduleSlotPinOuts: [], placesWithoutControl: [], placesOnPaper: [] };

// Name & Save's glyph: a disk, in the text's colour.
function C1403SaveIcon() {
  return (
    <svg className="calcu-save-icon" viewBox="0 0 16 16" aria-hidden="true">
      <path fill="currentColor" d="M2.5 1.5h9l2.5 2.5v9.5a1 1 0 0 1-1 1h-10.5a1 1 0 0 1-1-1v-11a1 1 0 0 1 1-1zM4 2.5v3.5h7v-3.5zM3.5 8.5v6h9v-6z" />
    </svg>
  );
}

const C1403_MEDIA_CONTROLS = { "floppy-disk": (p) => <ShellDiskControl {...p} icon={<C1403SaveIcon />} /> };

// The panels are the product's: the shell's area draws none of its own.
const C1403_PANELS = { paper: () => null };

// The INSPECTOR: the header, the output, the button bar; no view yet.
function C1403Inspector() {
  return (
    <section className="calcu-panel calcu-inspector" data-panel="inspector">
      <header className="calcu-panel-header">INSPECTOR</header>
      <div className="calcu-panel-body"><pre className="calcu-inspector-output" /></div>
      <div className="calcu-panel-buttons" />
    </section>
  );
}

// The library's paper panel in the product's chrome, named after the
// printer the control state's panel entry names; its controls (FEED) the
// panel takes from the control state.
// `paper`: the shell's paper panel ({owner, ownerPlace, hint, places}): the
// CE-126P's place control on its header; `onChoose`: the shell's choose.
function C1403PaperDock({ shell, paper, onChoose, ownWindow }) {
  const owner = paper.owner;
  const papers = useCalcuPaper(shell);
  const entry = owner ? papers.papers.find((p) => p.printer === owner) : null;
  const empty = !entry || papers.paper(entry.owner).empty;
  return (
    <section className="calcu-panel calcu-paper" data-panel="paper" data-owner={owner || ""}
      data-empty={empty ? "true" : "false"}>
      <CalcuPaperPanel shell={shell} owner={owner || null} ownerPlace={paper.ownerPlace || null}
        connected={!!paper.ownerConnected} hint={paper.hint}
        places={paper.places || []} onChoose={onChoose} ownWindow={ownWindow} />
    </section>
  );
}

// The props: the shared ones of embedProps
// (width, keyboard, layout, preset, height, model, workerUrl). One layout:
// `layout` takes "auto" only (the default). `model` is the model's name
// (PC-1403H, PC-1403); `preset` a path of the bundle, with or without `examples:`.
function CalcU1403(props) {
  const client = useShellClient(props, {
    name: "CalcU1403", product: "Calc-U-1403", prefix: "c1403", component: CalcU1403, noProduct: C1403_NO_PRODUCT,
    defaultModel: "PC-1403H", faceArt: FACE_ART, faceAspect: FACE_ASPECT, fallbackSize: { w: 900, h: 500 },
    // Function keys stay the browser's.
    browserKeys: /^F\d+$/,
    // The panels are the ones the control state lists (the paper); with
    // none to show, the view rule keeps the faceplate in every window.
    panelsToShow: (cs) => !!(cs && Array.isArray(cs.panels) && cs.panels.length > 0),
  });
  const { embedded, shell, s, notify: tell, chromeStyle, view } = client;
  const paperWindow = useCalcuPaperWindow(shell, { paperWindow: embedded.paperWindow, product: "Calc-U-1403", notify: tell });
  const ownWindow = paperWindow.ownWindow;
  // The library's view rule: the panels' row below the faceplate where the
  // room below takes it; the panels alone (an upright phone) the paper only.
  const panelRoom = view.panelsAlone || (view.side === "below" && view.panelsFit);
  const paperPanel = s.panels.find((p) => p.kind === "paper") || {};
  const showPaper = panelRoom && !paperWindow.own;
  const showInspector = panelRoom && !view.panelsAlone;
  const anyPanel = showPaper || showInspector;
  const faceHidden = view.panelsAlone && anyPanel && !client.romsMissing && !client.failed;
  const dock = () => (
    <C1403PaperDock shell={shell} paper={paperPanel} onChoose={s.choose} ownWindow={ownWindow} />
  );
  return (
    <ShellClient client={client} faceHidden={faceHidden} savedMedia={ShellSavedMedia}
      barProps={{ mediaControls: C1403_MEDIA_CONTROLS }}
      after={paperWindow.portal(dock(), chromeStyle)}>
      {anyPanel && s.started && (
        <div className="calcu-panels">
          <ShellPanelArea shell={s} panels={C1403_PANELS}>
            {showInspector && <C1403Inspector />}
            {showPaper && dock()}
          </ShellPanelArea>
        </div>
      )}
    </ShellClient>
  );
}

CalcU1403.version = "__CALC_VERSION__";
CalcU1403.build = "__CALC_BUILD__";   // tools/build-id.cmake
CalcU1403.buildTime = "__CALC_BUILD_TIME__";
if (typeof window !== "undefined") window.CalcU1403 = CalcU1403;
