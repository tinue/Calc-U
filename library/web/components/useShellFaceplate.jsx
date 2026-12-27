// useShellFaceplate -- the pointer on a product's faceplate element:
// pointerdown, move, up and
// cancel through calcuShellPointer, with pointer capture, sending
// screen-key-down/up {key, pointer} and speed {full}; the right button (on a
// Mac also Control and a click) sends screen-key-shifted {key}. The
// hit map is the product's, in its own units; `scale` gives the logical
// pixels per unit as shown now (default: the element's width over the hit
// map's `width`). The product draws pressed keys from live input; the shell draws none.
//
//   useShellFaceplate(shell, hitMap, faceplateRef, scale?)
//   useShellFaceplate(shell, hitMap, faceplateRef, {scale, origin, productFirst, wheel})
//
// shell: the Web shell (src/shell.js createShell); hitMap: {keys: [[key, {x, y, w, h}]],
// display, distance, width}. `origin` (a
// point {x, y} or a function giving it) is the hit map's (0, 0) in the
// element, in logical pixels; `productFirst(x, y)` gets a press in hit-map
// units first, and a press it takes (true) is not the faceplate's: its
// moves and release pass by as well; its third argument is true for the right
// button, which the product only says it takes. `wheel`: the wheel over the
// display sends wheel {steps}; leave it out where the wheel is to scroll the
// page around the calculator. A number or a function as the fourth
// argument is `scale` itself, as shorthand for `{ scale }`.

function useShellFaceplate(shell, hitMap, ref, options) {
  const opts = options !== null && typeof options === "object" ? options : { scale: options };
  const tracker = React.useRef(null);
  const scaleRef = React.useRef(opts.scale);
  scaleRef.current = opts.scale;
  const originRef = React.useRef(opts.origin);
  originRef.current = opts.origin;
  const firstRef = React.useRef(opts.productFirst);
  firstRef.current = opts.productFirst;
  const wheelOn = !!opts.wheel;
  React.useEffect(() => {
    const el = ref.current;
    if (!el || !shell || !hitMap) return undefined;
    const currentScale = () => {
      if (typeof scaleRef.current === "function") return scaleRef.current();
      if (typeof scaleRef.current === "number") return scaleRef.current;
      return hitMap.width ? el.clientWidth / hitMap.width : 1;
    };
    const t = calcuShellPointer(hitMap, currentScale);
    tracker.current = t;
    const send = (out) => { for (const c of out) shell.send(c.name, c.args); };
    const origin = () => {
      const o = typeof originRef.current === "function" ? originRef.current() : originRef.current;
      return o || { x: 0, y: 0 };
    };
    const at = (e) => {
      const r = el.getBoundingClientRect();
      const o = origin();
      return [e.clientX - r.left - o.x, e.clientY - r.top - o.y];
    };
    const passing = new Set();   // pointers whose press the product took
    const down = (e) => {
      const secondary = e.button === 2 || (e.button === 0 && e.ctrlKey && CALCU_HOST_IS_MAC);
      if (e.button !== undefined && e.button !== 0 && !secondary) return;
      const [x, y] = at(e);
      const sc = currentScale();
      if (secondary) {
        if (!(firstRef.current && firstRef.current(x / sc, y / sc, true))) send(t.secondary(x, y));
        return;
      }
      if (firstRef.current && firstRef.current(x / sc, y / sc)) { passing.add(e.pointerId); return; }
      try { el.setPointerCapture(e.pointerId); } catch (_) { /* synthetic events */ }
      send(t.down(e.pointerId, x, y));
      e.preventDefault();
    };
    const move = (e) => { if (!passing.has(e.pointerId)) send(t.move(e.pointerId, ...at(e))); };
    const up = (e) => {
      if (passing.delete(e.pointerId)) return;
      send(t.up(e.pointerId));
    };
    let lastWheel = -Infinity;
    const wheel = (e) => {
      if (e.ctrlKey || e.shiftKey || e.altKey || e.metaKey) return;   // a pinch comes with Control
      const [x, y] = at(e);
      const sc = currentScale();
      if (!calcuShellOnDisplay(hitMap, sc, x, y)) return;
      e.preventDefault();
      send(t.wheel(x, y, calcuShellWheelNotches(e, e.timeStamp - lastWheel)));
      lastWheel = e.timeStamp;
    };
    const blur = () => send(t.releaseAll());
    el.addEventListener("pointerdown", down);
    el.addEventListener("pointermove", move);
    el.addEventListener("pointerup", up);
    el.addEventListener("pointercancel", up);
    if (wheelOn) el.addEventListener("wheel", wheel, { passive: false });
    window.addEventListener("blur", blur);
    return () => {
      send(t.releaseAll());
      el.removeEventListener("pointerdown", down);
      el.removeEventListener("pointermove", move);
      el.removeEventListener("pointerup", up);
      el.removeEventListener("pointercancel", up);
      el.removeEventListener("wheel", wheel);
      window.removeEventListener("blur", blur);
    };
  }, [shell, hitMap, ref, wheelOn]);
  return tracker;
}
