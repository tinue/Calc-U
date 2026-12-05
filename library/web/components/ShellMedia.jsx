// The library's media components placed in the shell, for both products'
// pages.
//
//   <ShellDialogs shell={s} savedMedia={ShellSavedMedia} />
//     File ▸ Saved Media…: the library's list (CalcuSavedMediaDialog) in the
//     shell's modal (data-calcu="saved-media")
//   <ShellControlBar slotPicker={Component} />, where the component draws
//   <ShellSlotPicker shell={s} entry={entry} label={text?} icon={element?} short={bool?} />
//     the library's module picker of a slot (the shell's slot picker),
//     disabled with the place's reason while it cannot be used (`empty`);
//     `label` names the fieldset; where the product asks for it
//     (nameAndSave.slotButtons) a Name & Save button (`icon` its glyph;
//     data-calcu="name-and-save-<place>"), usable while the place's medium
//     can be named and saved, which opens the shell's dialog
//   <ShellDiskControl shell={s} entry={entry} label={text} icon={element} />
//     the bar's control of the kind floppy-disk (ShellControlBar's
//     SHELL_MEDIA_CONTROLS), a floppy drive's place (media/Floppy): its label
//     (the bar model's; none without one), the picker, the side (a click turns
//     the disk over), Name & Save (`icon` its glyph) and the drive's lamp, lit while
//     the place is in `media-activity`; disabled with the place's reason while
//     no disk can go in. data-calcu: bar-disk-<place>, media-side-<place>,
//     media-lamp-<place> (data-lamp="<place>")
//   <ShellTapeControl shell={s} entry={entry} label={text} icon={element} />
//     the bar's control of the kind cassette (SHELL_MEDIA_CONTROLS), the
//     cassette's place (media/Cassette): its label (the bar model's), the
//     tape picker (Blank records into memory), Name & Save (`icon` its glyph)
//     and the counter (the topic `tape-counter`, read here: a running tape
//     re-renders this control only), in the lamp's colour while the motor
//     runs. data-calcu: bar-tape-<place>; the counter data-lamp="tape"
//   useCalcuMediaLamp(shell, word) → whether the media place's lamp is lit
//     (calcuShellLamp: while in `media-activity`, a moment longer)
//   <ShellNameAndSaveButton shell={s} place={word} label={text?} icon={element} />
//     the Name & Save button of a media place, for the slot pickers and a
//     product's own media controls: usable while the place's medium can be
//     named and saved, it opens the shell's dialog; `label` names the place
//     in the button's accessible name (default: the place's word);
//     data-calcu="name-and-save-<place>"

function ShellSavedMedia({ shell, onClose }) {
  const media = useTopic(shell, "media");
  return (
    <ShellModal name="saved-media" title="Saved Media" onClose={onClose}>
      <CalcuSavedMediaDialog media={media} send={(c, a) => shell.send(c, a)} onClose={onClose} />
    </ShellModal>
  );
}

function ShellSlotPicker({ shell, entry, label, icon, short }) {
  const word = calcuShellText(entry, "place");
  const button = !!(shell.product && shell.product.nameAndSave && shell.product.nameAndSave.slotButtons);
  const place = calcuMediaPlace(shell.inputs.media, word);
  const ok = calcuShellAvailability(entry, "empty");
  return (
    <fieldset className="calcu-bar-fieldset" disabled={!ok.now} title={ok.now ? undefined : ok.reason} aria-label={label}>
      <CalcuMediaPicker place={place} send={(c, a) => shell.shell.send(c, a)} short={short} />
      {button && <ShellNameAndSaveButton shell={shell} place={word} icon={icon} />}
    </fieldset>
  );
}

// Whether the lamp of the media place `word` is lit (calcuShellLamp): while
// the place is in `media-activity` and the hold's moment after.
function useCalcuMediaLamp(shell, word) {
  const activity = useTopic(shell.shell, "media-activity");
  const active = !!(activity && activity.active && activity.active.includes(word));
  const hold = React.useRef(null);
  if (!hold.current) hold.current = calcuShellLamp();
  const [, look] = React.useState(0);
  const now = Date.now();
  const lit = hold.current.lit(active, now);
  React.useEffect(() => {
    if (!lit || active) return undefined;
    const t = setTimeout(() => look((n) => n + 1), Math.max(1, hold.current.offAt() - Date.now() + 1));
    return () => clearTimeout(t);
  });
  return lit;
}

function ShellDiskControl({ shell, entry, label, icon }) {
  const word = calcuShellText(entry, "id");
  const on = useCalcuMediaLamp(shell, word);
  const insert = calcuShellAvailability(entry, "insert");
  const place = insert.now ? calcuMediaPlace(shell.inputs.media, word) : null;
  const side = place && place.holds && place.holds.side ? 1 : 0;
  const send = (c, a) => shell.shell.send(c, a);
  return (
    <fieldset className="calcu-bar-fieldset" data-calcu={`bar-disk-${word}`} disabled={!insert.now}
      title={insert.now ? undefined : insert.reason}>
      {label && <span className="calcu-bar-label">{label}</span>}
      {place ? <CalcuMediaPicker place={place} send={send} />
        : <select className="calcu-media-picker" data-calcu={`media-picker-${word}`} disabled><option>(empty)</option></select>}
      <button type="button" className="calcu-button calcu-compact" disabled={!place || !place.holds}
        title="Eject and turn the disk over" data-calcu={`media-side-${word}`} aria-label="Disk side"
        onClick={() => send("media.turn", { place: word })}>
        {String(side)}
      </button>
      <ShellNameAndSaveButton shell={shell} place={word} label="disk" icon={icon} />
      <span className={`calcu-lamp${on ? " on" : ""}`} data-calcu={`media-lamp-${word}`} data-lamp={word}
        title="Drive active -- wait for this to go dark before turning the disk over">●</span>
    </fieldset>
  );
}

function ShellTapeControl({ shell, entry, label, icon }) {
  // The media part's word for the one cassette place is its kind's (its id,
  // cassette-recorder, is the recorder's).
  const word = calcuShellText(entry, "kind");
  const counter = useTopic(shell.shell, "tape-counter");
  const motor = useCalcuMediaLamp(shell, word);
  const place = calcuMediaPlace(shell.inputs.media, word);
  const ok = calcuShellAvailability(entry, "insert");
  return (
    <fieldset className="calcu-bar-fieldset" data-calcu={`bar-tape-${word}`} disabled={!ok.now}
      title={ok.now ? undefined : ok.reason}>
      {label && <span className="calcu-bar-label">{label}</span>}
      <CalcuMediaPicker place={place} send={(c, a) => shell.shell.send(c, a)} />
      <ShellNameAndSaveButton shell={shell} place={word} icon={icon} />
      <span className={`calcu-tape-counter${motor ? " on" : ""}${!counter || counter.tapeEmpty ? " empty" : ""}`}
        data-lamp="tape" title={counter ? counter.tapeTip : "No cassette"}>
        {counter ? counter.tapeCounter : "0:00"}
      </span>
    </fieldset>
  );
}

function ShellNameAndSaveButton({ shell, place, label, icon }) {
  const medium = calcuMediaPlace(shell.inputs.media, place);
  return (
    <button type="button" className="calcu-iconbutton" disabled={!medium || !medium.nameAndSave} title="Name & Save"
      data-calcu={`name-and-save-${place}`} aria-label={`Name & Save ${label || place.replace("-", " ")}`}
      onClick={() => shell.nameAndSave(place)}>
      {icon}
    </button>
  );
}
