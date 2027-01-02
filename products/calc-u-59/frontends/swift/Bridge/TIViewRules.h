#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#import "TITypes.h"
#import "TIFileFormats.h"

NS_ASSUME_NONNULL_BEGIN

// Swift face of the app/ view rules both frontends follow: a cue card's
// drawing, LED segment geometry, PC-100C paper geometry, heatmap
// colours, program-source decoding and labels, the debug panels' text. The
// drawing stays in SwiftUI; these give it the same shapes and numbers as the
// Qt6 app. Type translation only.

/// The library's view rule for a mobile window (shell::view on
/// cu59::viewInputs): the printer beside the faceplate, and the debugger
/// beside the printer.
typedef struct {
    bool sideBySide;
    bool debugger;
} TIView;

typedef NS_ENUM(NSInteger, TICueCardDrawKind) { TICueCardDrawText, TICueCardDrawLine, TICueCardDrawRect, TICueCardDrawPolygon };

/// One item of a cue card's drawing (cu59::CueCardDrawItem), painted in order.
@interface TICueCardDrawItem : NSObject
@property (nonatomic, readonly) TICueCardDrawKind kind;
@property (nonatomic, readonly) uint32_t color;        ///< 0xRRGGBB
@property (nonatomic, readonly) CGFloat alpha;
@property (nonatomic, readonly, copy) NSString *text;
@property (nonatomic, readonly) CGPoint origin;        ///< a text's start on its baseline
@property (nonatomic, readonly) CGFloat size, scaleX;
@property (nonatomic, readonly) CGFloat lineWidth;
/// The line (closed or open), the rectangle or the polygon.
@property (nonatomic, readonly) CGPathRef path CF_RETURNS_NOT_RETAINED;
@end

/// One digit cell of the LED display (app/LedGeometry.hpp): its shapes in
/// place, the glow's under them, colours and blurs (standard deviations).
@interface TILedGeometry : NSObject
- (CGPathRef)segment:(NSInteger)bit CF_RETURNS_NOT_RETAINED;       ///< A–G = 0–6
- (CGPathRef)segmentGlow:(NSInteger)bit CF_RETURNS_NOT_RETAINED;
- (CGPathRef)decimalPoint CF_RETURNS_NOT_RETAINED;
- (CGPathRef)decimalPointGlow CF_RETURNS_NOT_RETAINED;
@property (nonatomic, readonly) CGFloat activeR, activeG, activeB;
@property (nonatomic, readonly) CGFloat glowR, glowG, glowB;
@property (nonatomic, readonly) CGFloat inactiveR, inactiveG, inactiveB, inactiveAlpha;   ///< alpha 0: not drawn
@property (nonatomic, readonly) CGFloat glowBlur, glowOpacity, bloomBlur;                 ///< bloom 0: none
@end

/// A button of a debug tab's header (cu59::debugHeader), left to right.
@interface TIDebugHeaderButton : NSObject
@property (nonatomic, readonly, copy) NSString *buttonID;   ///< resume, freeze, freeze-on-start, armed, step
@property (nonatomic, readonly, copy) NSString *label;
@property (nonatomic, readonly, copy) NSString *narrowLabel;
@property (nonatomic, readonly) uint32_t colour;            ///< 0xRRGGBB
@end

@interface TIViewRules : NSObject

// ── Cue cards (app/CueCardDrawing.hpp) ────────────────────────────────────
/// The card's drawing on its template artwork; litCorner: 0 left, 1 right, nil none.
+ (NSArray<TICueCardDrawItem *> *)cueCardDrawing:(TICueCard *)card width:(CGFloat)width height:(CGFloat)height
                                       litCorner:(nullable NSNumber *)litCorner;
/// A card's text without its markup, for assistive technology.
+ (NSString *)cueCardPlainText:(NSString *)text;
/// The PostScript name of the cards' bundled font.
@property (class, readonly) NSString *cueCardFontName;
// ── LED (app/LedGeometry.hpp, app/SevenSegment.hpp) ───────────────────
/// style: 0 modernized, 1 classic. Main thread only.
+ (TILedGeometry *)ledGeometry:(NSInteger)style width:(CGFloat)w height:(CGFloat)h;
@property (class, readonly) CGFloat ledBackgroundR, ledBackgroundG, ledBackgroundB;

// ── PC-100C paper (core/PC100CPaper.hpp; the paper panel) ─────────────────
/// The paper's width in the unit (the dot pitch): the 2.5 inch roll, 147.67.
@property (class, readonly) CGFloat printerWidthUnits;
/// A dot's radius, of the dot pitch.
@property (class, readonly) CGFloat printerDotRadiusFraction;
/// The on-screen paper's margins, in points.
@property (class, readonly) CGFloat printerPaperPaddingX;
@property (class, readonly) CGFloat printerPaperPaddingY;

// ── Heatmap (app/RomHeatmap.hpp) ──────────────────────────────────────────
@property (class, readonly) NSInteger heatmapCols;
@property (class, readonly) NSInteger heatmapRows;
+ (uint8_t)heatStep:(uint32_t)count;
/// RGB of a heat step, packed 0xRRGGBB.
+ (uint32_t)heatColor:(uint8_t)step;

// ── Debugger (app/ModuleImage.hpp, app/DebugSnapshots.hpp) ────────────
/// ProgramSource raw value (C++ enumerator order) for a PRG SOURCE flag.
+ (NSInteger)programSourceForFlag:(uint8_t)flag romPC:(uint16_t)romPC;
+ (NSString *)programSourceLabel:(NSInteger)source flag:(uint8_t)flag;

// ── Debug-panel text and colours (app/DebugText.hpp); colours 0xRRGGBB ───
+ (CGFloat)debugPanelFontSize:(CGFloat)width;
/// cu59::debugHeader — the CALCULATOR (cpu NO) or CPU tab's header: its
/// buttons left to right, its title (narrow: the short one).
+ (NSArray<TIDebugHeaderButton *> *)debugHeaderButtons:(BOOL)cpu;
+ (NSString *)debugHeaderTitle:(BOOL)cpu narrow:(BOOL)narrow;
/// cu59::debugHeaderNarrow — short title and labels at this base font size.
+ (BOOL)debugHeaderNarrow:(CGFloat)baseFontSize;
/// shell::view — the view of a window of this size (points, its safe area).
+ (TIView)viewWidth:(CGFloat)width height:(CGFloat)height;
/// shell::paperRowCompact — the paper panel's row this wide: the controls' short
/// labels and the compact gap.
+ (BOOL)paperRowCompact:(CGFloat)rowWidth;
/// cu59::mobileTopMargin — space above a side-by-side layout for a window's top inset.
+ (CGFloat)mobileTopMargin:(CGFloat)topInset;
+ (NSString *)partitionLineProgramRegs:(NSInteger)programRegs dataRegs:(NSInteger)dataRegs;
/// mode: TILiveDebugSnapshot.angleMode (-1 = unknown).
+ (NSString *)angleModeLabel:(NSInteger)mode;
+ (NSString *)registerLine:(NSInteger)num value:(double)value hidden:(BOOL)hidden;
+ (NSString *)hirLine:(NSInteger)n value:(double)value;
+ (NSString *)tRegisterLine:(double)value;
+ (NSString *)xRegisterLine:(double)value raw:(NSString *)raw;
+ (uint32_t)xRegisterColor:(double)value raw:(NSString *)raw;
+ (uint32_t)returnLevelColor:(uint8_t)sourceFlag zeroAddress:(BOOL)zero;
+ (uint32_t)stepHighlightColor:(NSInteger)source;
+ (NSString *)currentStepMarker:(BOOL)frozen;
+ (BOOL)condFlag:(uint16_t)flags;
+ (BOOL)idleFlag:(uint16_t)flags;
/// 16 nibbles, most significant first.
+ (NSString *)registerNibbles:(NSData *)nibbles;
+ (NSString *)hexBin16:(uint16_t)value;
@end

NS_ASSUME_NONNULL_END
