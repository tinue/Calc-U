// The calculator face: the library's ShellFaceplate with the model's art and
// the faceplate map of `c1600.faceplate-map` (app/KeyLayout's key and LCD
// rectangles in art pixels, 24 px around a key, app/LcdLayout's LCD).

const FACE_ART = { "PC-1500": "pc1500.png", "PC-1500A": "pc1500A.png", "PC-1600": "pc1600.png" };
// Width / height of each artwork, known before the session is (layout and
// prerender need it): app/KeyLayout's imageWidth / imageHeight.
const FACE_ASPECT = { "PC-1500": 4000 / 1760, "PC-1500A": 4000 / 1760, "PC-1600": 4000 / 1777 };

function Faceplate({ shell, model, map, width, colours, shiftFlash }) {
  // A host SHIFT tap is down and up at once, too short for the held keys:
  // `shiftFlash` counts the taps, each drawn pressed for a moment.
  const [flashing, setFlashing] = React.useState(false);
  React.useEffect(() => {
    if (!shiftFlash) return undefined;
    setFlashing(true);
    const t = setTimeout(() => setFlashing(false), 150);
    return () => clearTimeout(t);
  }, [shiftFlash]);
  return (
    <ShellFaceplate shell={shell} model={model} map={map} width={width} colours={colours}
      art={FACE_ART[model] || FACE_ART["PC-1500A"]} aspect={FACE_ASPECT[model] || FACE_ASPECT["PC-1500A"]}
      flashed={flashing ? ["shift"] : null} />
  );
}
