#import "TIViewRules.h"
#import "BridgeConvert.h"
#import "TIFileFormats+Cpp.h"
#include <calcu59/app/KeyboardLayout.hpp>
#include <calcu59/app/DebugSnapshots.hpp>
#include <calcu59/app/DebugText.hpp>
#include <calcu59/app/TIChrome.hpp>
#include <calcu59/app/LedGeometry.hpp>
#include <calcu59/app/ModuleImage.hpp>
#include <calcu59/core/PC100CPaper.hpp>
#include <calcu59/app/RomHeatmap.hpp>


@interface TILabelSpan ()
@property (nonatomic, readwrite) NSInteger startCol;
@property (nonatomic, readwrite) NSInteger endCol;
@property (nonatomic, readwrite, copy) NSString *label;
@end
@interface TICardCorner () {
@public
    cu59::CardCornerGeometry _g;
}
@end

@implementation TICardCorner
- (CGRect)frame { return CGRectMake(_g.x, _g.y, _g.width, _g.height); }
- (CGFloat)radius { return _g.radius; }
- (NSInteger)arrowPointCount { return static_cast<NSInteger>(_g.arrow.size()); }
- (CGPoint)arrowPoint:(NSInteger)index {
    const auto& p = _g.arrow[static_cast<size_t>(index)];
    return CGPointMake(p.x, p.y);
}
@end

@implementation TILabelSpan
@end

@interface TICueCardGeometry ()
@property (nonatomic, readwrite) CGFloat titleFontSize, gridFontSize, bankFontSize;
@property (nonatomic, readwrite) CGFloat titleY, gridY0, gridY1;
@property (nonatomic, readwrite) CGFloat gridCenter, gridWidth, titleWidth;
@property (nonatomic, readwrite) CGRect bankLeft, bankRight, row2Left, row2Right;
@property (nonatomic, readwrite) CGFloat dividerHeight, washHeight, buttonPadX, buttonPadY;
@property (nonatomic, readwrite) BOOL drawsDividers;
@property (nonatomic, readwrite) BOOL hasId;
@end
@implementation TICueCardGeometry
@end

static CGRect cgFrame(const cu59::CueCardFrame& f) {
    return CGRectMake(f.cx - f.width / 2, f.cy - f.height / 2, f.width, f.height);
}

static id cgPath(const std::vector<cu59::LedShape>& shapes) {
    CGMutablePathRef path = CGPathCreateMutable();
    for (const auto& shape : shapes) {
        bool first = true;
        for (const auto& p : shape) {
            if (first) CGPathMoveToPoint(path, nullptr, p.x, p.y);
            else CGPathAddLineToPoint(path, nullptr, p.x, p.y);
            first = false;
        }
        CGPathCloseSubpath(path);
    }
    return CFBridgingRelease(path);
}

@implementation TILedGeometry {
    cu59::LedGeometry _g;
    NSArray* _shapes;   // CGPath: segments A–G, the decimal point
    NSArray* _glows;
}
- (instancetype)initWithGeometry:(cu59::LedGeometry)g {
    if ((self = [super init])) {
        NSMutableArray* shapes = [NSMutableArray array];
        NSMutableArray* glows = [NSMutableArray array];
        for (const auto& s : g.segments) {
            [shapes addObject:cgPath(s.shapes)];
            [glows addObject:cgPath(s.glow)];
        }
        [shapes addObject:cgPath(g.decimalPoint.shapes)];
        [glows addObject:cgPath(g.decimalPoint.glow)];
        _shapes = shapes;
        _glows = glows;
        _g = std::move(g);
    }
    return self;
}
- (CGPathRef)segment:(NSInteger)bit { return (__bridge CGPathRef)_shapes[static_cast<NSUInteger>(bit)]; }
- (CGPathRef)segmentGlow:(NSInteger)bit { return (__bridge CGPathRef)_glows[static_cast<NSUInteger>(bit)]; }
- (CGPathRef)decimalPoint { return (__bridge CGPathRef)_shapes[7]; }
- (CGPathRef)decimalPointGlow { return (__bridge CGPathRef)_glows[7]; }
- (CGFloat)activeR { return _g.active.r; }
- (CGFloat)activeG { return _g.active.g; }
- (CGFloat)activeB { return _g.active.b; }
- (CGFloat)glowR { return _g.glow.r; }
- (CGFloat)glowG { return _g.glow.g; }
- (CGFloat)glowB { return _g.glow.b; }
- (CGFloat)inactiveR { return _g.inactive.r; }
- (CGFloat)inactiveG { return _g.inactive.g; }
- (CGFloat)inactiveB { return _g.inactive.b; }
- (CGFloat)inactiveAlpha { return _g.inactiveAlpha; }
- (CGFloat)glowBlur { return _g.glowBlur; }
- (CGFloat)glowOpacity { return _g.glowOpacity; }
- (CGFloat)bloomBlur { return _g.bloomBlur; }
@end

static std::vector<cu59::LabelSpan> spansFrom(NSArray<TILabelSpan*>* spans) {
    std::vector<cu59::LabelSpan> out;
    for (TILabelSpan* s in spans) out.push_back({static_cast<int>(s.startCol), static_cast<int>(s.endCol), cpp(s.label)});
    return out;
}

@interface TIDebugHeaderButton ()
@property (nonatomic, readwrite, copy) NSString *buttonID;
@property (nonatomic, readwrite, copy) NSString *label;
@property (nonatomic, readwrite, copy) NSString *narrowLabel;
@property (nonatomic, readwrite) uint32_t colour;
@end
@implementation TIDebugHeaderButton
@end

@implementation TIViewRules

+ (NSArray<TILabelSpan *> *)labelSpansOf:(TICueCard *)card row:(NSInteger)row {
    NSMutableArray* out = [NSMutableArray array];
    for (const auto& s : cu59::labelSpans(CueCardFrom(card), static_cast<int>(row))) {
        TILabelSpan* t = [[TILabelSpan alloc] init];
        t.startCol = s.startCol;
        t.endCol = s.endCol;
        t.label = ns(s.label);
        [out addObject:t];
    }
    return out;
}

+ (NSArray<NSNumber *> *)dividersBetween:(NSArray<TILabelSpan *> *)spans {
    NSMutableArray* out = [NSMutableArray array];
    for (int i : cu59::dividersBetween(spansFrom(spans))) [out addObject:@(i)];
    return out;
}

+ (CGFloat)cellFittingFontSize:(NSArray<TILabelSpan *> *)spans templateKind:(NSInteger)templateKind
                     cardWidth:(CGFloat)cardWidth scaledGridFontSize:(CGFloat)scaled {
    return cu59::cellFittingFontSize(spansFrom(spans), cu59::cueCardLayout(static_cast<cu59::CueCardTemplate>(templateKind)),
                                     cardWidth, scaled);
}

+ (TICueCardGeometry *)cueCardGeometry:(TICueCard *)card width:(CGFloat)width height:(CGFloat)height {
    cu59::CueCardContent c = CueCardFrom(card);
    cu59::CueCardGeometry g = cu59::cueCardGeometry(c, width, height);
    const cu59::CueCardLayout& l = cu59::cueCardLayout(c.template_);
    TICueCardGeometry* t = [[TICueCardGeometry alloc] init];
    t.titleFontSize = g.titleFontSize; t.gridFontSize = g.gridFontSize; t.bankFontSize = g.bankFontSize;
    t.titleY = g.titleY; t.gridY0 = g.gridY0; t.gridY1 = g.gridY1;
    t.gridCenter = g.gridCenter; t.gridWidth = g.gridWidth;
    t.titleWidth = g.titleWidth;
    t.bankLeft = cgFrame(g.bankLeft); t.bankRight = cgFrame(g.bankRight);
    t.row2Left = cgFrame(g.row2Left); t.row2Right = cgFrame(g.row2Right);
    t.dividerHeight = g.dividerHeight; t.washHeight = g.washHeight;
    t.buttonPadX = g.buttonPadX; t.buttonPadY = g.buttonPadY;
    t.drawsDividers = l.drawsDividers; t.hasId = l.hasId;
    return t;
}

+ (TICardCorner *)cardCorner:(NSInteger)side width:(CGFloat)width height:(CGFloat)height {
    TICardCorner* t = [[TICardCorner alloc] init];
    t->_g = cu59::cardCornerGeometry(static_cast<int>(side), width, height);
    return t;
}

+ (uint32_t)cardCornerLitColor { return cu59::kCardCornerLitRGB; }

+ (CGFloat)cueCardDividerX:(NSInteger)index templateKind:(NSInteger)templateKind width:(CGFloat)width {
    return cu59::cueCardDividerX(cu59::cueCardLayout(static_cast<cu59::CueCardTemplate>(templateKind)),
                                 static_cast<int>(index), width);
}

+ (CGRect)cueCardSpanFrame:(TILabelSpan *)span templateKind:(NSInteger)templateKind y:(CGFloat)y width:(CGFloat)width {
    cu59::LabelSpan s{static_cast<int>(span.startCol), static_cast<int>(span.endCol), cpp(span.label)};
    return cgFrame(cu59::cueCardSpanFrame(cu59::cueCardLayout(static_cast<cu59::CueCardTemplate>(templateKind)), s, y, width));
}

+ (uint32_t)cueCardInk:(TICueCard *)card { return cu59::cueCardInk(CueCardFrom(card)); }
+ (uint32_t)cueCardDividerColor { return cu59::kCueCardDividerColor; }
+ (uint32_t)cueCardWashColor { return cu59::kCueCardWashColor; }
+ (CGFloat)cueCardWashAlpha { return cu59::kCueCardWashAlpha; }

+ (TILedGeometry *)ledGeometry:(NSInteger)style width:(CGFloat)w height:(CGFloat)h {
    // The display redraws at every change of brightness, its shapes stay. Main thread only, as the view's Canvas.
    static TILedGeometry *last;
    static NSInteger lastStyle;
    static CGFloat lastW, lastH;
    if (!last || style != lastStyle || w != lastW || h != lastH) {
        last = [[TILedGeometry alloc] initWithGeometry:cu59::ledGeometry(static_cast<cu59::LedStyle>(style), w, h)];
        lastStyle = style; lastW = w; lastH = h;
    }
    return last;
}
+ (CGFloat)ledBackgroundR { return cu59::kLedBackground.r; }
+ (CGFloat)ledBackgroundG { return cu59::kLedBackground.g; }
+ (CGFloat)ledBackgroundB { return cu59::kLedBackground.b; }

+ (CGFloat)printerWidthUnits { return double(pc100cpaper::kPaperWidth) / calcu::paper::kPerUnit; }
+ (CGFloat)printerDotRadiusFraction { return pc100cpaper::kDotRadiusFraction; }
+ (CGFloat)printerPaperPaddingX { return 6; }
+ (CGFloat)printerPaperPaddingY { return 8; }

+ (NSInteger)heatmapCols { return cu59::kHeatmapCols; }
+ (NSInteger)heatmapRows { return cu59::kHeatmapRows; }
+ (uint8_t)heatStep:(uint32_t)count { return cu59::heatStep(count); }
+ (uint32_t)heatColor:(uint8_t)step {
    const cu59::Rgb& c = cu59::kHeatColors[step < 6 ? step : 5];
    return (static_cast<uint32_t>(c.r) << 16) | (static_cast<uint32_t>(c.g) << 8) | c.b;
}

+ (NSInteger)programSourceForFlag:(uint8_t)flag romPC:(uint16_t)romPC {
    return static_cast<NSInteger>(cu59::programSourceFrom(flag, romPC));
}

+ (NSString *)programSourceLabel:(NSInteger)source flag:(uint8_t)flag {
    return ns(cu59::programSourceLabel(static_cast<cu59::ProgramSource>(source), flag));
}

+ (CGFloat)debugPanelFontSize:(CGFloat)width { return cu59::debugPanelFontSize(width); }
+ (NSArray<TIDebugHeaderButton *> *)debugHeaderButtons:(BOOL)cpu {
    NSMutableArray *out = [NSMutableArray array];
    for (const auto &b : cu59::debugHeader(cpu).buttons) {
        TIDebugHeaderButton *t = [[TIDebugHeaderButton alloc] init];
        t.buttonID = [NSString stringWithUTF8String:b.id.c_str()];
        t.label = [NSString stringWithUTF8String:b.label.c_str()];
        t.narrowLabel = [NSString stringWithUTF8String:b.narrowLabel.c_str()];
        t.colour = b.colour;
        [out addObject:t];
    }
    return out;
}
+ (NSString *)debugHeaderTitle:(BOOL)cpu narrow:(BOOL)narrow {
    const auto h = cu59::debugHeader(cpu);
    return [NSString stringWithUTF8String:(narrow ? h.narrowTitle : h.title).c_str()];
}
+ (BOOL)debugHeaderNarrow:(CGFloat)baseFontSize { return cu59::debugHeaderNarrow(baseFontSize); }
+ (TIView)viewWidth:(CGFloat)width height:(CGFloat)height {
    // The dividers beside the faceplate's column: one point each.
    const calcu::shell::View v = calcu::shell::view(cu59::viewInputs(width, height, 2, true));
    return TIView{v.side == calcu::shell::ViewSide::Beside && v.panelsFit, v.debuggerFits};
}
+ (CGFloat)mobileTopMargin:(CGFloat)topInset { return cu59::mobileTopMargin(topInset); }
+ (BOOL)paperRowCompact:(CGFloat)rowWidth { return calcu::shell::paperRowCompact(cu59::tiChrome().sizes, rowWidth); }
+ (NSString *)partitionLineProgramRegs:(NSInteger)programRegs dataRegs:(NSInteger)dataRegs {
    return ns(cu59::partitionLine(static_cast<int>(programRegs), static_cast<int>(dataRegs)));
}
+ (NSString *)angleModeLabel:(NSInteger)mode {
    std::optional<cu59::AngleMode> m;
    if (mode >= 0 && mode <= 2) m = static_cast<cu59::AngleMode>(mode);
    return ns(cu59::angleModeLabel(m));
}
+ (NSString *)registerLine:(NSInteger)num value:(double)value hidden:(BOOL)hidden {
    return ns(cu59::registerLine({static_cast<int>(num), value, hidden == YES}));
}
+ (NSString *)hirLine:(NSInteger)n value:(double)value { return ns(cu59::hirLine(static_cast<int>(n), value)); }
+ (NSString *)tRegisterLine:(double)value { return ns(cu59::tRegisterLine(value)); }
+ (NSString *)xRegisterLine:(double)value raw:(NSString *)raw { return ns(cu59::xRegisterLine(value, raw.UTF8String)); }
+ (uint32_t)xRegisterColor:(double)value raw:(NSString *)raw { return cu59::xRegisterColor(value, raw.UTF8String); }
+ (uint32_t)returnLevelColor:(uint8_t)sourceFlag zeroAddress:(BOOL)zero { return cu59::returnLevelColor(sourceFlag, zero == YES); }
+ (NSString *)currentStepMarker:(BOOL)frozen { return ns(cu59::currentStepMarker(frozen == YES)); }
+ (uint32_t)stepHighlightColor:(NSInteger)source { return cu59::stepHighlightColor(static_cast<cu59::ProgramSource>(source)); }
+ (BOOL)condFlag:(uint16_t)flags { return cu59::condFlag(flags); }
+ (BOOL)idleFlag:(uint16_t)flags { return cu59::idleFlag(flags); }
+ (NSString *)registerNibbles:(NSData *)nibbles {
    uint8_t n[16] = {};
    memcpy(n, nibbles.bytes, MIN(nibbles.length, sizeof n));
    return ns(cu59::registerNibbles(n));
}
+ (NSString *)hexBin16:(uint16_t)value { return ns(cu59::hexBin16(value)); }

@end
