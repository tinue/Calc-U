// CalcU1600 -- the web client, and the one global calc.js exposes
// (docs/developer/Web-Client.md has the props). Put together from the React
// set's shell by the library's useShellClient and ShellClient: the shell's
// menu bar, the faceplate scaled to the width with the shell's pointer
// (ShellFaceplate), the
// shell's control bar with the library's disk control (ShellDiskControl,
// the CE-1600F's and the CE-140F's) and cassette control (ShellTapeControl), and the
// shell's area for panels with the paper panel, the INSPECTOR and the
// CE-158's printer panel; the shell's settings, About, notices and
// "Loading…". The session is the React set's (useShell); everything sent is a
// library command or one of the product's (`c1600.*`), nothing decided here.
// The program files' flows (Load Program…, an opened program
// file) are the library's (useProgramLoading, by the
// product's program suffixes).

// The art of each model and its width / height, known before the session
// is (layout and prerender need it): app/Families' faceplate layouts and
// art. The faceplate map of `c1600.faceplate-map` has the key and LCD
// rectangles in art pixels.
const FACE_ART = { "PC-1500": "pc1500.webp", "PC-1500A": "pc1500A.webp", "PC-1600": "pc1600.webp",
  "PC-1403H": "pc1403h.webp", "PC-1403": "pc1403.webp", "PC-1401": "pc1401.webp", "PC-1402": "pc1402.webp",
  "PC-1421": "pc1421.webp", "PC-1360": "pc1360.webp", "PC-1460": "pc1460.webp", "PC-1350": "pc1350.webp", "PC-1350J": "pc1350jp.webp",
  "PC-1261": "pc1261.webp" };
const FACE_ASPECT = { "PC-1500": 4000 / 1760, "PC-1500A": 4000 / 1760, "PC-1600": 4000 / 1777,
  "PC-1403H": 2576 / 1150, "PC-1403": 2576 / 1150, "PC-1401": 2576 / 1150, "PC-1402": 2576 / 1150,
  "PC-1421": 2576 / 1150, "PC-1360": 2592 / 1048, "PC-1460": 2592 / 1034, "PC-1350": 2592 / 1048, "PC-1350J": 2592 / 1048,
  "PC-1261": 2592 / 1368 };
// The models with the function keys F1 to F6.
const FUNCTION_KEY_MODELS = ["PC-1500", "PC-1500A", "PC-1600"];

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

// The module picker of a slot (the library's ShellSlotPicker), with its
// Name & Save button (the product's nameAndSave.slotButtons).
function SlotControls(props) {
  return <ShellSlotPicker {...props} icon={<ShellSaveIcon />} />;
}

// The paper panel is placed by the product's layout (the INSPECTOR,
// the paper, the CE-158's printer, in this order; only with room), so the
// shell's area draws none of its own.
const C1600_PANELS = { paper: () => null };

// Before `c1600.shell-product` answered: the shell's frame with nothing of
// the product's yet.
const C1600_NO_PRODUCT = { name: "Calc-U-1600", items: [], variantLabels: {}, barModelLabels: {}, moduleSlotPinOuts: [], placesWithoutControl: [] };

// The props: the shared ones of embedProps
// (width, keyboard, layout, preset, height, model, workerUrl, paperWindow).
// One layout:
// `layout` takes "auto" only (the default); embedProps ignores another value
// with an app log warning. `model` is the model's name (PC-1600); `preset` a
// path of the bundle, with or without `examples:`.
function CalcU1600(props) {
  const client = useShellClient(props, {
    name: "CalcU1600", product: "Calc-U-1600", prefix: "c1600", component: CalcU1600, noProduct: C1600_NO_PRODUCT,
    defaultModel: "PC-1500A", faceArt: FACE_ART, faceAspect: FACE_ASPECT, fallbackSize: { w: 900, h: 600 },
    // The function keys the model does not have stay the browser's.
    browserKeys: (key, model) => (FUNCTION_KEY_MODELS.includes(model) ? /^F([7-9]|1\d)$/ : /^F\d+$/).test(key),
    panelsToShow: (cs) => !!(cs && Array.isArray(cs.panels) && cs.panels.length > 0),
    copyScreen: () => copyScreen(),
  });
  const { shell, s } = client;
  const cs = client.controlState;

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

  // The library's panel row (shell::panelRow): the paper beside the
  // INSPECTOR where the debugger fits, narrower the paper while a printer
  // owns it, else the INSPECTOR; the CE-158's output while it is listed.
  // A phone upright (mobile, the faceplate too narrow to use) shows the
  // panels alone: the paper, the CE-158's output. The keys are too small
  // to use there, so the calculator is used turned; the bar goes with the
  // faceplate.
  const printerEntry = cs && cs.product ? cs.product["c1600.ce158-printer-panel"] : null;
  const moduleYaml = cs && cs.product ? cs.product["c1600.module-yaml"] : null;
  const { row, faceHidden, dock, after } =
    useShellPanelRow(client, { product: "Calc-U-1600", otherPanel: !!(printerEntry && printerEntry.shown) });
  return (
    <ShellClient client={client} faceHidden={faceHidden} savedMedia={ShellSavedMedia}
      barProps={{ slotPicker: SlotControls }} after={after}>
      {row.any && s.started && (
        <div className="calcu-panels">
          <ShellPanelArea shell={s} panels={C1600_PANELS}>
            {row.inspector && <Inspector shell={shell} moduleYaml={moduleYaml} />}
            {row.paper && dock()}
            {row.other && <Ce158Printer shell={shell} />}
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
