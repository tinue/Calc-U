import CoreText
import SwiftUI

/// A cue card: its template artwork and on it the drawing of
/// app/CueCardDrawing, in the cards' bundled font (App/Fonts).
struct CueCardView: View, Equatable {
    let content: CueCardContent?
    /// The side of a fitted card being read: its corner is lit (0 left, 1 right).
    var litCorner: Int? = nil

    static func == (lhs: CueCardView, rhs: CueCardView) -> Bool {
        lhs.content == rhs.content && lhs.litCorner == rhs.litCorner
    }

    var body: some View {
        if let content {
            Canvas { context, size in
                context.draw(Image(content.template.rawValue), in: CGRect(origin: .zero, size: size))
                let items = TIViewRules.cueCardDrawing(content.bridged, width: size.width, height: size.height,
                                                       litCorner: litCorner.map { NSNumber(value: $0) })
                context.withCGContext { cg in
                    for item in items { Self.paint(item, in: cg) }
                }
            }
            .clipped()
        }
    }

    private static func paint(_ item: TICueCardDrawItem, in cg: CGContext) {
        let color = Color(rgb: item.color).opacity(item.alpha).resolve(in: EnvironmentValues()).cgColor
        cg.saveGState()
        defer { cg.restoreGState() }
        switch item.kind {
        case .text:
            let font = CTFontCreateWithName(TIViewRules.cueCardFontName as CFString, item.size, nil)
            let attributes = [kCTFontAttributeName: font, kCTForegroundColorAttributeName: color] as CFDictionary
            guard let text = CFAttributedStringCreate(nil, item.text as CFString, attributes) else { return }
            cg.translateBy(x: item.origin.x, y: item.origin.y)
            cg.scaleBy(x: item.scaleX, y: -1)   // Core Text draws upwards
            cg.textMatrix = .identity
            cg.textPosition = .zero
            CTLineDraw(CTLineCreateWithAttributedString(text), cg)
        case .line:
            cg.setStrokeColor(color)
            cg.setLineWidth(item.lineWidth)
            cg.addPath(item.path)
            cg.strokePath()
        case .rect, .polygon:
            cg.setFillColor(color)
            cg.addPath(item.path)
            cg.fillPath()
        @unknown default:
            break
        }
    }
}

#Preview {
    VStack {
        Text("CueCard")
            .font(.headline)
        CueCardView(content: CueCardContent(
            template: .cueCard,
            title: "Quadratic",
            labels: ["solve ax²+bx+c", "roots", "discriminant", "", "", "area", "perimeter", "volume", "", ""]
        ))
        .frame(height: 100)

        Text("MagnetCard")
            .font(.headline)
        CueCardView(content: CueCardContent(
            template: .magnetCard,
            title: "Interest",
            banks: (1, 2),
            labels: ["A", "B", "C", "D", "E", "A'", "B'", "C'", "D'", "E'"]
        ))
        .frame(height: 100)

        Text("SolidState (LE07)")
            .font(.headline)
        CueCardView(content: .ml01Default)
            .frame(height: 100)

        Text("SolidState (ML02 with label grid)")
            .font(.headline)
        CueCardView(content: CueCardContent(
            template: .solidState,
            title: "DETERMINANT, MATRIX, & SIMUL. EQ.",
            id: "ML-02",
            labels: [
                "i;→x_{i}", "→A^{-1}", "j;→a_{ij}^{-1}", "", "→|A|, A^{-1}",
                "n", "j;a_{ij}", "→|A|", "i;b_{i}", "→x"
            ]
        ))
        .frame(height: 100)

        Text("Default (nil)")
            .font(.headline)
        CueCardView(content: nil)
            .frame(height: 100)
    }
    .padding()
}
