#pragma once
#include <QFont>
#include <QString>

// The fixed-width font of every fixed-width text of the Qt6 frontends:
// JetBrains Mono NL, carried as a resource (vendor/jetbrains-mono), so a
// table or a listing looks the same on every platform. The system's own
// choice is no guarantee: a Linux desktop may name a proportional font as
// its fixed one, and its columns no longer line up.
//
// Its size follows the application's font in pixels, in the proportion of
// macOS's defaults (13 px text, 11 px fixed): the desktop's font size
// carries over, and points, which differ between 72 and 96 dpi platforms,
// play no part. Resolved once; a caller sets its own size where it needs one.

namespace calcu::qt6 {

const QFont& fixedFont();
// The family the bundled font registers as.
QString fixedFontFamily();
// It as a stylesheet declaration at `px` pixels: `font: [bold] <px>px "<family>";`.
QString fixedFontCss(int px, bool bold = false);

} // namespace calcu::qt6
