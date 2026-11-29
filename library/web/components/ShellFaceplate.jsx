// ShellFaceplate -- a faceplate drawn from a picture, as Qt's FaceplateView
// and DotMatrixLcd: the art scaled to `width` (aspect kept) on a canvas, the
// LCD painted over its rectangle from the library's `display` topic
// (paintDotMatrix), each key live input holds (the topic `held-keys`) drawn
// pressed in the chrome's `key-pressed`, and so `flashKey` for a moment
// (Qt's FaceplateView::flashKey) each time `flashCount` goes up: a host tap
// of it is down and up at once, too short for the held keys. The pointer
// is useShellFaceplate's on the map's hit map; several pointers; holding the
// LCD runs at full speed.
//
//   <ShellFaceplate shell model map art aspect width colours flashKey flashCount />
//
// map: the product's faceplate map (shell::faceplateValue: {model, width,
// height, distance, display, keys: [{name, x, y, w, h}], lcd}) or null until
// it came; art: the picture's file name (calcImage); aspect: its width /
// height, known before the map is (layout, prerender); colours: the chrome's
// colour set in use ({name: css}; null until it came: the LCD is not painted
// then). Transparent buttons over the keys, named by key, serve assistive
// technology and tests; they take no pointer of their own. A held key with
// several rectangles is drawn on the one the pointer went down on, else on
// the first (shell::heldKeyIndex).
//
//   calcuFaceplateHitMap(map) → the map's hit map in useShellFaceplate's form

function calcuFaceplateHitMap(map) {
  if (!map) return null;
  return {
    keys: map.keys.map((k) => [k.name, { x: k.x, y: k.y, w: k.w, h: k.h }]),
    display: map.display,
    distance: map.distance,
    width: map.width,
  };
}

function ShellFaceplateLcd({ shell, lcd, rect, colours }) {
  const ref = React.useRef(null);
  React.useEffect(() => {
    const canvas = ref.current;
    if (!canvas || !colours) return undefined;
    const ctx = sizeCanvas(canvas, rect.w, rect.h);
    const colour = (name) => colours[name] || "";
    const draw = () => paintDotMatrix(ctx, lcd, shell ? shell.frames.display : null, rect.w, rect.h, colour);
    draw();
    if (!shell) return undefined;
    shell.frames.onFrame = draw;
    return () => { if (shell.frames.onFrame === draw) shell.frames.onFrame = null; };
  }, [shell, lcd, rect.w, rect.h, colours]);
  return (
    <canvas ref={ref} className="calcu-lcd" data-calcu="lcd"
      style={{ left: rect.x, top: rect.y, width: rect.w, height: rect.h }} aria-label="Display" role="img" />
  );
}

const CALCU_FLASH_MS = 150;

function ShellFaceplate({ shell, model, map, art, aspect, width, colours, flashKey, flashCount }) {
  const [flashing, setFlashing] = React.useState(false);
  React.useEffect(() => {
    if (!flashCount) return undefined;
    setFlashing(true);
    const t = setTimeout(() => setFlashing(false), CALCU_FLASH_MS);
    return () => clearTimeout(t);
  }, [flashCount]);
  const height = width / aspect;
  const layout = map && map.model === model ? map : null;
  const scale = layout ? width / layout.width : 0;
  const artRef = React.useRef(null);
  const faceRef = React.useRef(null);
  const [loaded, setLoaded] = React.useState(0);
  const held = useTopic(shell, "held-keys");
  const heldLive = (held && held.live) || [];
  const live = flashing && flashKey && !heldLive.includes(flashKey) ? [...heldLive, flashKey] : heldLive;
  const hitMap = React.useMemo(() => calcuFaceplateHitMap(layout), [layout]);
  // The shell's productFirst hook notes where the pointer went down, in art
  // pixels, and never takes the press.
  const [press, setPress] = React.useState(null);
  const notePress = React.useCallback((x, y) => { setPress({ x, y }); return false; }, []);
  React.useEffect(() => setPress(null), [model]);
  useShellFaceplate(shell, hitMap, faceRef, { productFirst: notePress });
  const heldIndex = (name) => {
    const keys = layout ? layout.keys : [];
    const hit = press && keys.findIndex((k) => k.name === name && press.x >= k.x && press.x < k.x + k.w
      && press.y >= k.y && press.y < k.y + k.h);
    return hit !== null && hit >= 0 ? hit : keys.findIndex((k) => k.name === name);
  };

  const scaled = (r) => ({ x: r.x * scale, y: r.y * scale, w: r.w * scale, h: r.h * scale });

  React.useEffect(() => {
    const ctx = sizeCanvas(artRef.current, width, height);
    ctx.clearRect(0, 0, width, height);
    const img = calcImage(art, () => setLoaded((n) => n + 1));
    if (img) {
      ctx.imageSmoothingQuality = "high";
      ctx.drawImage(img, 0, 0, width, height);
    }
  }, [art, width, height, loaded]);

  return (
    <div className="calcu-face calcu-shell-face" data-calcu="faceplate" data-model={model} ref={faceRef}
      style={{ width, height }} onContextMenu={(e) => e.preventDefault()}>
      <canvas ref={artRef} className="calcu-face-art" style={{ width, height }} aria-hidden="true" />
      {layout && <ShellFaceplateLcd shell={shell} lcd={layout.lcd} rect={scaled(layout.display)} colours={colours} />}
      {layout && layout.keys.map((k, i) => {
        const r = scaled(k);
        return (
          <button key={`${k.name}-${i}`} type="button" tabIndex={-1} className="calcu-key" data-key={k.name}
            aria-label={k.name} aria-pressed={live.includes(k.name) && heldIndex(k.name) === i}
            style={{ left: r.x, top: r.y, width: r.w, height: r.h }} />
        );
      })}
    </div>
  );
}
