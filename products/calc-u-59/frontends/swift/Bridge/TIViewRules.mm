#import "TIViewRules.h"
#import "BridgeConvert.h"
#import "TIFileFormats+Cpp.h"
#include <calcu59/app/CueCardDrawing.hpp>
#include <calcu59/app/CueCardFont.hpp>
#include <calcu59/app/CueCardMarkup.hpp>
#include <calcu59/app/DebugSnapshots.hpp>
#include <calcu59/app/DebugText.hpp>
#include <calcu59/app/TIChrome.hpp>
#include <calcu59/app/LedGeometry.hpp>
#include <calcu59/app/ModuleImage.hpp>
#include <calcu59/core/PC100CPaper.hpp>
#include <calcu59/app/RomHeatmap.hpp>


@interface TICueCardDrawItem ()
@property (nonatomic, readwrite) TICueCardDrawKind kind;
@property (nonatomic, readwrite) uint32_t color;
@property (nonatomic, readwrite) CGFloat alpha;
@property (nonatomic, readwrite, copy) NSString *text;
@property (nonatomic, readwrite) CGPoint origin;
@property (nonatomic, readwrite) CGFloat size, scaleX;
@property (nonatomic, readwrite) CGFloat lineWidth;
@property (nonatomic, strong) id shape;   // CGPath
@end
@implementation TICueCardDrawItem
- (CGPathRef)path { return (__bridge CGPathRef)_shape; }
@end

static id cardPath(const cu59::CueCardDrawItem& i) {
    CGMutablePathRef path = CGPathCreateMutable();
    if (i.kind == cu59::CueCardDrawItem::Kind::Rect) {
        const CGFloat r = i.x + i.w, b = i.y + i.h;
        CGPathMoveToPoint(path, nullptr, i.x, b);
        CGPathAddArcToPoint(path, nullptr, i.x, i.y, r, i.y, i.radiusLeft);
        CGPathAddArcToPoint(path, nullptr, r, i.y, r, b, i.radiusRight);
        CGPathAddLineToPoint(path, nullptr, r, b);
        CGPathCloseSubpath(path);
        return CFBridgingRelease(path);
    }
    bool first = true;
    for (const auto& p : i.points) {
        if (first) CGPathMoveToPoint(path, nullptr, p.x, p.y);
        else CGPathAddLineToPoint(path, nullptr, p.x, p.y);
        first = false;
    }
    if (!first && (i.closed || i.kind == cu59::CueCardDrawItem::Kind::Polygon)) CGPathCloseSubpath(path);
    return CFBridgingRelease(path);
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

@interface TIDebugHeaderButton ()
@property (nonatomic, readwrite, copy) NSString *buttonID;
@property (nonatomic, readwrite, copy) NSString *label;
@property (nonatomic, readwrite, copy) NSString *narrowLabel;
@property (nonatomic, readwrite) uint32_t colour;
@end
@implementation TIDebugHeaderButton
@end

@implementation TIViewRules

+ (NSArray<TICueCardDrawItem *> *)cueCardDrawing:(TICueCard *)card width:(CGFloat)width height:(CGFloat)height
                                       litCorner:(NSNumber *)litCorner {
    using Kind = cu59::CueCardDrawItem::Kind;
    const std::optional<int> lit = litCorner ? std::optional<int>(litCorner.intValue) : std::nullopt;
    NSMutableArray* out = [NSMutableArray array];
    for (const auto& i : cu59::cueCardDrawing(CueCardFrom(card), width, height, lit)) {
        TICueCardDrawItem* t = [[TICueCardDrawItem alloc] init];
        t.kind = i.kind == Kind::Text ? TICueCardDrawText
               : i.kind == Kind::Line ? TICueCardDrawLine
               : i.kind == Kind::Rect ? TICueCardDrawRect : TICueCardDrawPolygon;
        t.color = i.color;
        t.alpha = i.alpha;
        t.text = ns(i.text);
        t.origin = CGPointMake(i.x, i.y);
        t.size = i.size;
        t.scaleX = i.scaleX;
        t.lineWidth = i.width;
        t.shape = cardPath(i);
        [out addObject:t];
    }
    return out;
}

+ (NSString *)cueCardPlainText:(NSString *)text { return ns(cu59::cueCardPlainText(cpp(text))); }
+ (NSString *)cueCardFontName { return ns(cu59::kCueCardFontPostScript); }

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
