#include "theme/MonumentTheme.h"

#include <QLinearGradient>
#include <QPainterPath>
#include <QPen>
#include <QRadialGradient>

#include <algorithm>
#include <cmath>

namespace nonetgrid {
namespace MonumentTheme {
namespace {

QColor mixColor(const QColor &a, const QColor &b, qreal t)
{
    const qreal u = 1.0 - t;
    return QColor(
        static_cast<int>(a.red() * u + b.red() * t),
        static_cast<int>(a.green() * u + b.green() * t),
        static_cast<int>(a.blue() * u + b.blue() * t),
        static_cast<int>(a.alpha() * u + b.alpha() * t));
}

}  // namespace

ChapterPalette coverPalette()
{
    return {
        kWarmWhite,                   // bgTop: #FAF7F3
        QColor(246, 234, 232),        // bgMid: delicate peach-ivory veil
        QColor(227, 224, 240),        // bgBottom: quiet mist violet horizon

        QColor(253, 250, 246),        // blockTop: luminous warm white
        kSoftPeach,                   // blockLeft: #F3DCD8
        QColor(186, 182, 214),        // blockRight: soft shadowed mist violet
        QColor(63, 64, 87, 38),       // blockOutline

        kAccentViolet,                // accent: #827AA8
        kMistViolet,                  // accentSoft: #D9D6EE
        QColor(102, 95, 138),         // accentDeep
        kWarmGold,                    // warmGold: #C5A36B
        QColor(248, 224, 174),        // warmGlow

        QColor(255, 253, 250, 218),   // surface
        QColor(130, 122, 168, 46),    // hairline
        kInkDark,                     // inkPrimary: #3F4057
        kInkMuted                     // inkMuted
    };
}

ChapterPalette paletteFor(Difficulty difficulty)
{
    switch (difficulty) {
    case Difficulty::Easy:
        return {
            kWarmWhite,
            QColor(238, 246, 244),
            QColor(209, 228, 224),

            QColor(253, 254, 252),
            kCeladonTeal,                 // #BFDAD5
            QColor(145, 182, 176),
            QColor(63, 64, 87, 36),

            QColor(96, 148, 140),         // serene celadon accent
            kCeladonTeal,
            QColor(72, 118, 112),
            kWarmGold,
            QColor(248, 224, 174),

            QColor(254, 253, 251, 224),
            QColor(96, 148, 140, 48),
            kInkDark,
            kInkMuted
        };
    case Difficulty::Medium:
        return {
            kWarmWhite,
            QColor(241, 241, 249),
            QColor(218, 220, 239),

            QColor(253, 252, 255),
            QColor(212, 216, 238),
            QColor(162, 168, 204),
            QColor(63, 64, 87, 36),

            QColor(116, 124, 172),        // calm slate-periwinkle
            QColor(216, 220, 242),
            QColor(88, 96, 142),
            kWarmGold,
            QColor(248, 224, 174),

            QColor(254, 253, 252, 224),
            QColor(116, 124, 172, 48),
            kInkDark,
            kInkMuted
        };
    case Difficulty::Hard:
        return {
            kWarmWhite,
            QColor(244, 241, 250),
            kMistViolet,                  // #D9D6EE

            QColor(253, 251, 255),
            kMistViolet,
            QColor(174, 168, 206),
            QColor(63, 64, 87, 36),

            kAccentViolet,                // #827AA8
            kMistViolet,
            QColor(98, 90, 136),
            kWarmGold,
            QColor(248, 224, 174),

            QColor(254, 253, 252, 224),
            QColor(130, 122, 168, 48),
            kInkDark,
            kInkMuted
        };
    case Difficulty::Master:
        return {
            kWarmWhite,
            QColor(248, 236, 232),
            kSoftPeach,                   // #F3DCD8

            QColor(255, 252, 248),
            kSoftPeach,
            QColor(204, 168, 164),
            QColor(63, 64, 87, 36),

            QColor(178, 122, 118),        // muted terracotta rose
            kSoftPeach,
            QColor(140, 92, 92),
            kWarmGold,
            QColor(250, 226, 172),

            QColor(255, 253, 250, 224),
            QColor(178, 122, 118, 48),
            kInkDark,
            kInkMuted
        };
    }
    return coverPalette();
}

ChapterPalette lerpPalette(const ChapterPalette &a, const ChapterPalette &b, qreal t)
{
    const qreal k = std::clamp(t, 0.0, 1.0);
    return {
        mixColor(a.bgTop, b.bgTop, k),
        mixColor(a.bgMid, b.bgMid, k),
        mixColor(a.bgBottom, b.bgBottom, k),
        mixColor(a.blockTop, b.blockTop, k),
        mixColor(a.blockLeft, b.blockLeft, k),
        mixColor(a.blockRight, b.blockRight, k),
        mixColor(a.blockOutline, b.blockOutline, k),
        mixColor(a.accent, b.accent, k),
        mixColor(a.accentSoft, b.accentSoft, k),
        mixColor(a.accentDeep, b.accentDeep, k),
        mixColor(a.warmGold, b.warmGold, k),
        mixColor(a.warmGlow, b.warmGlow, k),
        mixColor(a.surface, b.surface, k),
        mixColor(a.hairline, b.hairline, k),
        mixColor(a.inkPrimary, b.inkPrimary, k),
        mixColor(a.inkMuted, b.inkMuted, k)
    };
}

QString formatDuration(int totalSeconds)
{
    const int clamped = qMax(0, totalSeconds);
    return QStringLiteral("%1:%2")
        .arg(clamped / 60, 2, 10, QLatin1Char('0'))
        .arg(clamped % 60, 2, 10, QLatin1Char('0'));
}

QFont uiFont(int pixelSize, QFont::Weight weight)
{
    QFont font(QStringLiteral("Microsoft YaHei UI"));
    font.setPixelSize(pixelSize);
    font.setWeight(weight);
    font.setStyleStrategy(QFont::PreferAntialias);
    return font;
}

QFont serifDisplayFont(int pixelSize, QFont::Weight weight)
{
    QFont font(QStringLiteral("Georgia"));
    font.setPixelSize(pixelSize);
    font.setWeight(weight);
    font.setStyleStrategy(QFont::PreferAntialias);
    return font;
}

QFont tabularFont(int pixelSize, QFont::Weight weight)
{
    QFont font(QStringLiteral("Segoe UI"));
    font.setPixelSize(pixelSize);
    font.setWeight(weight);
    font.setStyleStrategy(QFont::PreferAntialias);
    return font;
}

void drawIsoPrism(QPainter &painter, const QPointF &topCorner, qreal halfW, qreal halfH,
                  qreal height, const QColor &topCol, const QColor &leftCol,
                  const QColor &rightCol, const QColor &outlineCol)
{
    const QPointF pTop(topCorner.x(), topCorner.y());
    const QPointF pRight(topCorner.x() + halfW, topCorner.y() + halfH);
    const QPointF pBottom(topCorner.x(), topCorner.y() + halfH * 2.0);
    const QPointF pLeft(topCorner.x() - halfW, topCorner.y() + halfH);

    const QPointF bLeft(pLeft.x(), pLeft.y() + height);
    const QPointF bBottom(pBottom.x(), pBottom.y() + height);
    const QPointF bRight(pRight.x(), pRight.y() + height);

    painter.save();
    painter.setPen(Qt::NoPen);

    QPolygonF topFace;
    topFace << pTop << pRight << pBottom << pLeft;
    painter.setBrush(topCol);
    painter.drawPolygon(topFace);

    QPolygonF leftFace;
    leftFace << pLeft << pBottom << bBottom << bLeft;
    painter.setBrush(leftCol);
    painter.drawPolygon(leftFace);

    QPolygonF rightFace;
    rightFace << pBottom << pRight << bRight << bBottom;
    painter.setBrush(rightCol);
    painter.drawPolygon(rightFace);

    if (outlineCol.alpha() > 0) {
        QPen pen(outlineCol, 0.85, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
        painter.setPen(pen);
        painter.setBrush(Qt::NoBrush);
        QPolygonF outer;
        outer << pTop << pRight << bRight << bBottom << bLeft << pLeft;
        painter.drawPolygon(outer);

        QColor innerEdge = outlineCol;
        innerEdge.setAlpha(outlineCol.alpha() * 2 / 3);
        painter.setPen(QPen(innerEdge, 0.65));
        painter.drawLine(pLeft, pBottom);
        painter.drawLine(pBottom, pRight);
        painter.drawLine(pBottom, bBottom);
    }

    painter.restore();
}

void drawIsoStairFlight(QPainter &painter, const QPointF &startTop, int steps,
                        qreal stepW, qreal stepH, qreal stepRise, bool ascendingRight,
                        const QColor &topCol, const QColor &leftCol, const QColor &rightCol,
                        const QColor &outlineCol)
{
    if (steps <= 0)
        return;

    // Draw from highest/backmost step to lowest/frontmost step so painter's algorithm occludes cleanly
    const qreal dirX = ascendingRight ? 1.0 : -1.0;
    for (int i = steps - 1; i >= 0; --i) {
        const QPointF pos(startTop.x() + dirX * i * (stepW * 0.65),
                          startTop.y() - i * (stepRise + stepH * 0.45));
        const qreal pillarH = stepRise * 1.45;
        drawIsoPrism(painter, pos, stepW, stepH, pillarH, topCol, leftCol, rightCol, outlineCol);
    }
}

void drawArchOpening(QPainter &painter, const QRectF &bounds, const QColor &fillColor)
{
    painter.save();
    painter.setPen(Qt::NoPen);
    painter.setBrush(fillColor);

    const qreal r = bounds.width() * 0.5;
    QPainterPath arch;
    arch.moveTo(bounds.left(), bounds.bottom());
    arch.lineTo(bounds.left(), bounds.top() + r);
    arch.arcTo(QRectF(bounds.left(), bounds.top(), bounds.width(), bounds.width()), 180.0, -180.0);
    arch.lineTo(bounds.right(), bounds.bottom());
    arch.closeSubpath();
    painter.drawPath(arch);
    painter.restore();
}

void drawInteractivePortal(QPainter &painter, const QRectF &bounds,
                           const QColor &frameColor, const QColor &doorColor,
                           qreal glowIntensity, qreal doorOpenProgress)
{
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing);

    const qreal glow = std::clamp(glowIntensity, 0.0, 1.0);
    const qreal open = std::clamp(doorOpenProgress, 0.0, 1.0);
    const qreal r = bounds.width() * 0.5;

    QPainterPath arch;
    arch.moveTo(bounds.left(), bounds.bottom());
    arch.lineTo(bounds.left(), bounds.top() + r);
    arch.arcTo(QRectF(bounds.left(), bounds.top(), bounds.width(), bounds.width()), 180.0, -180.0);
    arch.lineTo(bounds.right(), bounds.bottom());
    arch.closeSubpath();

    // Subtle warm golden spill outside the portal when glowing or opening
    const qreal lightStrength = qMax(glow * 0.72, open);
    if (lightStrength > 0.01) {
        QRadialGradient spill(QPointF(bounds.center().x(), bounds.bottom() - bounds.height() * 0.25),
                              bounds.width() * 1.65);
        spill.setColorAt(0.0, QColor(246, 214, 148, static_cast<int>(120 * lightStrength)));
        spill.setColorAt(0.55, QColor(197, 163, 107, static_cast<int>(42 * lightStrength)));
        spill.setColorAt(1.0, QColor(197, 163, 107, 0));
        painter.setPen(Qt::NoPen);
        painter.setBrush(spill);
        painter.drawEllipse(QPointF(bounds.center().x(), bounds.bottom() - bounds.height() * 0.2),
                            bounds.width() * 1.65, bounds.height() * 0.85);
    }

    // Clip interior of arch
    painter.save();
    painter.setClipPath(arch);

    // Interior sanctuary light (dark plum at rest, warm radiant gold when lit/open)
    QLinearGradient innerGrad(bounds.topLeft(), bounds.bottomLeft());
    const QColor restTop(76, 74, 104);
    const QColor restBot(58, 56, 84);
    const QColor litTop(252, 236, 194);
    const QColor litBot(226, 186, 118);
    innerGrad.setColorAt(0.0, mixColor(restTop, litTop, lightStrength));
    innerGrad.setColorAt(1.0, mixColor(restBot, litBot, lightStrength));
    painter.fillRect(bounds, innerGrad);

    // Double door leaves sliding/parting outward as doorOpenProgress -> 1
    const qreal halfW = bounds.width() * 0.5;
    const qreal leafW = halfW * (1.0 - open * 0.88);
    if (leafW > 0.6) {
        QColor leftLeaf = doorColor;
        QColor rightLeaf = doorColor.darker(106);
        painter.setPen(Qt::NoPen);
        painter.setBrush(leftLeaf);
        painter.drawRect(QRectF(bounds.left(), bounds.top(), leafW, bounds.height()));
        painter.setBrush(rightLeaf);
        painter.drawRect(QRectF(bounds.right() - leafW, bounds.top(), leafW, bounds.height()));

        // Thin vertical seam glowing warmly when hovered before opening
        if (open < 0.08) {
            QColor seam = mixColor(QColor(63, 64, 87, 90), QColor(252, 232, 182, 235), glow);
            painter.setPen(QPen(seam, 1.0 + glow * 0.9));
            painter.drawLine(QPointF(bounds.center().x(), bounds.top() + 3),
                             QPointF(bounds.center().x(), bounds.bottom()));
        }
    }
    painter.restore();

    // Crisp architectural arch frame outline
    painter.setPen(QPen(frameColor, 1.1));
    painter.setBrush(Qt::NoBrush);
    painter.drawPath(arch);

    painter.restore();
}

void drawWindowSlot(QPainter &painter, const QRectF &bounds, bool lit, const QColor &frameColor)
{
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing);

    const qreal r = bounds.width() * 0.5;
    QPainterPath win;
    win.moveTo(bounds.left(), bounds.bottom());
    win.lineTo(bounds.left(), bounds.top() + r);
    win.arcTo(QRectF(bounds.left(), bounds.top(), bounds.width(), bounds.width()), 180.0, -180.0);
    win.lineTo(bounds.right(), bounds.bottom());
    win.closeSubpath();

    if (lit) {
        // Gentle restrained warm gold window glow
        QRadialGradient halo(bounds.center(), bounds.width() * 1.45);
        halo.setColorAt(0.0, QColor(246, 214, 146, 115));
        halo.setColorAt(1.0, QColor(197, 163, 107, 0));
        painter.setPen(Qt::NoPen);
        painter.setBrush(halo);
        painter.drawEllipse(bounds.center(), bounds.width() * 1.45, bounds.height() * 1.15);

        QLinearGradient fill(bounds.topLeft(), bounds.bottomLeft());
        fill.setColorAt(0.0, QColor(252, 238, 198));
        fill.setColorAt(1.0, kWarmGold);
        painter.setBrush(fill);
        painter.setPen(QPen(QColor(172, 134, 78, 165), 0.85));
        painter.drawPath(win);
    } else {
        painter.setBrush(QColor(106, 104, 136, 125));
        painter.setPen(QPen(frameColor, 0.8));
        painter.drawPath(win);
    }

    painter.restore();
}

void drawIdaSilhouette(QPainter &painter, const QPointF &feetCenter, qreal height,
                       const QColor &cloakColor, const QColor &accentColor)
{
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing);

    const qreal x = feetCenter.x();
    const qreal y = feetCenter.y();
    const qreal legH = height * 0.16;
    const qreal cloakH = height * 0.50;
    const qreal hatH = height * 0.24;
    const qreal headR = height * 0.105;

    painter.setPen(QPen(kInkDark, qMax(1.0, height * 0.042), Qt::SolidLine, Qt::RoundCap));
    painter.drawLine(QPointF(x - height * 0.05, y - legH), QPointF(x - height * 0.05, y));
    painter.drawLine(QPointF(x + height * 0.05, y - legH), QPointF(x + height * 0.05, y));

    const qreal cloakBaseY = y - legH;
    const qreal cloakTopY = cloakBaseY - cloakH;
    QPolygonF cloak;
    cloak << QPointF(x, cloakTopY)
          << QPointF(x + height * 0.19, cloakBaseY)
          << QPointF(x - height * 0.19, cloakBaseY);
    painter.setPen(QPen(QColor(63, 64, 87, 78), 0.75, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter.setBrush(cloakColor);
    painter.drawPolygon(cloak);

    painter.setPen(QPen(accentColor, qMax(0.9, height * 0.03)));
    painter.drawLine(QPointF(x - height * 0.16, cloakBaseY - 0.8),
                     QPointF(x + height * 0.16, cloakBaseY - 0.8));

    const QPointF headCenter(x, cloakTopY - headR * 0.72);
    painter.setPen(QPen(QColor(63, 64, 87, 72), 0.7));
    painter.setBrush(cloakColor);
    painter.drawEllipse(headCenter, headR, headR);

    QPolygonF hat;
    hat << QPointF(x, headCenter.y() - hatH - headR * 0.35)
        << QPointF(x + headR * 1.12, headCenter.y() - headR * 0.2)
        << QPointF(x - headR * 1.12, headCenter.y() - headR * 0.2);
    painter.drawPolygon(hat);
    painter.restore();
}

void drawSacredDiamond(QPainter &painter, const QPointF &center, qreal radius,
                       const QColor &lightCol, const QColor &darkCol)
{
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);

    const QPointF top(center.x(), center.y() - radius);
    const QPointF right(center.x() + radius * 0.68, center.y());
    const QPointF bottom(center.x(), center.y() + radius);
    const QPointF left(center.x() - radius * 0.68, center.y());

    QPolygonF leftHalf;
    leftHalf << top << center << bottom << left;
    painter.setBrush(lightCol);
    painter.drawPolygon(leftHalf);

    QPolygonF rightHalf;
    rightHalf << top << right << bottom << center;
    painter.setBrush(darkCol);
    painter.drawPolygon(rightHalf);
    painter.restore();
}

void drawSoftShadow(QPainter &painter, const QRectF &rect, qreal radius,
                    const QColor &tint, qreal spread, qreal yOffset)
{
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);

    constexpr int steps = 3;
    for (int i = steps; i >= 1; --i) {
        const qreal frac = static_cast<qreal>(i) / steps;
        const qreal grow = spread * frac;
        QColor c = tint;
        c.setAlpha(static_cast<int>(13 * (1.0 - frac * 0.68)));
        painter.setBrush(c);
        painter.drawRoundedRect(
            rect.adjusted(-grow * 0.45, -grow * 0.15 + yOffset * frac,
                          grow * 0.45, grow * 0.45 + yOffset * frac),
            radius + grow * 0.3, radius + grow * 0.3);
    }
    painter.restore();
}

void drawAiryPanel(QPainter &painter, const QRectF &rect, qreal radius,
                   const ChapterPalette &pal, qreal hoverFactor,
                   bool selected, qreal opacityScale)
{
    if (rect.width() <= 4 || rect.height() <= 4)
        return;

    painter.save();
    painter.setRenderHint(QPainter::Antialiasing);

    const qreal h = std::clamp(hoverFactor, 0.0, 1.0);
    const qreal lift = selected ? 1.8 : (1.5 * h);
    const QRectF panel = rect.translated(0, -lift);

    drawSoftShadow(painter, panel, radius, kInkDark, 8.0 + 4.0 * h, 3.0 + 2.0 * h);

    QColor bg = pal.surface;
    bg.setAlpha(static_cast<int>(qMin(250.0, (bg.alpha() + 24.0 * h + (selected ? 18.0 : 0.0)) * opacityScale)));
    painter.setBrush(bg);

    QColor border = selected ? pal.accent : mixColor(pal.hairline, pal.accent, 0.50 * h);
    border.setAlpha(selected ? 175 : static_cast<int>(76 + 74 * h));
    painter.setPen(QPen(border, selected ? 1.35 : 0.95));
    painter.drawRoundedRect(panel, radius, radius);

    painter.restore();
}

void drawArchitecturalDivider(QPainter &painter, const QRectF &rect, const QColor &color)
{
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing);
    const qreal cy = rect.center().y();
    const qreal cx = rect.center().x();
    const qreal d = 3.2;

    QColor lineCol = color;
    lineCol.setAlpha(85);
    painter.setPen(QPen(lineCol, 0.85));
    painter.drawLine(QPointF(rect.left(), cy), QPointF(cx - d * 2.5, cy));
    painter.drawLine(QPointF(cx + d * 2.5, cy), QPointF(rect.right(), cy));

    QPolygonF diamond;
    diamond << QPointF(cx, cy - d)
            << QPointF(cx + d, cy)
            << QPointF(cx, cy + d)
            << QPointF(cx - d, cy);
    painter.setPen(Qt::NoPen);
    painter.setBrush(color);
    painter.drawPolygon(diamond);
    painter.restore();
}

void drawIcon(QPainter &painter, MonumentIcon icon, const QRectF &bounds,
              const QColor &color, qreal strokeWidth)
{
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing);

    const QPointF c = bounds.center();
    const qreal s = qMin(bounds.width(), bounds.height()) * 0.5;
    QPen pen(color, strokeWidth, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    painter.setPen(pen);
    painter.setBrush(Qt::NoBrush);

    switch (icon) {
    case MonumentIcon::Back: {
        QPainterPath p;
        p.moveTo(c.x() + s * 0.22, c.y() - s * 0.48);
        p.lineTo(c.x() - s * 0.26, c.y());
        p.lineTo(c.x() + s * 0.22, c.y() + s * 0.48);
        painter.drawPath(p);
        break;
    }
    case MonumentIcon::Forward: {
        QPainterPath p;
        p.moveTo(c.x() - s * 0.20, c.y() - s * 0.44);
        p.lineTo(c.x() + s * 0.26, c.y());
        p.lineTo(c.x() - s * 0.20, c.y() + s * 0.44);
        painter.drawPath(p);
        break;
    }
    case MonumentIcon::Play: {
        QPainterPath p;
        p.moveTo(c.x() - s * 0.28, c.y() - s * 0.42);
        p.lineTo(c.x() + s * 0.46, c.y());
        p.lineTo(c.x() - s * 0.28, c.y() + s * 0.42);
        p.closeSubpath();
        painter.setPen(Qt::NoPen);
        painter.setBrush(color);
        painter.drawPath(p);
        break;
    }
    case MonumentIcon::Book: {
        QPainterPath leftPage;
        leftPage.moveTo(c.x(), c.y() - s * 0.34);
        leftPage.quadTo(c.x() - s * 0.34, c.y() - s * 0.48, c.x() - s * 0.62, c.y() - s * 0.34);
        leftPage.lineTo(c.x() - s * 0.62, c.y() + s * 0.38);
        leftPage.quadTo(c.x() - s * 0.34, c.y() + s * 0.25, c.x(), c.y() + s * 0.40);
        leftPage.closeSubpath();

        QPainterPath rightPage;
        rightPage.moveTo(c.x(), c.y() - s * 0.34);
        rightPage.quadTo(c.x() + s * 0.34, c.y() - s * 0.48, c.x() + s * 0.62, c.y() - s * 0.34);
        rightPage.lineTo(c.x() + s * 0.62, c.y() + s * 0.38);
        rightPage.quadTo(c.x() + s * 0.34, c.y() + s * 0.25, c.x(), c.y() + s * 0.40);
        rightPage.closeSubpath();

        painter.drawPath(leftPage);
        painter.drawPath(rightPage);
        break;
    }
    case MonumentIcon::Gear: {
        const int teeth = 8;
        QPainterPath path;
        const qreal rOuter = s * 0.62;
        const qreal rInner = s * 0.45;
        for (int i = 0; i < teeth * 2; ++i) {
            const qreal angle = i * 3.1415926535 / teeth;
            const qreal r = (i % 2 == 0) ? rOuter : rInner;
            const QPointF pt(c.x() + std::cos(angle) * r, c.y() + std::sin(angle) * r);
            if (i == 0)
                path.moveTo(pt);
            else
                path.lineTo(pt);
        }
        path.closeSubpath();
        painter.drawPath(path);
        painter.drawEllipse(c, s * 0.20, s * 0.20);
        break;
    }
    case MonumentIcon::Undo: {
        QPainterPath arc;
        QRectF r(c.x() - s * 0.48, c.y() - s * 0.30, s * 0.96, s * 0.78);
        arc.arcMoveTo(r, 145);
        arc.arcTo(r, 145, -180);
        painter.drawPath(arc);

        QPainterPath head;
        head.moveTo(c.x() - s * 0.56, c.y() - s * 0.42);
        head.lineTo(c.x() - s * 0.48, c.y() - s * 0.08);
        head.lineTo(c.x() - s * 0.14, c.y() - s * 0.15);
        painter.drawPath(head);
        break;
    }
    case MonumentIcon::Redo: {
        QPainterPath arc;
        QRectF r(c.x() - s * 0.48, c.y() - s * 0.30, s * 0.96, s * 0.78);
        arc.arcMoveTo(r, 35);
        arc.arcTo(r, 35, 180);
        painter.drawPath(arc);

        QPainterPath head;
        head.moveTo(c.x() + s * 0.56, c.y() - s * 0.42);
        head.lineTo(c.x() + s * 0.48, c.y() - s * 0.08);
        head.lineTo(c.x() + s * 0.14, c.y() - s * 0.15);
        painter.drawPath(head);
        break;
    }
    case MonumentIcon::Reset: {
        QPainterPath arc;
        QRectF r(c.x() - s * 0.46, c.y() - s * 0.46, s * 0.92, s * 0.92);
        arc.arcMoveTo(r, 55);
        arc.arcTo(r, 55, 290);
        painter.drawPath(arc);

        QPainterPath head;
        head.moveTo(c.x() + s * 0.12, c.y() - s * 0.56);
        head.lineTo(c.x() + s * 0.38, c.y() - s * 0.38);
        head.lineTo(c.x() + s * 0.10, c.y() - s * 0.20);
        painter.drawPath(head);
        break;
    }
    case MonumentIcon::FillTile: {
        const QRectF tile(c.x() - s * 0.44, c.y() - s * 0.44, s * 0.88, s * 0.88);
        painter.drawRoundedRect(tile, s * 0.22, s * 0.22);
        painter.setPen(Qt::NoPen);
        QColor fill = color;
        fill.setAlpha(60);
        painter.setBrush(fill);
        painter.drawRoundedRect(tile.adjusted(2.2, 2.2, -2.2, -2.2), s * 0.12, s * 0.12);
        break;
    }
    case MonumentIcon::CrossMark: {
        const qreal d = s * 0.40;
        painter.drawLine(QPointF(c.x() - d, c.y() - d), QPointF(c.x() + d, c.y() + d));
        painter.drawLine(QPointF(c.x() + d, c.y() - d), QPointF(c.x() - d, c.y() + d));
        break;
    }
    case MonumentIcon::Lantern: {
        // Minimalist architectural lantern
        // Top hanging ring
        painter.drawArc(QRectF(c.x() - s * 0.18, c.y() - s * 0.72, s * 0.36, s * 0.30), 0, 180 * 16);
        // Roof cap
        painter.drawLine(QPointF(c.x() - s * 0.42, c.y() - s * 0.38),
                         QPointF(c.x() + s * 0.42, c.y() - s * 0.38));
        // Lantern body
        const QRectF body(c.x() - s * 0.32, c.y() - s * 0.38, s * 0.64, s * 0.76);
        painter.drawRoundedRect(body, s * 0.16, s * 0.16);
        // Base rim
        painter.drawLine(QPointF(c.x() - s * 0.40, c.y() + s * 0.42),
                         QPointF(c.x() + s * 0.40, c.y() + s * 0.42));
        // Tiny warm flame diamond inside
        drawSacredDiamond(painter, QPointF(c.x(), c.y() + s * 0.01), s * 0.19,
                          kWarmGold.lighter(118), kWarmGold);
        break;
    }
    case MonumentIcon::Diamond: {
        drawSacredDiamond(painter, c, s * 0.56, color.lighter(112), color.darker(114));
        break;
    }
    case MonumentIcon::Check: {
        QPainterPath p;
        p.moveTo(c.x() - s * 0.40, c.y() + s * 0.02);
        p.lineTo(c.x() - s * 0.10, c.y() + s * 0.32);
        p.lineTo(c.x() + s * 0.44, c.y() - s * 0.30);
        painter.drawPath(p);
        break;
    }
    case MonumentIcon::Close: {
        const qreal d = s * 0.36;
        painter.drawLine(QPointF(c.x() - d, c.y() - d), QPointF(c.x() + d, c.y() + d));
        painter.drawLine(QPointF(c.x() + d, c.y() - d), QPointF(c.x() - d, c.y() + d));
        break;
    }
    }

    painter.restore();
}

}  // namespace MonumentTheme
}  // namespace nonetgrid
