// The panels' frame of the Sharp products' panel row, and the glyph of
// their Name & Save buttons:
//   <ShellPanel title panel className? empty? buttons?>{body}</ShellPanel>
//     a header strip, the body, a button bar at the chrome's heights, so
//     panels side by side line up; data-panel names it, data-empty says
//     whether it holds anything.
//   <ShellPaperDock shell paper onChoose? ownWindow? />
//     the library's paper panel (CalcuPaperPanel) in that frame, named after
//     the printer the shell's paper panel entry names; `paper` is that entry
//     ({owner, ownerPlace, ownerConnected, hint, places, controls}), `onChoose` the
//     shell's choose for the place controls on its header.
//   <ShellSaveIcon />
//     the diskette of Name & Save.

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
