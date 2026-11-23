#include "theme/MonumentCursor.h"

#include "theme/MonumentTheme.h"

#include <QGuiApplication>
#include <QHash>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QPolygonF>
#include <QScreen>

#include <algorithm>
#include <cmath>

namespace nonetgrid {
namespace MonumentCursor {
namespace {

qreal targetDpr()
{
    if (QScreen *scr = QGuiApplication::primaryScreen())
        return std::clamp(scr->devicePixelRatio(), 1.0, 2.0);
    return 1.0;
}

void drawSpireBody(QPainter &painter, const QColor &leftFacet, const QColor &rightFacet,
                   const QColor &outlineCol, bool goldGlint, bool interactive)
{
    // Exact sharp tip at (3.0, 2.0) inside a 32x32 logical canvas
    const QPointF tip(3.0, 2.0);
    const QPointF leftWing(5.2, 20.8);
    const QPointF notch(10.6, 15.6);
    const QPointF rightWing(18.6, 14.4);

    // Subtle feathered drop shadow so cursor reads crisply on warm white & dark accents alike
    painter.save();
    painter.translate(1.2, 1.7);
    QPolygonF shadowPoly;
    shadowPoly << tip << leftWing << notch << rightWing;
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(63, 64, 87, 36));
    painter.drawPolygon(shadowPoly);
    painter.translate(0.4, 0.5);
    painter.setBrush(QColor(63, 64, 87, 18));
    painter.drawPolygon(shadowPoly);
    painter.restore();

    // Left sunlit facet (tip -> leftWing -> notch)
    QPolygonF leftPoly;
    leftPoly << tip << leftWing << notch;
    painter.setPen(Qt::NoPen);
    painter.setBrush(leftFacet);
    painter.drawPolygon(leftPoly);

    // Right architectural shaded facet (tip -> notch -> rightWing)
    QPolygonF rightPoly;
    rightPoly << tip << notch << rightWing;
    painter.setBrush(rightFacet);
    painter.drawPolygon(rightPoly);

    // Subtle central architectural ridge line
    QColor ridgeCol = outlineCol;
    ridgeCol.setAlpha(interactive ? 90 : 70);
    painter.setPen(QPen(ridgeCol, 0.75, Qt::SolidLine, Qt::RoundCap));
    painter.drawLine(tip + QPointF(1.2, 2.2), notch);

    // Crisp outer Monument hairline contour
    QPolygonF outerPoly;
    outerPoly << tip << leftWing << notch << rightWing;
    painter.setPen(QPen(outlineCol, 1.15, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter.setBrush(Qt::NoBrush);
    painter.drawPolygon(outerPoly);

    // Delicate golden sacred diamond accent
    if (goldGlint) {
        const QPointF gemCenter = interactive ? QPointF(14.8, 21.0) : QPointF(12.2, 19.2);
        const qreal gemR = interactive ? 3.2 : 2.1;
        if (interactive) {
            // Soft warm-gold aura ring around interactive jewel
            QColor aura = MonumentTheme::kWarmGold;
            aura.setAlpha(75);
            painter.setPen(Qt::NoPen);
            painter.setBrush(aura);
            painter.drawEllipse(gemCenter, gemR + 1.8, gemR + 1.8);
        }
        MonumentTheme::drawSacredDiamond(painter, gemCenter, gemR,
                                         MonumentTheme::kWarmGold.lighter(128),
                                         MonumentTheme::kWarmGold.darker(106));
    }
}

QCursor buildCursor(const QColor &leftFacet, const QColor &rightFacet,
                    bool interactive, int badgeMode, const QColor &badgeAccent)
{
    constexpr int kLogicalSize = 32;
    const qreal dpr = targetDpr();
    const int px = static_cast<int>(std::round(kLogicalSize * dpr));

    QPixmap pm(px, px);
    pm.setDevicePixelRatio(dpr);
    pm.fill(Qt::transparent);

    QPainter painter(&pm);
    painter.setRenderHint(QPainter::Antialiasing, true);

    drawSpireBody(painter, leftFacet, rightFacet, MonumentTheme::kInkDark,
                  badgeMode == 0, interactive);

    // Optional delicate mode nib tucked cleanly below-right of the spire (never hides tip)
    if (badgeMode == 1) {
        // Fill mode: miniature rounded stone tile with ivory rim
        const QRectF tile(17.5, 18.5, 9.5, 9.5);
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(63, 64, 87, 36));
        painter.drawRoundedRect(tile.translated(0.8, 1.0), 2.8, 2.8);

        painter.setPen(QPen(MonumentTheme::kWarmWhite, 1.4));
        painter.setBrush(badgeAccent);
        painter.drawRoundedRect(tile, 2.6, 2.6);

        // Subtle sunlit bevel along top of miniature stone
        painter.setPen(QPen(QColor(255, 255, 255, 130), 0.9));
        painter.drawLine(QPointF(tile.left() + 2.2, tile.top() + 1.5),
                         QPointF(tile.right() - 2.2, tile.top() + 1.5));
    } else if (badgeMode == 2) {
        // Cross mode: delicate ivory disc bearing a crisp architectural ×
        const QPointF c(22.2, 23.2);
        constexpr qreal r = 5.4;
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(63, 64, 87, 36));
        painter.drawEllipse(c + QPointF(0.7, 0.9), r, r);

        QColor rim = badgeAccent;
        rim.setAlpha(190);
        painter.setPen(QPen(rim, 1.1));
        painter.setBrush(MonumentTheme::kWarmWhite);
        painter.drawEllipse(c, r, r);

        painter.setPen(QPen(MonumentTheme::kInkDark, 1.45, Qt::SolidLine, Qt::RoundCap));
        constexpr qreal arm = 2.4;
        painter.drawLine(QPointF(c.x() - arm, c.y() - arm), QPointF(c.x() + arm, c.y() + arm));
        painter.drawLine(QPointF(c.x() + arm, c.y() - arm), QPointF(c.x() - arm, c.y() + arm));
    }

    painter.end();
    return QCursor(pm, 3, 2);
}

}  // namespace

QCursor arrow()
{
    static QCursor s_arrow = buildCursor(MonumentTheme::kWarmWhite,
                                         MonumentTheme::kMistViolet,
                                         false, 0, QColor());
    return s_arrow;
}

QCursor pointer()
{
    static QCursor s_pointer = buildCursor(QColor(255, 253, 249),
                                           MonumentTheme::kAccentViolet.lighter(115),
                                           true, 0, QColor());
    return s_pointer;
}

QCursor boardFill(const QColor &accentColor)
{
    static QHash<QRgb, QCursor> s_cache;
    const QRgb key = accentColor.rgba();
    auto it = s_cache.constFind(key);
    if (it != s_cache.constEnd())
        return it.value();
    QCursor c = buildCursor(MonumentTheme::kWarmWhite,
                            accentColor.lighter(145),
                            false, 1, accentColor);
    s_cache.insert(key, c);
    return c;
}

QCursor boardCross(const QColor &accentColor)
{
    static QHash<QRgb, QCursor> s_cache;
    const QRgb key = accentColor.rgba();
    auto it = s_cache.constFind(key);
    if (it != s_cache.constEnd())
        return it.value();
    QCursor c = buildCursor(MonumentTheme::kWarmWhite,
                            MonumentTheme::kMistViolet,
                            false, 2, accentColor);
    s_cache.insert(key, c);
    return c;
}

}  // namespace MonumentCursor
}  // namespace nonetgrid
