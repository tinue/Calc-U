// ShellFaceplate -- a faceplate drawn from a picture, as Qt's FaceplateView
// and DotMatrixLcd: the art scaled to `width` (aspect kept) on a canvas, the
// LCD painted over its rectangle from the library's `display` topic
// (paintDotMatrix), each key live input holds (the topic `held-keys`) drawn
// pressed in the chrome's `key-pressed`, and so `flashKey` for a moment
// (Qt's FaceplateView::flashKey) each time `flashCount` goes up: a host tap
// of it is down and up at once, too short for the held keys. The pointer
// is useShellFaceplate's on the map's hit map; several pointers; holding the
// LCD runs at full speed. A switch of the map (one of the machine's own
// controls) is drawn with the overlay of the position `switches` has it in,
// if that is not the one the art shows; a press on it is the faceplate's own
// and sends `set-control` for its next position.
//
//   <ShellFaceplate shell model map art aspect width colours flashKey flashCount switches wheel />
//
// map: the product's faceplate map (shell::faceplateValue: {model, width,
// height, distance, display, keys: [{name, x, y, w, h}], lcd, switches:
// [{name, x, y, w, h, positions: [{position, overlay}]}]}) or null until it came; art: the
// picture's file name (calcImage), the overlays file names next to it;
// aspect: its width / height, known before the map is (layout, prerender);
// colours: the chrome's colour set in use ({name: css}; null until it came:
// the LCD is not painted then); switches: the control state's
// machineControls ([{id, form, on, position, …}]; absent: as the art shows them);
// wheel: useShellFaceplate's.
// Transparent buttons over the keys and switches, named by key or switch,
// serve assistive technology and tests; they take no pointer of their own. A
// held key with several rectangles is drawn on the one the pointer went down
// on, else on the first (shell::heldKeyIndex).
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
  // The layout's art (its Art indicators), drawn once it has loaded.
  const [artLoaded, setArtLoaded] = React.useState(0);
  const art = lcd.art ? calcImage(lcd.art, () => setArtLoaded((n) => n + 1)) : null;
  React.useEffect(() => {
    const canvas = ref.current;
    if (!canvas || !colours) return undefined;
    const ctx = sizeCanvas(canvas, rect.w, rect.h);
    const colour = (name) => colours[name] || "";
    const draw = () => paintDotMatrix(ctx, lcd, shell ? shell.frames.display : null, rect.w, rect.h, colour, art);
    draw();
    let live = true;
    calcuMonoFontLoaded(lcd.fontWeight || 400).then(() => { if (live) draw(); });
    if (!shell) return () => { live = false; };
    shell.frames.onFrame = draw;
    return () => {
      live = false;
      if (shell.frames.onFrame === draw) shell.frames.onFrame = null;
    };
  }, [shell, lcd, rect.w, rect.h, colours, art, artLoaded]);
  return (
    <canvas ref={ref} className="calcu-lcd" data-calcu="lcd"
      style={{ left: rect.x, top: rect.y, width: rect.w, height: rect.h }} aria-label="Display" role="img" />
  );
}

const CALCU_FLASH_MS = 150;

function ShellFaceplate({ shell, model, map, art, aspect, width, colours, flashKey, flashCount, switches, wheel }) {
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
  // The switches: each one's position (the art's until the control state
  // has it), and those drawn with their overlay.
  const faceSwitches = (layout && layout.switches) || [];
  const positionOf = (s) => {
    const c = (switches || []).find((m) => m.id === s.name);
    if (!c) return s.positions.find((p) => !p.overlay).position;
    return c.form === "slide" ? c.position : c.on ? "on" : "off";
  };
  // Named and with its state: an on-off switch pressed or not, a slide by its position.
  const switchState = (s) => {
    const at = positionOf(s);
    const onOff = s.positions.length === 2 && s.positions.some((p) => p.position === "on");
    return onOff ? { "aria-label": s.name, "aria-pressed": at === "on" }
      : { "aria-label": `${s.name}: ${at}`, "data-position": at };
  };
  const overlayOf = (s) => (s.positions.find((p) => p.position === positionOf(s)) || {}).overlay;
  const overlaid = faceSwitches.filter(overlayOf);
  const overlaidNames = overlaid.map(overlayOf).join(" ");
  const setSwitch = (s) => { if (shell) shell.send("set-control", { control: s.name, position: "step" }); };
  const switchRef = React.useRef(null);
  switchRef.current = { faceSwitches, setSwitch };
  // The shell's productFirst hook: a press on a switch is the faceplate's
  // own; any other notes where the pointer went down, in art pixels.
  const [press, setPress] = React.useState(null);
  const notePress = React.useCallback((x, y, secondary) => {
    const { faceSwitches: all, setSwitch: set } = switchRef.current;
    const s = all.find((r) => x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h);
    if (s) { if (!secondary) set(s); return true; }
    setPress({ x, y });
    return false;
  }, []);
  React.useEffect(() => setPress(null), [model]);
  useShellFaceplate(shell, hitMap, faceRef, { productFirst: notePress, wheel });
  const heldIndex = (name) => {
    const keys = layout ? layout.keys : [];
    const hit = press && keys.findIndex((k) => k.name === name && press.x >= k.x && press.x < k.x + k.w
      && press.y >= k.y && press.y < k.y + k.h);
    return hit !== null && hit >= 0 ? hit : keys.findIndex((k) => k.name === name);
  };

  const scaled = (r) => ({ x: r.x * scale, y: r.y * scale, w: r.w * scale, h: r.h * scale });

  // The art with its overlays, composed once per art and set of overlays:
  // a resize only scales it.
  const composed = React.useRef({ key: null, picture: null });
  React.useEffect(() => {
    const ctx = sizeCanvas(artRef.current, width, height);
    ctx.clearRect(0, 0, width, height);
    const reload = () => setLoaded((n) => n + 1);
    const img = calcImage(art, reload);
    if (img) {
      // The overlays go onto the art at its own size, so the art is scaled
      // once as a whole and an overlay's edge cannot show.
      let picture = img;
      const overlays = overlaid.map((s) => [s, calcImage(overlayOf(s), reload)]);
      if (overlays.length > 0 && overlays.every(([, o]) => o)) {
        const key = `${art} ${overlaidNames}`;
        if (composed.current.key !== key) {
          const whole = document.createElement("canvas");
          whole.width = img.naturalWidth;
          whole.height = img.naturalHeight;
          const g = whole.getContext("2d");
          g.drawImage(img, 0, 0);
          for (const [s, o] of overlays) g.drawImage(o, s.x, s.y);
          composed.current = { key, picture: whole };
        }
        picture = composed.current.picture;
      }
      ctx.imageSmoothingQuality = "high";
      ctx.drawImage(picture, 0, 0, width, height);
    }
  }, [art, width, height, loaded, overlaidNames]);   // the overlays by their names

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
      {faceSwitches.map((s) => {
        const r = scaled(s);
        // A pointer press is the productFirst hook's; this is for assistive technology.
        return (
          <button key={`switch-${s.name}`} type="button" tabIndex={-1} className="calcu-key" data-switch={s.name}
            {...switchState(s)} onClick={(e) => { if (e.detail === 0) setSwitch(s); }}
            style={{ left: r.x, top: r.y, width: r.w, height: r.h }} />
        );
      })}
    </div>
  );
}
