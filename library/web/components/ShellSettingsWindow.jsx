// ShellSettingsWindow -- the Settings of a product with pages
// (`web.shell`'s settingsWindow, shell::settingsWindow): not modal, so the
// calculator stays usable beside it; the list of pages, the page, the message
// line and Close. A change is sent as `set-setting` at once, a number on Enter
// or when its field is left. A setting that differs from its default has a
// reset button, whose place is always free. The window lies inside the client
// and moves by its title bar; in a client narrower than
// CALCU_SETTINGS_NARROW it fills it, first the list, then the page.
//
//   <ShellSettingsWindow shell={s} room={{ width, height, top }} />
//     room: the client's size and the height of its menu bar.
//
// Names: settings-dialog, settings-pages, settings-page-<id> (its entry in
// the list), settings-box-<id>, settings-back, settings-message,
// settings-close, setting-<section>-<key> with …-reset, …-shown and …-hint;
// the table of models settings-models, its rows (narrow: boxes)
// settings-group-<model>.

const CALCU_SETTINGS_NARROW = 700;
const CALCU_SETTINGS_LOW = 500;   // a phone in landscape: a slimmer list

// A number, applied on Enter or when the field is left, within its range.
function ShellNumberField({ name, row, set }) {
  const [text, setText] = React.useState(row.value);
  React.useEffect(() => setText(row.value), [row.value]);
  const apply = () => {
    let n = text.trim() === "" ? NaN : Math.round(Number(text));
    if (Number.isNaN(n)) { setText(row.value); return; }
    if (row.min !== null) n = Math.max(row.min, n);
    if (row.max !== null) n = Math.min(row.max, n);
    setText(String(n));
    if (String(n) !== row.value) set(n);
  };
  return (
    <input type="number" data-calcu={name} aria-label={row.name} value={text}
      min={row.min === null ? undefined : row.min} max={row.max === null ? undefined : row.max}
      onChange={(e) => setText(e.target.value)} onBlur={apply}
      onKeyDown={(e) => { if (e.key === "Enter") apply(); }} />
  );
}

// A choice, the startup model, a startup preset with its "Choose…".
function ShellSettingPicker({ s, row }) {
  const r = row.row;
  return (
    <select data-calcu={`setting-${r.section}-${r.key}`} aria-label={row.name} value={row.value} disabled={!row.enabled}
      title={(row.enabled ? row.tip : row.reason) || undefined} className={row.problem ? "calcu-settings-missing" : undefined}
      onChange={(e) => { if (row.choose && e.target.value === CALCU_CHOOSE_VALUE) s.chooseStartupPreset(r.key); else s.setSetting(r.section, r.key, e.target.value); }}>
      {row.choices.map(([v, l]) => <option key={v} value={v}>{l}</option>)}
      {row.choose && <option key={CALCU_CHOOSE_VALUE} value={CALCU_CHOOSE_VALUE}>{row.choose}</option>}
    </select>
  );
}

// Back to the default; the focus goes to the setting's control.
function ShellSettingReset({ s, row }) {
  const r = row.row;
  const name = `setting-${r.section}-${r.key}`;
  const reset = (e) => {
    const page = e.currentTarget.closest(".calcu-settings-page");
    s.setSetting(r.section, r.key, null);
    const el = page && page.querySelector(`[data-calcu="${name}"]`);
    if (el) el.focus();
  };
  return (
    <button type="button" className="calcu-settings-reset" data-calcu={`${name}-reset`} title={row.resetTip}
      aria-label={`${row.resetTip}: ${row.name}`} style={row.resettable ? undefined : { visibility: "hidden" }} onClick={reset}>↺</button>
  );
}

// The models, a row per group; the header stays in view.
function ShellModelsTable({ s, columns, groups }) {
  return (
    <div className="calcu-settings-table">
      <table data-calcu="settings-models">
        <colgroup>{columns.map((c) => <col key={c.title} style={{ width: `${c.percent}%` }} />)}</colgroup>
        <thead><tr>{columns.map((c) => <th key={c.title} scope="col">{c.title}</th>)}</tr></thead>
        <tbody>
          {groups.map((g) => (
            <tr key={g.id} data-calcu={`settings-group-${g.id}`}>
              <th scope="row">{g.label}</th>
              {g.cells.map((c, i) => (
                <td key={i}>
                  {c.row
                    ? <div className="calcu-settings-cell"><ShellSettingPicker s={s} row={c.row} /><ShellSettingReset s={s} row={c.row} /></div>
                    : <span className="calcu-settings-fixed">{c.text}</span>}
                </td>
              ))}
            </tr>
          ))}
        </tbody>
      </table>
    </div>
  );
}

// The same in a narrow window: a box per group, without what is no choice.
function ShellModelBoxes({ s, columns, groups }) {
  return <div className="calcu-settings-groups">{groups.map((g) => (
    <fieldset key={g.id} className="calcu-settings-box" data-calcu={`settings-group-${g.id}`}>
      <legend>{g.label}</legend>
      {g.cells.map((c, i) => c.row && (
        <div key={i} className="calcu-settings-row">
          <span className="calcu-settings-label">{columns[i + 1].short}</span>
          <span className="calcu-settings-control"><ShellSettingPicker s={s} row={c.row} /></span>
          <ShellSettingReset s={s} row={c.row} />
        </div>
      ))}
    </fieldset>
  ))}</div>;
}

function ShellPageRow({ s, row }) {
  const r = row.row;
  const name = `setting-${r.section}-${r.key}`;
  const set = (v) => s.setSetting(r.section, r.key, v);
  if (r.widget === "note") return <div className="calcu-settings-hint" data-calcu={name}>{r.label}</div>;
  let control = null;
  if (r.widget === "startup-model" || r.widget === "choice" || r.widget === "startup-preset") {
    control = <ShellSettingPicker s={s} row={row} />;
  } else if (r.widget === "integer") {
    control = <ShellNumberField name={name} row={row} set={set} />;
  } else if (r.widget === "slider") {
    control = (
      <React.Fragment>
        <input type="range" data-calcu={name} aria-label={row.name} min={row.min} max={row.max}
          value={Number(row.value)} onChange={(e) => set(Number(e.target.value))} />
        <span className="calcu-settings-number" data-calcu={`${name}-shown`}>{row.value}</span>
      </React.Fragment>
    );
  } else if (r.widget === "checkbox") {
    control = (
      <label className="calcu-settings-check">
        <input type="checkbox" data-calcu={name} aria-label={row.name} checked={row.value === "true"}
          onChange={(e) => set(e.target.checked)} />
        {row.beside}
      </label>
    );
  } else if (r.widget === "text") {
    control = <input type="text" data-calcu={name} aria-label={row.name} defaultValue={row.value} key={row.value} onBlur={(e) => set(e.target.value)} />;
  } else {
    return null;   // folders and a host's states: a page has neither
  }
  return (
    <React.Fragment>
      <div className="calcu-settings-row">
        <span className="calcu-settings-label">{r.label}</span>
        <span className="calcu-settings-control">
          {control}
          {r.widget === "integer" && row.beside && <span className="calcu-settings-hint">{row.beside}</span>}
        </span>
        <ShellSettingReset s={s} row={row} />
      </div>
      {row.hint && <div className="calcu-settings-hint calcu-settings-below" data-calcu={`${name}-hint`}>{row.hint}</div>}
    </React.Fragment>
  );
}

function ShellSettingsWindow({ shell, room }) {
  const s = shell;
  const w = s.settingsWindow;
  const width = (room && room.width) || window.innerWidth, height = (room && room.height) || window.innerHeight;
  const top = (room && room.top) || 0;
  const narrow = width < CALCU_SETTINGS_NARROW;
  const boxes = narrow || height < CALCU_SETTINGS_LOW;   // no room for the table of models: a phone
  const [pageId, setPageId] = React.useState(w.page);
  const [atPage, setAtPage] = React.useState(false);   // narrow: the page, else the list
  const [moved, setMoved] = React.useState({ x: 0, y: 0 });
  const panel = React.useRef(null);
  const drag = React.useRef(null);
  const page = w.pages.find((p) => p.id === pageId) || w.pages[0];

  React.useEffect(() => {
    const el = panel.current;
    if (el) (el.querySelector("[aria-current]") || el).focus({ preventScroll: true });
  }, []);
  React.useEffect(() => setMoved({ x: 0, y: 0 }), [width, height]);   // never left outside the client

  const choose = (id) => {
    setAtPage(true);
    if (id === page.id) return;
    setPageId(id);
    s.shell.send("remember-window", { values: { "settings-section": id } });
  };
  const back = () => {
    setAtPage(false);
    if (panel.current) panel.current.focus({ preventScroll: true });
  };
  // The title bar moves the window, all of it inside the client.
  const down = (e) => {
    if (narrow || e.button !== 0) return;
    e.currentTarget.setPointerCapture(e.pointerId);
    drag.current = { x: e.clientX - moved.x, y: e.clientY - moved.y };
  };
  const move = (e) => {
    if (!drag.current) return;
    const freeX = Math.max(0, (width - panel.current.offsetWidth) / 2);
    const freeY = Math.max(0, (height - top - panel.current.offsetHeight) / 2);
    setMoved({ x: Math.min(freeX, Math.max(-freeX, e.clientX - drag.current.x)),
      y: Math.min(freeY, Math.max(-freeY, e.clientY - drag.current.y)) });
  };
  const up = () => { drag.current = null; };
  const stop = (e) => e.stopPropagation();   // the calculator's: keys, paste, the focus after a click

  const looks = ["calcu-settings", narrow ? "calcu-settings-narrow" : "", !narrow && height < CALCU_SETTINGS_LOW ? "calcu-settings-low" : ""];
  return (
    <div className={`calcu-settings-room${narrow ? " calcu-settings-over" : ""}`} style={{ top: narrow ? 0 : top }}>
      <div className={looks.filter(Boolean).join(" ")} role="dialog" aria-label="Settings" data-calcu="settings-dialog"
        data-at={atPage ? "page" : "list"} ref={panel} tabIndex={-1}
        style={narrow ? undefined : { transform: `translate(${moved.x}px, ${moved.y}px)` }}
        onKeyDown={(e) => { stop(e); if (e.key === "Escape") s.closeSettings(); }} onKeyUp={stop} onPaste={stop}
        onPointerUp={stop} onChange={stop}>
        <div className="calcu-settings-title" onPointerDown={down} onPointerMove={move} onPointerUp={up} onPointerCancel={up}>Settings</div>
        <button type="button" className="calcu-settings-back" data-calcu="settings-back" onClick={back}>‹ Settings</button>
        <nav className="calcu-settings-list" data-calcu="settings-pages" aria-label="Sections">
          {w.pages.map((p) => (
            <button type="button" key={p.id} className="calcu-settings-entry" data-calcu={`settings-page-${p.id}`}
              aria-current={p.id === page.id ? "page" : undefined} onClick={() => choose(p.id)}>
              <span className="calcu-settings-initial" aria-hidden="true">{p.title.slice(0, 1)}</span>
              <span className="calcu-settings-entry-text">
                <span>{p.title}</span>
                <span className="calcu-settings-summary">{p.summary}</span>
              </span>
            </button>
          ))}
          <div className="calcu-settings-legend">
            <span className="calcu-settings-reset" aria-hidden="true">↺</span>
            <span className="calcu-settings-hint">{w.legend}</span>
          </div>
        </nav>
        <div className="calcu-settings-page">
          <div className="calcu-settings-page-title">
            <h2>{page.title}</h2>
            <span className="calcu-settings-hint">{page.hint}</span>
          </div>
          {page.intro && !boxes && <div className="calcu-settings-hint calcu-settings-intro">{page.intro}</div>}
          <div className={page.groups.length && !boxes ? "calcu-settings-content calcu-settings-tabled" : "calcu-settings-content"} key={page.id}>
            {page.introNarrow && boxes && <div className="calcu-settings-hint">{page.introNarrow}</div>}
            {page.groups.length > 0 && (boxes
              ? <ShellModelBoxes s={s} columns={w.columns} groups={page.groups} />
              : <ShellModelsTable s={s} columns={w.columns} groups={page.groups} />)}
            {page.sections.map((b) => (
              <fieldset key={b.id} className="calcu-settings-box" data-calcu={`settings-box-${b.id}`}>
                <legend>{b.title}</legend>
                {b.rows.map((row) => <ShellPageRow key={`${row.row.section}.${row.row.key}`} s={s} row={row} />)}
              </fieldset>
            ))}
          </div>
        </div>
        <div className="calcu-settings-foot">
          <span className={w.problem ? "calcu-settings-message calcu-settings-problem" : "calcu-settings-message"} role="status"
            data-calcu="settings-message" title={w.problem || undefined}>{w.message}</span>
        </div>
        <button type="button" className="calcu-settings-close" data-calcu="settings-close" onClick={s.closeSettings}>Close</button>
      </div>
    </div>
  );
}
