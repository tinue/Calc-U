#include "qt6/FixedFont.hpp"

#include <QFontDatabase>
#include <QFontInfo>
#include <QGuiApplication>
#include <QtGlobal>
#include <cmath>

namespace calcu::qt6 {

namespace {

// Both cuts registered; the family of the first. Empty when neither loads.
QString registerBundled() {
    QString family;
    for (const char* file : {":/calcu/fonts/JetBrainsMonoNL-Regular.ttf", ":/calcu/fonts/JetBrainsMonoNL-Bold.ttf"}) {
        const int id = QFontDatabase::addApplicationFont(QString::fromLatin1(file));
        const QStringList families = id < 0 ? QStringList() : QFontDatabase::applicationFontFamilies(id);
        if (families.isEmpty()) {
            qWarning("fixed font: the bundled %s does not load", file);
            continue;
        }
        if (family.isEmpty()) family = families.first();
    }
    return family;
}

// Without the bundled font: the platform's fixed font when it truly is one,
// else whatever the platform offers for a monospace hint.
QFont platformFixed() {
    QFont f = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    if (QFontInfo(f).fixedPitch()) return f;
    qWarning("fixed font: the platform's \"%s\" is not fixed-width", qPrintable(f.family()));
    QFont hinted;
    hinted.setStyleHint(QFont::Monospace);
    hinted.setFamily(hinted.defaultFamily());
    return hinted;
}

} // namespace

QString fixedFontFamily() {
    static const QString family = registerBundled();
    return family;
}

const QFont& fixedFont() {
    static const QFont font = [] {
        QFont f;
        const QString family = fixedFontFamily();
        if (family.isEmpty()) {
            f = platformFixed();
        } else {
            f = QFont(family);
            f.setStyleHint(QFont::Monospace);
        }
        f.setFixedPitch(true);
        const int textPx = QFontInfo(QGuiApplication::font()).pixelSize();
        f.setPixelSize(std::max(1, static_cast<int>(std::lround(textPx * 11.0 / 13.0))));
        return f;
    }();
    return font;
}

QString fixedFontCss(int px, bool bold) {
    return QStringLiteral("font: %1%2px \"%3\";").arg(bold ? QStringLiteral("bold ") : QString()).arg(px).arg(fixedFont().family());
}

} // namespace calcu::qt6
