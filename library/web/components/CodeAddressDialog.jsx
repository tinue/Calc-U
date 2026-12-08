// The dialogs of the program flows (useProgramLoading), each in the React
// set's ShellModal, as the Qt6 set's (library/qt6/ProgramLoading,
// CodeAddressDialog): which program of a container, the start address of
// machine code without a header and what was loaded. Each is done with its
// answer (null: cancelled).
//
//   <CalcuProgramChoiceDialog title text options done/>   data-calcu="choice"; the index chosen
//   <CalcuCodeAddressDialog shell plan bytes index done/> data-calcu="machinecode"; the text typed
//   <CalcuCodeLoadedDialog result done/>                  data-calcu="loaded"; true

// Cancel and OK (or `label`), the default button.
function CalcuOkCancel({ ok, cancel, label = "OK", disabled = false }) {
  return (
    <React.Fragment>
      <button type="button" onClick={cancel}>Cancel</button>
      <button type="button" className="calcu-shell-default" disabled={disabled} onClick={ok}>{label}</button>
    </React.Fragment>
  );
}

function CalcuProgramChoiceDialog({ title, text, options, done }) {
  const [index, setIndex] = React.useState(0);
  return (
    <ShellModal title={title} name="choice" onClose={() => done(null)}
      buttons={<CalcuOkCancel ok={() => done(index)} cancel={() => done(null)} />}>
      <p className="calcu-shell-notice-text">{text}</p>
      <select autoFocus value={index} onChange={(e) => setIndex(Number(e.target.value))}>
        {options.map((o, i) => <option key={i} value={i}>{o}</option>)}
      </select>
    </ShellModal>
  );
}

// Each keystroke asks the session's plan (`code-plan`) with the text; Load
// is enabled only while it holds.
function CalcuCodeAddressDialog({ shell, plan, bytes, index, done }) {
  const [text, setText] = React.useState(plan.proposed || "");
  const [check, setCheck] = React.useState({ valid: false, hint: "" });
  React.useEffect(() => {
    let live = true;
    shell.request("code-plan", { bytes, file: index || 0, address: text }).then((r) => {
      if (!live) return;
      const p = r.done ? r.value : { refusal: r.reason };
      if (p.needsAddress) setCheck({ valid: false, hint: "" });
      else setCheck({ valid: !p.refusal, hint: p.refusal || p.where || "" });
    });
    return () => { live = false; };
  }, [text]);
  const ok = () => { if (check.valid) done(text); };
  return (
    <ShellModal title="Load Machine Code" name="machinecode" onClose={() => done(null)}
      buttons={<CalcuOkCancel ok={ok} cancel={() => done(null)} label="Load" disabled={!check.valid} />}>
      <label className="calcu-shell-setting">
        <span className="calcu-shell-setting-label">Start address:</span>
        <input type="text" autoFocus value={text} placeholder={plan.placeholder} onChange={(e) => setText(e.target.value)}
          onKeyDown={(e) => { if (e.key === "Enter") ok(); }} />
      </label>
      <div className="calcu-shell-setting">
        <span className="calcu-shell-setting-label">Length:</span><span>{plan.length} bytes</span>
      </div>
      {plan.cpuNote && <p className="calcu-shell-notice-text">{plan.cpuNote}</p>}
      {check.hint && <p className={check.valid ? "calcu-shell-notice-text" : "calcu-shell-problem"}>{check.hint}</p>}
    </ShellModal>
  );
}

// How to keep BASIC off the code and how to start it, or the program's own
// words for starting it (`usage`).
function CalcuCodeLoadedDialog({ result, done }) {
  return (
    <ShellModal title="Machine Code Loaded" name="loaded" onClose={() => done(true)}
      buttons={<button type="button" className="calcu-shell-default" onClick={() => done(true)}>OK</button>}>
      <p>{result.summary}.</p>
      {(result.newCommand || result.newNote) && <p>
        Keep BASIC from overwriting it:<br />
        {result.newCommand && <React.Fragment><b><tt>{result.newCommand}</tt></b><br /></React.Fragment>}
        <small>{result.newNote}</small>
      </p>}
      {result.usage && result.usage.length > 0 && <p>
        Start it:
        {result.usage.map((line, i) => <React.Fragment key={i}><br /><b><tt>{line}</tt></b></React.Fragment>)}
      </p>}
      {(result.callCommand || result.callNote) && <p>
        Start it:<br />
        <b><tt>{result.callCommand}</tt></b><br />
        <small>{result.callNote}</small>
      </p>}
    </ShellModal>
  );
}
