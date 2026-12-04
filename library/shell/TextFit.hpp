#pragma once
#include <algorithm>
#include <cmath>

// Fixed-width text shrunk to fit its width (the INSPECTOR's tables): the
// largest whole pixel size at which the widest line fits `room`, never above
// `upper` (the text's own size) and never below kTextFitLeastPx, where it
// scrolls sideways instead. The least is the same on every platform: a
// desktop with large text (a Linux screen scaled 2x, 12 pt) still shows a
// table as narrow as a small one does. Every GUI measures
// with its own fonts: `widthAt(px)` is the widest line's width at `px`
// pixels. The first guess scales `upper` by the room; a GUI's hinting may
// make a size a little wider than that, so smaller sizes are tried while the
// line does not fit. Mirrored in shellModel.js (calcuShellFitTextSize).

namespace calcu::shell {

inline constexpr int kTextFitLeastPx = 7;

inline int textFitLeast(int upper) { return std::max(1, std::min(upper, kTextFitLeastPx)); }

template <class WidthAt>
int fitTextSize(int upper, double room, WidthAt widthAt) {
    const double full = widthAt(upper);
    if (full <= room || full <= 0 || room <= 0) return full <= room ? upper : textFitLeast(upper);
    const int least = textFitLeast(upper);
    int px = std::clamp(static_cast<int>(std::floor(upper * room / full)), least, upper);
    while (px > least && widthAt(px) > room) --px;
    return px;
}

} // namespace calcu::shell
