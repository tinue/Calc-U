// ShellPopupMenu -- the items of a submenu of the menus as a pop-up of its
// own, at an element of the product's (the TI's cue card area): below it, or
// above it where the window ends, as high as the room there, the rest
// scrolls. A choice, a pointer down elsewhere or Escape closes it; one on the
// element itself is left to the element. Put it outside the faceplate's
// element, whose pointer it would be otherwise. Names: popup-menu,
// popup-item-<id>.
//
//   <ShellPopupMenu shell={s} id="program" anchor={ref} onClose={close} />

function calcuShellMenuItem(items, id) {
  for (const i of items) {
    if (i.id === id) return i;
    const c = calcuShellMenuItem(i.children || i.items || [], id);
    if (c) return c;
  }
  return null;
}

function ShellPopupMenu({ shell, id, anchor, onClose }) {
  const s = shell, item = calcuShellMenuItem(s.menus, id);
  const ref = React.useRef(null);
  const [place, setPlace] = React.useState(null);
  useShellAway([ref, anchor], true, onClose);
  React.useEffect(() => {
    const key = (e) => {
      if (e.key !== "Escape") return;
      e.preventDefault();
      e.stopPropagation();
      onClose();
    };
    window.addEventListener("keydown", key, true);
    return () => window.removeEventListener("keydown", key, true);
  }, [onClose]);
  React.useLayoutEffect(() => {
    if (!ref.current || !anchor.current) return;
    const client = ref.current.closest(".calcu-client").getBoundingClientRect();
    const a = anchor.current.getBoundingClientRect(), p = ref.current.getBoundingClientRect();
    const width = Math.min(Math.ceil(p.width), client.width - 8);
    const left = Math.max(client.left + 4, Math.min(a.left, client.right - 4 - width));
    const { below, maxHeight } = calcuShellPopupSide(a, p.height);
    setPlace({ left, width, maxHeight, top: below ? a.bottom : Math.max(4, a.top - Math.min(p.height, maxHeight)) });
  }, [id]);
  if (!item || !item.children.length) return null;
  return (
    <div className="calcu-shell-more-popup" data-calcu="popup-menu" ref={ref} style={place || { left: 0, top: 0, visibility: "hidden" }}>
      <ShellMenuItems s={s} items={item.children} prefix="popup-item-" onDone={onClose} inline />
    </div>
  );
}
