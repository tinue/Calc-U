// CalcuPaperPanel -- the paper panel of the React component set. It draws
// any paper from its marks and names no printer; the shell places it in its
// area for panels.
//
//   <CalcuPaperPanel shell={shell} owner={peripheralId | null} ownerPlace={place | null} connected={bool}
//                    hint={text} controls={[{id, form: "key" | "switch", on, label?, shortLabel?}]?}
//                    send={fn?} places={[bar control]} onChoose={fn}
//                    ownWindow={{own, toggle}?} />
//
// owner, ownerPlace: the printer plugged in and its place, from the control
// state's panel, or the one plugged in last with connected false (its paper
// stays, its name is dimmed: paper-owner-off); hint: what shows where the paper would start while there is
// none (the panel model's); controls: that printer's controls, by default the
// control state's of the owner on its place; places: the shell's place controls on the paper
// (the panel model's), first in the header, onChoose(item) carrying out
// their choice (the shell's choose); send(command, args) defaults to
// shell.send; ownWindow: the paper's own window where the page offers it
// (useCalcuPaperWindow), its button at the header's right edge ("Open in
// Own Window", in it "Back to Main Window"). The header holds the places
// left, the owner's name centred and the view control right, left of that
// button; below the paper one row that never wraps: the
// owner's controls left, labelled as the control state labels them (the
// short labels where the row is compact: calcuShellPaperRowCompact on the
// panel's width and the chrome's --calcu-paper-row-compact-width), a switch
// with the dot of its position; Copy and Cut right as icons. Copy and Cut
// arm the clipboard inside the click (armClipboard, hostServices.js) and
// send `paper.copy` / `paper.cut {copy: true}`.
// Elements carry data-calcu names for the tests: paper-panel, paper-owner,
// paper-view, paper-window, paper-copy, paper-cut, paper-toast, paper-text,
// paper-control-<id>, paper-scroll, paper-canvas.

const CALCU_PAPER_FOLLOW = 64;      // points from the end within which the view follows
const CALCU_PAPER_BLANK = 8;        // blank above and below the paper
const CALCU_PAPER_TOAST_MS = 1800;  // how long a Copy's outcome shows

function useCalcuPaper(shell) {
  const store = calcuPaperStore(shell);
  const none = React.useRef({ papers: [], paper: () => calcuEmptyPaper(), copy: null, version: 0 }).current;
  return React.useSyncExternalStore(
    store ? store.subscribe : () => () => {},
    store ? store.getState : () => none,
    () => none);
}

// Copy (two sheets) and Cut (scissors), drawn in the button's text colour;
// the own window: a window with an arrow out of it ("out") or back in ("in").
function CalcuPaperIcon({ kind }) {
  if (kind === "out" || kind === "in") {
    const tip = kind === "in" ? [7.5, 8.5] : [14, 2], tail = kind === "in" ? [14, 2] : [7.5, 8.5];
    const d = kind === "in" ? 4 : -4;
    return (
      <svg className="calcu-paper-icon" viewBox="0 0 16 16" width="16" height="16" aria-hidden="true" focusable="false"
        fill="none" stroke="currentColor" strokeWidth="1.4" strokeLinecap="round" strokeLinejoin="round">
        <path d="M7.5 2.5H2.5V13.5H13.5V8.5" />
        <path d={`M${tail[0]} ${tail[1]}L${tip[0]} ${tip[1]}M${tip[0]} ${tip[1] - d}L${tip[0]} ${tip[1]}L${tip[0] + d} ${tip[1]}`} />
      </svg>
    );
  }
  return (
    <svg className="calcu-paper-icon" viewBox="0 0 16 16" width="16" height="16" aria-hidden="true" focusable="false"
      fill="none" stroke="currentColor" strokeWidth="1.4" strokeLinecap="round" strokeLinejoin="round">
      {kind === "copy" ? (
        <>
          <rect x="5.5" y="1.5" width="8" height="10" rx="1.5" />
          <path d="M5.5 4.5H2.5V14.5H10.5V11.5" />
        </>
      ) : (
        <>
          <circle cx="4" cy="12" r="2" />
          <circle cx="12" cy="12" r="2" />
          <path d="M5.4 10.6L11.5 1.5M10.6 10.6L4.5 1.5" />
        </>
      )}
    </svg>
  );
}

function CalcuPaperControl({ control, compact, onSet }) {
  const [held, setHeld] = React.useState(false);
  const label = (compact ? control.shortLabel : control.label) || control.label || control.id;
  if (control.form === "key") {
    const down = held || !!control.on;
    const release = () => {
      if (!held) return;
      setHeld(false);
      onSet(control.id, false);
    };
    return (
      <button type="button" className={"calcu-paper-control" + (down ? " calcu-paper-down" : "")}
        data-calcu={`paper-control-${control.id}`} aria-pressed={down}
        onPointerDown={(e) => {
          if (e.currentTarget.setPointerCapture && e.pointerId !== undefined) {
            try { e.currentTarget.setPointerCapture(e.pointerId); } catch (_) { /* synthetic events */ }
          }
          setHeld(true);
          onSet(control.id, true);
        }}
        onPointerUp={release} onPointerCancel={release} onLostPointerCapture={release}>
        {label}
      </button>
    );
  }
  // A switch: its label and the dot of its position.
  return (
    <button type="button" className="calcu-paper-control calcu-paper-switch"
      data-calcu={`paper-control-${control.id}`} aria-pressed={!!control.on}
      onClick={() => onSet(control.id, !control.on)}>
      {label}
      <span className={"calcu-paper-dot" + (control.on ? " calcu-paper-dot-on" : "")} aria-hidden="true" />
    </button>
  );
}

const CALCU_PAPER_NO_CONTROLS = [];

// The window the element is drawn in: the page's, or the paper's own.
function calcuViewOf(el) {
  return (el && el.ownerDocument && el.ownerDocument.defaultView) || window;
}

function CalcuPaperPanel({ shell, owner, ownerPlace, connected = true, hint, controls: given, send, places, onChoose, ownWindow }) {
  const state = useCalcuPaper(shell);
  const all = useTopic(shell, "control-state", (cs) => (cs && cs.controls) || CALCU_PAPER_NO_CONTROLS);
  const controls = given || all.filter((c) => c.peripheral === owner && c.place === ownerPlace);
  const entry = calcuPaperOf(state.papers, owner);
  const name = entry ? entry.owner : "";
  const description = entry ? entry.description : null;
  const paper = entry ? state.paper(name) : calcuEmptyPaper();
  const textLayer = !!(description && description.textLayer);
  const [view, setView] = React.useState("marks");
  const showText = textLayer && view === "text";
  const usable = !!entry && !paper.empty;
  const sendTo = send || ((n, a) => (shell ? shell.send(n, a) : Promise.resolve({ done: false })));

  // The row's rule on the panel's width (the page measures it).
  const panelRef = React.useRef(null);
  const [compact, setCompact] = React.useState(false);
  React.useEffect(() => {
    const el = panelRef.current;
    if (!el) return undefined;
    const view = calcuViewOf(el);
    const update = () => {
      const width = parseFloat(view.getComputedStyle(el).getPropertyValue("--calcu-paper-row-compact-width")) || 0;
      setCompact(calcuShellPaperRowCompact({ paperRowCompactWidth: width }, el.clientWidth));
    };
    update();
    if (typeof view.ResizeObserver === "undefined") return undefined;
    const o = new view.ResizeObserver(update);
    o.observe(el);
    return () => o.disconnect();
  }, []);

  const scrollRef = React.useRef(null);
  const canvasRef = React.useRef(null);
  const lastHeight = React.useRef(null);   // the scroll height the last follow saw
  const [size, setSize] = React.useState({ width: 0, height: 0 });
  const [scrollTop, setScrollTop] = React.useState(0);

  React.useEffect(() => {
    const el = scrollRef.current;
    if (!el) return undefined;
    const update = () => setSize((old) => (old.width === el.clientWidth && old.height === el.clientHeight
      ? old : { width: el.clientWidth, height: el.clientHeight }));
    update();
    const view = calcuViewOf(el);
    if (typeof view.ResizeObserver === "undefined") return undefined;
    const o = new view.ResizeObserver(update);
    o.observe(el);
    return () => o.disconnect();
  }, [showText]);

  // The whole width of the paper scaled to the panel.
  const scale = description && description.width > 0 && size.width > 0 ? size.width / description.width : 0;
  const reach = paper.reach || [0, 0];
  const contentHeight = scale > 0 && !paper.empty
    ? Math.ceil((reach[1] - reach[0]) * scale) + 2 * CALCU_PAPER_BLANK : 0;

  // Follow the newest marks when the view was at the end of the paper
  // as it was before it grew, or within 64 points of it; stay otherwise.
  // Measured here from the live scroll position, not from the last scroll
  // event, which may still be on its way.
  React.useLayoutEffect(() => {
    const el = scrollRef.current;
    if (!el || showText) return;
    // A view shown anew (after the text view) starts at the end.
    const before = lastHeight.current === null || lastHeight.el !== el ? el.scrollHeight : lastHeight.current;
    lastHeight.el = el;
    if (before - (el.scrollTop + el.clientHeight) <= CALCU_PAPER_FOLLOW) el.scrollTop = el.scrollHeight;
    lastHeight.current = el.scrollHeight;
    setScrollTop(el.scrollTop);
  }, [paper.version, contentHeight, showText]);

  const onScroll = () => {
    const el = scrollRef.current;
    if (el) setScrollTop(el.scrollTop);
  };

  // Only the marks in view are drawn.
  React.useEffect(() => {
    const canvas = canvasRef.current;
    if (!canvas || showText) return;
    const dpr = calcuViewOf(canvas).devicePixelRatio || 1;
    const w = Math.max(1, size.width), h = Math.max(1, size.height);
    if (canvas.width !== Math.round(w * dpr) || canvas.height !== Math.round(h * dpr)) {
      canvas.width = Math.round(w * dpr);
      canvas.height = Math.round(h * dpr);
    }
    const ctx = canvas.getContext("2d");
    if (!ctx) return;
    ctx.setTransform(1, 0, 0, 1, 0, 0);
    ctx.clearRect(0, 0, canvas.width, canvas.height);
    if (!scale || paper.empty) return;
    ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
    const top = reach[0] + (scrollTop - CALCU_PAPER_BLANK) / scale;
    calcuPaintMarks(ctx, description, paper.marks, scale, top, top + h / scale);
  });

  // The outcome of a Copy or Cut, in the panel, for 1.8 s.
  const [toast, setToast] = React.useState(null);
  const copy = state.copy;
  React.useEffect(() => {
    if (!copy || !name || copy.owner !== name) return undefined;
    setToast(copy.text);
    const t = setTimeout(() => setToast(null), CALCU_PAPER_TOAST_MS);
    return () => clearTimeout(t);
  }, [copy && copy.seq]);

  const copyOrCut = (command, args) => {
    // In the gesture (hostServices.js armClipboard), on the clipboard of
    // the window the click was in.
    armClipboard({ text: textLayer, view: calcuViewOf(panelRef.current) });
    Promise.resolve(sendTo(command, args)).then((r) => {
      if (!r || !r.done) calcuDisarmClipboard();
    });
  };
  const setControl = (id, on) => sendTo("set-control", { peripheral: owner, control: id, on });

  return (
    <div className={"calcu-paper-panel" + (compact ? " calcu-paper-compact" : "")} data-calcu="paper-panel"
      data-compact={compact ? "true" : "false"} ref={panelRef}>
      <div className="calcu-paper-header">
        <span className="calcu-paper-places">
          {(places || []).map((c) => (
            <ShellPlaceControl key={c.id} control={c} onChoose={onChoose || (() => {})}>{"\u{1F5A8}\uFE0E"}</ShellPlaceControl>
          ))}
        </span>
        <span className="calcu-paper-owner" data-calcu="paper-owner" data-connected={connected ? "true" : "false"}>{name}</span>
        <span className="calcu-paper-views">
          {textLayer && (
            <button type="button" className="calcu-paper-view" data-calcu="paper-view" data-view={view}
              aria-pressed={view === "text"} onClick={() => setView(view === "text" ? "marks" : "text")}>
              {view === "text" ? "Text" : "Marks"}
            </button>
          )}
          {ownWindow && (
            <button type="button" className="calcu-paper-action" data-calcu="paper-window"
              title={ownWindow.own ? "Back to Main Window" : "Open in Own Window"}
              aria-label={ownWindow.own ? "Back to Main Window" : "Open in Own Window"}
              onClick={ownWindow.toggle}><CalcuPaperIcon kind={ownWindow.own ? "in" : "out"} /></button>
          )}
        </span>
      </div>
      {showText ? (
        <pre className="calcu-paper-text" data-calcu="paper-text">{paper.lines.map((l) => l.text).join("\n")}</pre>
      ) : (
        <div className="calcu-paper-scroll" data-calcu="paper-scroll" ref={scrollRef} onScroll={onScroll}>
          {!owner && <p className="calcu-paper-hint" data-calcu="paper-hint">{hint}</p>}
          <div className="calcu-paper-sheet" style={{ height: contentHeight }}>
            <canvas className="calcu-paper-canvas" data-calcu="paper-canvas" ref={canvasRef}
              style={{ top: scrollTop, width: size.width, height: size.height }} />
          </div>
        </div>
      )}
      <div className="calcu-paper-footer">
        {entry && (controls || []).map((c) => (
          <CalcuPaperControl key={c.id} control={c} compact={compact} onSet={setControl} />
        ))}
        <span className="calcu-paper-actions">
          <button type="button" className="calcu-paper-action" data-calcu="paper-copy" disabled={!usable}
            title="Copy" aria-label="Copy"
            onClick={() => copyOrCut("paper.copy", { owner: name })}><CalcuPaperIcon kind="copy" /></button>
          <button type="button" className="calcu-paper-action" data-calcu="paper-cut" disabled={!usable}
            title="Cut" aria-label="Cut"
            onClick={() => copyOrCut("paper.cut", { owner: name, copy: true })}><CalcuPaperIcon kind="cut" /></button>
        </span>
      </div>
      {toast && <div className="calcu-paper-toast" data-calcu="paper-toast" role="status">{toast}</div>}
    </div>
  );
}
