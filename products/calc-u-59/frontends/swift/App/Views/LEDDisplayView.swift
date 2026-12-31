import SwiftUI

/// 7-segment LED display for 12 digit positions (positions 2–13 of A/B registers).
/// Position 0 (leftmost) is the "C" (calculate) annunciator.
struct LEDDisplayView: View, Equatable {
    let segments:  [UInt8]   // 12 elements: last driven glyph, A–G as bits 0–6 (Shared LedFrame)
    let levels:    [UInt8]   // 12 elements: brightness 0…255 per position (DisplayPov in app/FrameSampler)
    let dpLevels:  [UInt8]   // 12 elements: decimal point brightness per position
    let calcIndicatorOpacity: Double
    let fontStyle: LEDFontStyle

    var body: some View {
        Canvas { ctx, size in
            let digitWidth = size.width / 12.0
            let height     = size.height

            // Shapes and colours of one digit cell: app/LedGeometry.hpp.
            let geometry = TIViewRules.ledGeometry(fontStyle.rawValue, width: digitWidth, height: height)
            let inactive = Color(red: geometry.inactiveR, green: geometry.inactiveG, blue: geometry.inactiveB,
                                 opacity: geometry.inactiveAlpha)

            for i in 0..<12 {
                var cell = ctx
                cell.translateBy(x: CGFloat(11 - i) * digitWidth, y: 0)

                var opacity = 0.0     // the position's brightness, or the fading "C"
                let segs = TISharedTables.ledCell(index: i, glyph: segments[i], level: levels[i],
                                                  calcOpacity: calcIndicatorOpacity, opacity: &opacity)
                var lit = Path(), glow = Path()
                for bit in 0..<7 {
                    if (segs >> UInt8(bit)) & 1 == 1 {
                        lit.addPath(Path(geometry.segment(bit)))
                        glow.addPath(Path(geometry.segmentGlow(bit)))
                    } else if geometry.inactiveAlpha > 0 {
                        cell.fill(Path(geometry.segment(bit)), with: .color(inactive))
                    }
                }
                draw(in: cell, geometry: geometry, lit: lit, glow: glow, opacity: opacity)
                // The decimal point at its own brightness.
                draw(in: cell, geometry: geometry, lit: Path(geometry.decimalPoint()), glow: Path(geometry.decimalPointGlow()),
                     opacity: Double(dpLevels[i]) / 255.0)
            }
        }
        .background(Color(red: TIViewRules.ledBackgroundR, green: TIViewRules.ledBackgroundG, blue: TIViewRules.ledBackgroundB))
    }

    // Segment patterns (bit 0=A top … 6=G middle) come from
    // app/SevenSegment.hpp — never from a font.

    /// The blurred glow, the tighter bloom where the style has one, and the crisp shapes over them.
    private func draw(in ctx: GraphicsContext, geometry: TILedGeometry, lit: Path, glow: Path, opacity: Double) {
        guard opacity > 0, !lit.isEmpty else { return }
        let glowColor = Color(red: geometry.glowR, green: geometry.glowG, blue: geometry.glowB)
        func blurred(_ radius: CGFloat, _ layerOpacity: Double) {
            var layer = ctx
            layer.addFilter(.blur(radius: radius))
            layer.fill(glow, with: .color(glowColor.opacity(layerOpacity * opacity)))
        }
        blurred(geometry.glowBlur, geometry.glowOpacity)
        if geometry.bloomBlur > 0 { blurred(geometry.bloomBlur, 1) }
        ctx.fill(lit, with: .color(Color(red: geometry.activeR, green: geometry.activeG, blue: geometry.activeB).opacity(opacity)))
    }
}

#Preview {
    LEDDisplayView(
        segments:      Array(repeating: 0x7F, count: 12),   // 8 in every position
        levels:        Array(repeating: 255, count: 12),
        dpLevels:      [255, 255, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],  // positions 2 & 3 lit
        calcIndicatorOpacity: 1.0,
        fontStyle:     .modernized
    )
    .frame(width: 360, height: 50)
}
