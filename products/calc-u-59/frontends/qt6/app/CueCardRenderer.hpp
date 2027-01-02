#pragma once
#include "CueCard.hpp"
#include <QRectF>
#include <optional>

class QFont;
class QPainter;

// Paints a cue card: its template artwork and on it the drawing of
// app/CueCardDrawing, in the cards' bundled font. The counterpart of
// App/Views/CueCardView.swift.
namespace CueCardRenderer {

/// The cards' font (app/CueCardFont), at a size the painting scales.
const QFont& cardFont();

/// `litCorner`: the side of a fitted card being read; its corner is lit.
void paint(QPainter& p, const QRectF& rect, const cu59::CueCardContent& card, std::optional<int> litCorner = std::nullopt);

} // namespace CueCardRenderer
