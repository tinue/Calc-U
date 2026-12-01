// CalcU1403 -- the web client, and the one global calc.js exposes. Put
// together from the React set's shell by the library's useShellClient and
// ShellClient: the shell's menu bar (desktop), the faceplate scaled to the
// window with the shell's pointer (ShellFaceplate: the running model's art,
// its LCD painted by paintDotMatrix), the shell's control bar below it (the
// CE-140F's drives X: and Y: the library's disk control), the shell's
// settings, About, Saved Media, notices and "Loading…". Everything sent is a
// library command, nothing decided here.
//
// Below them, the library's panel row (shell::panelRow): the INSPECTOR
// (empty for now) and the library's paper panel for the CE-126P, at 2:1, in
// the library's frame (ShellPanel, ShellPaperDock); the paper may have its
// own window (useCalcuPaperWindow). An upright phone shows the paper alone.

// The art of each model with a faceplate and its width / height, known
// before the session is (layout and prerender need it): app/Faceplate1403Layout's
// image size.
const FACE_ART = { "PC-1403H": "pc1403h.png", "PC-1403": "pc1403.png" };
const FACE_ASPECT = { "PC-1403H": 2576 / 1150, "PC-1403": 2576 / 1150 };

// Before `c1403.shell-product` answered: the shell's frame with nothing of
// the product's yet.
const C1403_NO_PRODUCT = { name: "Calc-U-1403", items: [], variantLabels: {}, barModelLabels: {}, moduleSlotPinOuts: [], placesWithoutControl: [], placesOnPaper: [] };

const C1403_MEDIA_CONTROLS = { "floppy-disk": (p) => <ShellDiskControl {...p} icon={<ShellSaveIcon />} /> };

// The panels are the product's: the shell's area draws none of its own.
const C1403_PANELS = { paper: () => null };

// The INSPECTOR in the library's frame: the header, the output, the
// button bar; no view yet.
function C1403Inspector() {
  return (
    <ShellPanel title="INSPECTOR" className="calcu-inspector" panel="inspector">
      <pre className="calcu-panel-output calcu-inspector-output" />
    </ShellPanel>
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
  // The library's panel row (shell::panelRow): the paper beside the
  // INSPECTOR where the debugger fits, narrower the paper while the CE-126P
  // owns it, else the INSPECTOR; the panels alone (an upright phone) the
  // paper only.
  const paperPanel = s.panels.find((p) => p.kind === "paper") || {};
  const row = calcuShellPanelRow(view, { paperOwned: !!paperPanel.owner, paperOwnWindow: paperWindow.own });
  const faceHidden = view.panelsAlone && row.any && !client.romsMissing && !client.failed;
  const dock = () => <ShellPaperDock shell={shell} paper={paperPanel} onChoose={s.choose} ownWindow={ownWindow} />;
  return (
    <ShellClient client={client} faceHidden={faceHidden} savedMedia={ShellSavedMedia}
      barProps={{ mediaControls: C1403_MEDIA_CONTROLS }}
      after={paperWindow.portal(dock(), chromeStyle)}>
      {row.any && s.started && (
        <div className="calcu-panels">
          <ShellPanelArea shell={s} panels={C1403_PANELS}>
            {row.inspector && <C1403Inspector />}
            {row.paper && dock()}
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
