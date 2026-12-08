// The program flows of a page whose product has a program loader (the
// product's `programSuffixes`; opening/ProgramPart in the session), as the
// Qt6 set's (library/qt6/ProgramLoading): File ▸ Load Program… (one file
// picked by the product's suffixes) hands the file to the session's `open`
// as a drop does (`program`: a preset is refused); a program file the
// session opened (the stream `program-opened`) runs the flow of its kind.
// Which program of a container is asked when it holds several; headerless
// machine code asks its address; loaded code shows how to keep and start it
// where the loader says, and its starting command, if any, is typed, ready
// to run. A refusal is the shell's notice.
//
//   useProgramLoading(shell, product, {sendChecked, send, notify})
//     → {loadProgram(), element, open}
//     `element`: the open dialog, for the page to draw; `open`: a dialog is
//     open. Without the product's programSuffixes it does nothing. The
//     senders are read when used.

// The flow a program kind of the session (opening::programKindName) goes to.
const calcuProgramFlow = (programKind) => (programKind === "machine-code-program" ? "code" : "basic");

// The dialogs by kind; ask() shows one at a time and resolves with its answer.
const CALCU_PROGRAM_DIALOGS = { choice: CalcuProgramChoiceDialog, address: CalcuCodeAddressDialog, loaded: CalcuCodeLoadedDialog };

function useCalcuProgramDialogs() {
  const [current, setCurrent] = React.useState(null);
  const queue = React.useRef([]);
  const next = () => setCurrent(queue.current.length ? queue.current.shift() : null);
  const ask = React.useCallback((kind, props) => new Promise((resolve) => {
    const entry = { kind, props, resolve };
    setCurrent((c) => {
      if (c) { queue.current.push(entry); return c; }
      return entry;
    });
  }), []);
  let element = null;
  if (current) {
    const Dialog = CALCU_PROGRAM_DIALOGS[current.kind];
    element = <Dialog {...current.props} done={(value) => { current.resolve(value); next(); }} />;
  }
  return { ask, element, open: !!current };
}

function useProgramLoading(shell, product, senders) {
  const dialogs = useCalcuProgramDialogs();
  const latest = React.useRef(senders);
  latest.current = senders;
  const suffixes = product && product.programSuffixes;
  const programs = useStream(shell, "program-opened");
  const flow = React.useRef(false);   // an opened file's flow runs (one at a time)

  // The program of a container that holds several (from 1); 0 when there
  // is nothing to choose, null when the user cancels.
  const pickContained = async (title, name, tapeFiles) => {
    if (!tapeFiles || tapeFiles.length <= 1) return 0;
    const names = tapeFiles.map((n, i) => `${i + 1}. ${n}`);
    const picked = await dialogs.ask("choice", { title, text: `${name} holds ${names.length} files. Load which one?`, options: names });
    return picked === null ? null : picked + 1;
  };
  // The flow of a kind on a file; `index`: the program of a container
  // already chosen (from 1; 0: nothing to choose), else asked when it holds
  // several.
  const openProgram = async (kind, name, bytes, index) => {
    const { sendChecked, send, notify } = latest.current;
    const title = kind === "basic" ? "Load BASIC Program" : "Load Machine Code";
    if (index == null) {
      const k = await shell.request("program-kind", { bytes });
      index = await pickContained(title, name, k.done && k.value ? k.value.tapeFiles : null);
      if (index === null) return;
    }
    if (kind === "basic") {
      await sendChecked("load-basic", { name, bytes, file: index });
      return;
    }
    const planned = await shell.request("code-plan", { bytes, file: index, address: "" });
    const plan = planned.done ? planned.value : { refusal: planned.reason };
    let address = "";
    if (plan.needsAddress) {
      address = await dialogs.ask("address", { shell, plan, bytes, index });
      if (address === null) return;
    } else if (plan.refusal) { notify(`${name}: ${plan.refusal}`); return; }
    const r = await sendChecked("load-code", { name, bytes, file: index, address });
    if (!r.done) return;
    await dialogs.ask("loaded", { result: r.value });
    // The proposed starting command typed, ready to run: the user presses ENTER.
    if (r.value.callCommand) send("paste", { text: r.value.callCommand });
  };
  const loadProgram = async () => {
    if (!suffixes || !shell) return;
    const files = await calcuPickFiles(suffixes.join(","), false);
    if (!files.length) return;
    latest.current.sendChecked("open", { files: await calcuNamedFiles(files.slice(0, 1)), way: "dialog", upload: true, program: true });
  };

  // A program file the session opened runs the flow of its kind without
  // the file picker. A container of several programs asks which one; the
  // program chosen goes to the flow of its own kind. One that comes while a
  // flow runs is dropped with an app log line. The last program taken marks
  // the place in the stream (which keeps only its last items and starts
  // anew on a reset).
  const taken = React.useRef(null);
  React.useEffect(() => {
    if (!shell || !suffixes || dialogs.open) return;
    const fresh = calcuStreamAfter(programs, taken.current);
    if (!fresh.length) return;
    const p = fresh[0];
    taken.current = p;
    if (flow.current) { calcuAppLog("info", `Open: a program flow runs; ${p.name} is dropped.`); return; }
    flow.current = true;
    (async () => {
      let kind = calcuProgramFlow(p.kind);
      const k = await shell.request("program-kind", { bytes: p.bytes });
      const { tapeFiles, tapePrograms } = (k.done && k.value) || {};
      const index = await pickContained("Open", p.name, tapeFiles);
      if (index === null) return;
      if (index && tapePrograms && tapePrograms[index - 1]) kind = calcuProgramFlow(tapePrograms[index - 1]);
      await openProgram(kind, p.name, p.bytes, index);
    })().finally(() => { flow.current = false; });
  }, [shell, suffixes, programs, dialogs.open]);

  return { loadProgram, element: dialogs.element, open: dialogs.open };
}
