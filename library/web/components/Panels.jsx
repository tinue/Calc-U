// The panels' frame of the Sharp products' panel row, and the glyph of
// their Name & Save buttons:
//   <ShellPanel title panel className? empty? buttons?>{body}</ShellPanel>
//     a header strip, the body, a button bar at the chrome's heights, so
//     panels side by side line up; data-panel names it, data-empty says
//     whether it holds anything.
//   <ShellPaperDock shell paper onChoose? ownWindow? />
//     the library's paper panel (CalcuPaperPanel) in that frame, named after
//     the printer the shell's paper panel entry names; `paper` is that entry
//     ({owner, ownerConnected, hint, places, controls}), `onChoose` the
//     shell's choose for the place controls on its header.
//   useShellPanelRow(client, {product, otherPanel?}) → {row, faceHidden, dock, after}
//     the panel row of a useShellClient page (shell::panelRow): the paper
//     may have its own window (useCalcuPaperWindow, never in the row then);
//     `otherPanel` whether the product's own panel is listed. `row` which
//     panels the row holds, `faceHidden` ShellClient's (the panels alone),
//     `dock()` the paper's ShellPaperDock, `after` its own window's portal.
//   <ShellSaveIcon />
//     the diskette of Name & Save.
//   <ShellInspector shell buttons? />
//     the INSPECTOR (Qt6's qt6/InspectorPanel): the machine's views as
//     text, through the session's requests `inspector-menu` and
//     `inspector-view`; its bar a pill per view of the group `pill`, the
//     pill menus Memory and Dump where the machine has views of their
//     group, the product's `buttons`, Clear last. `buttons` is an element,
//     or a function of `add` (text chunks to the output) giving one.
//     Its text shrinks to fit the panel's width (calcuFitInspectorText).
//     What the session puts into it of its own accord (the stream
//     `inspector-text`: a machine-code load's advice) is added as a view
//     is, also what came while it was not drawn; an entry with `clear` (a
//     preset built a new machine) empties the output first. The lines of
//     the session's `log` are added too.

function ShellPanel({ title, className, children, buttons, panel, empty }) {
  return (
    <section className={`calcu-panel ${className || ""}`} data-panel={panel} data-empty={empty ? "true" : "false"}>
      <header className="calcu-panel-header">{title}</header>
      <div className="calcu-panel-body">{children}</div>
      <div className="calcu-panel-buttons">{buttons}</div>
    </section>
  );
}

function ShellPaperDock({ shell, paper, onChoose, ownWindow }) {
  const owner = paper.owner || "";
  const papers = useCalcuPaper(shell);
  const entry = owner ? papers.papers.find((p) => p.printer === owner) : null;
  const empty = !entry || papers.paper(entry.owner).empty;
  return (
    <section className="calcu-panel calcu-paper" data-panel="paper" data-owner={owner}
      data-empty={empty ? "true" : "false"}>
      <CalcuPaperPanel shell={shell} owner={owner || null}
        connected={!!paper.ownerConnected} hint={paper.hint} controls={paper.controls || []}
        places={paper.places || []} onChoose={onChoose} ownWindow={ownWindow} />
    </section>
  );
}

function useShellPanelRow(client, { product, otherPanel }) {
  const { embedded, shell, s, notify, chromeStyle, view } = client;
  const paperWindow = useCalcuPaperWindow(shell, { paperWindow: embedded.paperWindow, product, notify });
  const paperPanel = s.panels.find((p) => p.kind === "paper") || {};
  const row = calcuShellPanelRow(view, { paperOwned: !!paperPanel.owner, paperOwnWindow: paperWindow.own,
                                        otherPanel: !!otherPanel });
  const faceHidden = view.panelsAlone && row.any && !client.romsMissing && !client.failed;
  const dock = () => <ShellPaperDock shell={shell} paper={paperPanel} onChoose={s.choose} ownWindow={paperWindow.ownWindow} />;
  return { row, faceHidden, dock, after: paperWindow.portal(dock(), chromeStyle) };
}

// A pill button with a drop-down menu, opening upwards; `entries()`
// resolves to its items ({label, disabled, onClick}).
function ShellPillMenu({ label, entries }) {
  const [open, setOpen] = React.useState(false);
  const [items, setItems] = React.useState([]);
  const ref = React.useRef(null);
  useShellPillDismiss(ref, open, () => setOpen(false));
  return (
    <span className="calcu-pillmenu" ref={ref}>
      <button type="button" className="calcu-pill" aria-haspopup="true" aria-expanded={open}
        onClick={async () => {
          if (open) { setOpen(false); return; }
          setItems(await entries());
          setOpen(true);
        }}>
        {label} <span className="calcu-pill-arrow">▾</span>
      </button>
      {open && (
        <div className="calcu-menu calcu-pillmenu-list" role="menu">
          {items.map((item, i) => (
            <div key={i} className={`calcu-menu-item${item.disabled ? " disabled" : ""}`} role="menuitem"
              aria-disabled={!!item.disabled}
              onClick={(e) => {
                e.stopPropagation();
                if (item.disabled) return;
                setOpen(false);
                item.onClick();
              }}>
              {item.label}
            </div>
          ))}
        </div>
      )}
    </span>
  );
}

// While `active`: a pointer down outside `ref`'s element or Escape calls
// `close` (an open pill menu).
function useShellPillDismiss(ref, active, close) {
  React.useEffect(() => {
    if (!active) return undefined;
    const outside = (e) => { if (!ref.current || !ref.current.contains(e.target)) close(); };
    const escape = (e) => { if (e.key === "Escape") close(); };
    document.addEventListener("pointerdown", outside, true);
    document.addEventListener("keydown", escape, true);
    return () => {
      document.removeEventListener("pointerdown", outside, true);
      document.removeEventListener("keydown", escape, true);
    };
  }, [active]);
}

const CALCU_INSPECTOR_MAX_ENTRIES = 200;

// The INSPECTOR's text shrunk to fit its width (calcuShellFitTextSize),
// between the output's own size (--calcu-panel-output-size) and 7 px;
// below that it scrolls sideways. Measured on a canvas in the output's
// font; again when the panel's width changes, the text changes or the
// bundled font has loaded.
let calcuInspectorCanvas = null;
function calcuFitInspectorText(el, text, scrollBar) {
  const style = getComputedStyle(el);
  const upper = parseFloat(style.getPropertyValue("--calcu-panel-output-size")) || 11;
  let widest = "";
  for (const line of text.split("\n")) if (line.length > widest.length) widest = line;
  calcuInspectorCanvas = calcuInspectorCanvas || document.createElement("canvas");
  const ctx = calcuInspectorCanvas.getContext("2d");
  const widthAt = (px) => {
    ctx.font = `${px}px ${style.fontFamily}`;
    return ctx.measureText(widest).width;
  };
  const px = (v) => parseFloat(v) || 0;
  // The room with a classic scroll bar's width taken off whether it shows or
  // not: a smaller size that hides it must not make the text grow again.
  const borders = px(style.borderLeftWidth) + px(style.borderRightWidth);
  scrollBar.current = Math.max(scrollBar.current, el.offsetWidth - el.clientWidth - borders);
  const room = el.offsetWidth - borders - scrollBar.current - px(style.paddingLeft) - px(style.paddingRight);
  const size = calcuShellFitTextSize(upper, room, widthAt);
  el.style.fontSize = size < upper ? `${size}px` : "";
}

function ShellInspector({ shell, buttons }) {
  const [entries, setEntries] = React.useState([]);
  const [views, setViews] = React.useState([]);
  const outRef = React.useRef(null);
  const add = (chunks) => setEntries((e) => e.concat(chunks).slice(-CALCU_INSPECTOR_MAX_ENTRIES));
  // The session's own entries and its log, in the order they came, after the
  // last ones taken (markers: a stream keeps only its last items).
  const sent = useStream(shell, "inspector-text");
  const logged = useStream(shell, "log");
  const taken = React.useRef({ sent: null, logged: null });
  React.useEffect(() => {
    const own = calcuStreamAfter(sent, taken.current.sent);
    const log = calcuStreamAfter(logged, taken.current.logged);
    if (own.length) taken.current.sent = own[own.length - 1];
    if (log.length) taken.current.logged = log[log.length - 1];
    if (!own.length && !log.length) return;
    const fresh = own.concat(log.map((l) => ({ lines: [l.text], at: shell.arrival(l) })))
      .map((t) => ({ ...t, at: t.at || shell.arrival(t) }))
      .sort((a, b) => a.at - b.at);
    // A clear (a preset built a new machine) drops what came before it.
    const last = fresh.map((t) => !!t.clear).lastIndexOf(true);
    const chunks = fresh.slice(Math.max(last, 0)).map((t) => (t.lines || []).join("\n")).filter((t) => t);
    if (last >= 0) setEntries(chunks.slice(-CALCU_INSPECTOR_MAX_ENTRIES));
    else add(chunks);
  }, [sent, logged]);
  const ask = (name, args) => (shell ? shell.request(name, args) : Promise.resolve({ value: null })).then((r) => r.value);
  const menu = async () => (((await ask("inspector-menu", null)) || {}).entries) || [];
  // The pills follow the machine: its menu, asked again for a new model.
  const model = useTopic(shell, "control-state", (cs) => (cs ? cs.model : null));
  React.useEffect(() => {
    let live = true;
    menu().then((list) => { if (live) setViews(list); });
    return () => { live = false; };
  }, [shell, model]);

  React.useEffect(() => {
    const el = outRef.current;
    if (el) el.scrollTop = el.scrollHeight;
  }, [entries]);

  const showView = async (view) => {
    const lines = ((await ask("inspector-view", { view })) || {}).lines;
    if (lines && lines.length) add([lines.join("\n")]);
  };
  // A pill menu's entries, asked when it opens: what applies depends on
  // what is plugged in.
  const groupMenu = (group) => async () => (await menu()).filter((e) => e.group === group)
    .map((e) => ({ label: e.title, disabled: !e.enabled, onClick: () => showView(e.name) }));
  const has = (group) => views.some((e) => e.group === group);
  // Joined once per change of the output, not on every render of the page.
  const text = React.useMemo(() => entries.join("\n"), [entries]);
  // Fitted as the text changes, and from one observer for the panel's life
  // as its width changes or the bundled font has loaded (the latest text).
  const scrollBar = React.useRef(0);
  const shownText = React.useRef(text);
  shownText.current = text;
  const fit = React.useCallback(() => {
    if (outRef.current) calcuFitInspectorText(outRef.current, shownText.current, scrollBar);
  }, []);
  React.useLayoutEffect(fit, [text]);
  React.useEffect(() => {
    let live = true;
    const again = () => { if (live) fit(); };
    const observer = typeof ResizeObserver === "undefined" || !outRef.current ? null : new ResizeObserver(again);
    if (observer) observer.observe(outRef.current);
    calcuMonoFontLoaded(400).then(again);
    return () => {
      live = false;
      if (observer) observer.disconnect();
    };
  }, []);

  return (
    <ShellPanel title="INSPECTOR" className="calcu-inspector" panel="inspector"
      buttons={
        <React.Fragment>
          {views.filter((e) => e.group === "pill").map((e) => (
            <button key={e.name} type="button" className="calcu-pill" data-view={e.name}
              onClick={() => showView(e.name)}>{e.title}</button>
          ))}
          {has("memory") && <ShellPillMenu label="Memory" entries={groupMenu("memory")} />}
          {has("dump") && <ShellPillMenu label="Dump" entries={groupMenu("dump")} />}
          <span className="calcu-bar-stretch" />
          {typeof buttons === "function" ? buttons(add) : buttons}
          <button type="button" className="calcu-pill calcu-pill-icon" title="Clear" aria-label="Clear"
            onClick={() => setEntries([])}>
            <svg viewBox="0 0 16 16" aria-hidden="true"><path d="M3 4h10l-1 10H4L3 4zm2-2h6v1.5H5z" fill="currentColor" opacity="0.6" /></svg>
          </button>
        </React.Fragment>
      }>
      <pre className="calcu-panel-output calcu-inspector-output" ref={outRef}>{text}</pre>
    </ShellPanel>
  );
}

function ShellSaveIcon() {
  return (
    <svg className="calcu-save-icon" viewBox="0 0 16 16" aria-hidden="true">
      <path d="M2.5 1.5h9l2.5 2.5v9.5a1 1 0 0 1-1 1h-10.5a1 1 0 0 1-1-1v-11a1 1 0 0 1 1-1z" fill="#3d6fb6" />
      <rect x="4" y="1.5" width="7" height="4.5" fill="#e9eef6" />
      <rect x="8.5" y="2.3" width="1.6" height="2.9" fill="#3d6fb6" />
      <rect x="3.5" y="8.5" width="9" height="6" rx="0.5" fill="#fff" />
    </svg>
  );
}
