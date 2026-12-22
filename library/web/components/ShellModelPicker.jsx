// ShellModelPicker -- the model picker of a product with model groups
// (the bar model's `twoLevels`): a button that shows the running model, as
// wide as the longest name, and a list with one entry per group. A click on
// an entry starts the group's default model. Its second level, all models of
// the group, opens beside it once the pointer has rested on the entry for half
// a second, at once by the "›", or by the right arrow key. Without hover (a
// touch screen) it is a second page of the same list with a way back.
// Names: bar-model, bar-model-menu, bar-<id> an entry, bar-<id>-more its "›",
// bar-<id>-menu its second level, bar-model-back.
//
//   <ShellModelPicker shell={s} control={c} />

const SHELL_MODEL_REST_MS = 500;    // the pointer's rest before a second level opens
const SHELL_MODEL_CROSS_MS = 300;   // an open one stays this long while the pointer crosses other entries

function ShellModelPicker({ shell, control }) {
  const s = shell, choices = control.choices;
  const [open, setOpen] = React.useState(false);
  const [touch, setTouch] = React.useState(false);
  const [sub, setSub] = React.useState(null);     // the entry whose second level is open
  const [lit, setLit] = React.useState(null);     // the entry under the pointer or the keys
  const [place, setPlace] = React.useState(null);
  const [beside, setBeside] = React.useState(null);
  const ref = React.useRef(null), list = React.useRef(null), second = React.useRef(null);
  const timer = React.useRef(0), lastX = React.useRef(0);
  const names = choices.flatMap((c) => (c.children.length ? c.children : [c]).map((m) => m.label));
  const opened = choices.find((c) => c.id === sub);

  const stop = () => { clearTimeout(timer.current); timer.current = 0; };
  const close = () => { stop(); setOpen(false); setSub(null); setLit(null); };
  const openSub = (c) => { stop(); setSub(c.id); };
  const start = (item) => {
    if (item.enabled === false) return;
    close();
    if (item.command) s.choose(item);   // the running model has none
  };
  const chooseEntry = (c) => {   // an entry whose default cannot start still opens its second level
    if (c.children.length && c.enabled === false) openSub(c);
    else start(c);
  };

  React.useEffect(() => stop, []);
  React.useEffect(() => {
    if (!open) return undefined;
    const away = (e) => { if (ref.current && !ref.current.contains(e.target)) close(); };
    document.addEventListener("pointerdown", away);
    return () => document.removeEventListener("pointerdown", away);
  }, [open]);

  // While the list is open the keys are its own, none reaches the machine.
  const onKey = React.useRef(null);
  onKey.current = (e) => {
    if (e.metaKey || e.ctrlKey) return;
    e.preventDefault();
    e.stopPropagation();
    const inSub = opened && opened.children.some((m) => m.id === lit);
    const row = inSub ? opened.children : choices;
    const at = row.findIndex((c) => c.id === lit);
    const item = row[at];
    if (e.key === "Escape") close();
    else if (e.key === "ArrowDown" || e.key === "ArrowUp") {
      stop();
      if (!inSub) setSub(null);
      const step = e.key === "ArrowDown" ? 1 : -1;
      const next = at < 0 ? (step > 0 ? 0 : row.length - 1) : (at + step + row.length) % row.length;
      setLit(row[next].id);
    } else if (e.key === "ArrowRight" && item && !inSub && item.children.length) { openSub(item); setLit(item.children[0].id); }
    else if (e.key === "ArrowLeft" && opened) { stop(); setSub(null); setLit(opened.id); }
    else if (e.key === "Enter" && item) { if (inSub) start(item); else chooseEntry(item); }
  };
  React.useEffect(() => {
    if (!open) return undefined;
    const down = (e) => onKey.current(e);
    window.addEventListener("keydown", down, true);
    return () => window.removeEventListener("keydown", down, true);
  }, [open]);

  // Below the button, or above it where the window ends; as high as the room.
  React.useLayoutEffect(() => {
    if (!open || !ref.current || !list.current) { setPlace(null); return; }
    const b = ref.current.getBoundingClientRect(), p = list.current.getBoundingClientRect();
    const roomBelow = window.innerHeight - b.bottom - 4, roomAbove = b.top - 4;
    const below = p.height <= roomBelow || roomBelow >= roomAbove;
    const width = Math.max(p.width, b.width);
    const left = Math.max(4, Math.min(b.left, window.innerWidth - width - 4));
    setPlace(below ? { left, width, top: b.bottom, maxHeight: roomBelow }
      : { left, width, bottom: window.innerHeight - b.top, maxHeight: roomAbove });
  }, [open]);
  // The second level beside its entry: right, or left where the window ends.
  React.useLayoutEffect(() => {
    if (!open || touch || !sub || !second.current || !list.current) { setBeside(null); return; }
    const entry = list.current.querySelector(".calcu-shell-sub-open");
    if (!entry) return;
    const e = entry.getBoundingClientRect(), l = list.current.getBoundingClientRect(), p = second.current.getBoundingClientRect();
    const left = l.right + p.width <= window.innerWidth - 4 ? l.right - 1 : Math.max(4, l.left - p.width + 1);
    setBeside({ left, top: Math.max(4, Math.min(e.top - 5, window.innerHeight - p.height - 4)) });
  }, [open, touch, sub, place]);

  // The pointer rests on `c`: its second level opens; another one that is open closes
  // first, later as long as the pointer moves on towards it.
  const rest = (c) => {
    stop();
    if (sub === c.id) return;
    const wait = c.children.length ? () => { timer.current = setTimeout(() => openSub(c), SHELL_MODEL_REST_MS); } : () => {};
    if (sub) timer.current = setTimeout(() => { setSub(null); wait(); }, SHELL_MODEL_CROSS_MS);
    else wait();
  };
  const entry = (c, inSub) => {
    const more = !inSub && c.children.length > 0;
    const disabled = c.enabled === false;
    const isOpen = more && sub === c.id && !touch;
    return (
      <li key={c.id} role="menuitem" data-calcu={`bar-${c.id}`}
        className={"calcu-shell-item" + (isOpen ? " calcu-shell-sub-open" : "") + (!touch && (lit === c.id && (!disabled || more) || isOpen) ? " calcu-model-lit" : "")}
        aria-disabled={disabled ? "true" : undefined} aria-checked={String(!!c.checked)}
        aria-haspopup={more ? "true" : undefined} aria-expanded={more ? sub === c.id : undefined}
        title={disabled && c.reason ? c.reason : undefined}
        onPointerEnter={touch ? undefined : (e) => { lastX.current = e.clientX; setLit(c.id); if (inSub) stop(); else rest(c); }}
        onPointerMove={touch || inSub ? undefined : (e) => {
          if (sub && sub !== c.id && e.clientX > lastX.current) rest(c);
          lastX.current = e.clientX;
        }}
        onPointerLeave={touch || inSub || sub ? undefined : stop}
        onClick={() => (inSub ? start(c) : chooseEntry(c))}>
        <div className="calcu-shell-row">
          <span className="calcu-shell-check">{c.checked ? "✓" : ""}</span>
          <span className={"calcu-shell-label" + (disabled ? " calcu-shell-disabled" : "")}>{c.label}</span>
          <span className="calcu-model-more" data-calcu={more ? `bar-${c.id}-more` : undefined} aria-label={more ? `All models with ${c.label}` : undefined}
            onPointerEnter={more && !touch ? () => { if (!sub) openSub(c); } : undefined}
            onClick={more ? (e) => { e.stopPropagation(); openSub(c); } : undefined}>
            {more ? "›" : ""}
          </span>
        </div>
      </li>
    );
  };
  const listClass = "calcu-shell-menu-items calcu-model-list" + (touch ? " calcu-model-touch" : "");
  return (
    <span className="calcu-shell-more" ref={ref}>
      <button type="button" className="calcu-shell-picker calcu-model-button" data-calcu="bar-model" aria-haspopup="true"
        aria-expanded={open} title="Model"
        onClick={() => {
          if (open) { close(); return; }
          setTouch(!window.matchMedia("(hover: hover)").matches);
          setOpen(true);
        }}>
        <span>{control.shown}</span>
        {names.map((n) => <span key={n} className="calcu-model-width" data-name={n} aria-hidden="true" />)}
      </button>
      {open && (
        <ul className={listClass} role="menu" data-calcu="bar-model-menu" ref={list} style={place || { visibility: "hidden" }}>
          {touch && opened ? (
            <React.Fragment>
              <li className="calcu-shell-item calcu-model-back" role="menuitem" data-calcu="bar-model-back" aria-label="Back to all models"
                onClick={() => setSub(null)}>
                <div className="calcu-shell-row"><span className="calcu-shell-check">‹</span><span className="calcu-shell-label">Models</span></div>
              </li>
              {opened.children.map((m) => entry(m, true))}
            </React.Fragment>
          ) : choices.map((c) => entry(c, false))}
        </ul>
      )}
      {open && !touch && opened && (
        <ul className={listClass} role="menu" data-calcu={`bar-${opened.id}-menu`} ref={second} style={beside || { visibility: "hidden" }}>
          {opened.children.map((m) => entry(m, true))}
        </ul>
      )}
    </span>
  );
}
