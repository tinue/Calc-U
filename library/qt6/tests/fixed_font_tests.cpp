#include "TestHarness.hpp"
#include "qt6/FixedFont.hpp"
#include <QFontDatabase>
#include <QFontInfo>
#include <QGuiApplication>
#include <QLabel>
#include <cmath>

// The fixed-width font is the bundled JetBrains Mono NL on every platform
// (the offscreen one of the tests too), really fixed-width (what the font
// reports, not a flag set on the request), sized from the application's font
// in pixels; a stylesheet that names it gets that family.

using calcu::qt6::fixedFontCss;
using calcu::qt6::fixedFont;
using calcu::qt6::fixedFontFamily;

TEST(fixed_font_is_the_bundled_one) {
    CHECK(fixedFontFamily() == QStringLiteral("JetBrains Mono NL"));
    CHECK(fixedFont().family() == fixedFontFamily());
    CHECK(QFontDatabase::hasFamily(fixedFont().family()));
    const QFontInfo info(fixedFont());
    CHECK(info.family() == fixedFontFamily());
    CHECK(info.fixedPitch());
    QFont bold = fixedFont();
    bold.setBold(true);
    CHECK(QFontInfo(bold).bold());
}

TEST(fixed_font_size_follows_the_application_font) {
    const int textPx = QFontInfo(QGuiApplication::font()).pixelSize();
    CHECK(fixedFont().pixelSize() == std::max(1, static_cast<int>(std::lround(textPx * 11.0 / 13.0))));
}

TEST(fixed_font_in_a_stylesheet) {
    CHECK(fixedFontCss(11) == QStringLiteral("font: 11px \"") + fixedFont().family() + QStringLiteral("\";"));
    CHECK(fixedFontCss(9, true) == QStringLiteral("font: bold 9px \"") + fixedFont().family() + QStringLiteral("\";"));
    QLabel label(QStringLiteral("SCOM"));
    label.setStyleSheet(QStringLiteral("QLabel { ") + fixedFontCss(11) + QStringLiteral(" }"));
    label.ensurePolished();
    CHECK(label.font().family() == fixedFont().family());
    CHECK(label.font().pixelSize() == 11 && !label.font().bold());
    QLabel head(QStringLiteral("SCOM"));
    head.setStyleSheet(QStringLiteral("QLabel { ") + fixedFontCss(9, true) + QStringLiteral(" }"));
    head.ensurePolished();
    CHECK(head.font().family() == fixedFont().family());
    CHECK(head.font().pixelSize() == 9 && head.font().bold());
}
