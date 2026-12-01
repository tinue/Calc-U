// CalcU1403 -- the web client, and the one global calc.js exposes. Put
// together from the React set's shell by the library's useShellClient and
// ShellClient: the shell's menu bar (desktop), the faceplate scaled to the
// window with the shell's pointer (ShellFaceplate: the running model's art,
// its LCD painted by paintDotMatrix), the shell's control bar below it (the
// CE-140F's drives X: and Y: the library's disk control), the shell's
// settings, About, Saved Media, notices and "Loading…". Everything sent is a
// library command, nothing decided here.
//
// The product has no panel: the faceplate and its bar fill the window by
// the library's view rule, in every orientation.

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
    // The panels are the ones the control state lists; with none to show,
    // the view rule keeps the faceplate in every window.
    panelsToShow: (cs) => !!(cs && Array.isArray(cs.panels) && cs.panels.length > 0),
  });
  return <ShellClient client={client} savedMedia={ShellSavedMedia} barProps={{ mediaControls: C1403_MEDIA_CONTROLS }} />;
}

CalcU1403.version = "__CALC_VERSION__";
CalcU1403.build = "__CALC_BUILD__";   // tools/build-id.cmake
CalcU1403.buildTime = "__CALC_BUILD_TIME__";
if (typeof window !== "undefined") window.CalcU1403 = CalcU1403;
