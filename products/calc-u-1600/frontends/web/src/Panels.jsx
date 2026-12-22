// The product's panels in the library's frame (ShellPanel, Panels.jsx of
// the component set), as in the desktop app: the INSPECTOR (the library's
// ShellInspector with the product's Module YAML) and the CE-158 printer
// output (Ce158PrinterWidget) while the product entry
// `c1600.ce158-printer-panel` says so. The plotters' paper is the library's
// ShellPaperDock.

// The INSPECTOR: the library's ShellInspector over the machine's views,
// with the product's Module YAML (`c1600.module-yaml`) before Clear, disabled
// with the reason of the product entry of that name on a model without modules.
function Inspector({ shell, moduleYaml }) {
  const off = moduleYaml && !moduleYaml.enabled ? moduleYaml.reason : null;
  const ask = () => (shell ? shell.request("c1600.module-yaml", null) : Promise.resolve({ value: null })).then((r) => r.value);
  return (
    <ShellInspector shell={shell}
      buttons={(add) => (
        <button type="button" className="calcu-pill" disabled={!!off}
          title={off || "The module in each slot, as initial-content: YAML for a module definition"}
          onClick={async () => add((await ask()) || [])}>Module YAML</button>
      )} />
  );
}

// The CE-158's printer output: the stream topic `c1600.printer` after the
// last item cleared (a marker, not a count: the stream keeps only its last
// items and starts anew on a reset).
function Ce158Printer({ shell }) {
  const printed = useStream(shell, "c1600.printer");
  const [lastCleared, setLastCleared] = React.useState(null);
  const items = calcuStreamAfter(printed, lastCleared);
  const text = items.map((p) => p.text).join("");
  const outRef = React.useRef(null);
  React.useLayoutEffect(() => {
    const el = outRef.current;
    if (el && el.scrollHeight - el.clientHeight - el.scrollTop <= 40) el.scrollTop = el.scrollHeight;
  }, [text]);
  const empty = items.length === 0;
  return (
    <ShellPanel title="CE-158" className="calcu-printer" panel="printer" empty={empty}
      buttons={
        <React.Fragment>
          <button type="button" className="calcu-pill" disabled={empty} title="Save the printed bytes, exactly as sent, to a file."
            onClick={() => calcuDownload("ce158-printout.txt", new Blob(items.map((p) => p.bytes)))}>Save…</button>
          <button type="button" className="calcu-pill" disabled={empty} onClick={() => setLastCleared(items[items.length - 1])}>Clear</button>
        </React.Fragment>
      }>
      <div className="calcu-printer-serial">RS-232C: not available in the browser</div>
      <pre className="calcu-panel-output calcu-printer-output" ref={outRef}>{text}</pre>
    </ShellPanel>
  );
}
