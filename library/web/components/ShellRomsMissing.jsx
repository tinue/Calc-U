// ShellRomsMissing -- in place of the faceplate when the product could not
// start: its ROMs are missing (the text of the `roms-missing` topic; the
// shell then shows no control bar and no Machine menu. Name: roms-missing),
// or, given the shell state's `start` and `failure`, the start failed (the
// failure's sentence. Name: start-failed). Nothing otherwise.
//
//   <ShellRomsMissing shell={s} start={start} failure={failure} />

function ShellRomsMissing({ shell, start, failure }) {
  const s = shell;
  if (!s.started && s.romsMissing) {
    return (
      <div className="calcu-shell-roms-missing" data-calcu="roms-missing" role="alert">
        {calcuShellText(s.romsMissing, "text")}
      </div>
    );
  }
  if (start !== "failed") return null;
  return <div className="calcu-shell-roms-missing" data-calcu="start-failed" role="alert">{failure}</div>;
}
