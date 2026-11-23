#pragma once

#include "core/model/Puzzle.h"

#include <QColor>
#include <QFont>
#include <QPainter>
#include <QPointF>
#include <QRectF>
#include <QString>

namespace nonetgrid {

enum class MonumentIcon {
    Back,
    Forward,
    Play,
    Book,
    Gear,
    Undo,
    Redo,
    Reset,
    FillTile,
    CrossMark,
    Lantern,
    Diamond,
    Check,
    Close
};

struct ChapterPalette {
    QColor bgTop;
    QColor bgMid;
    QColor bgBottom;

    QColor blockTop;
    QColor blockLeft;
    QColor blockRight;
    QColor blockOutline;

    QColor accent;
    QColor accentSoft;
    QColor accentDeep;
    QColor warmGold;
    QColor warmGlow;

    QColor surface;
    QColor hairline;
    QColor inkPrimary;
    QColor inkMuted;
};

namespace MonumentTheme {

// Canonical unified warm-pastel architectural palette
inline const QColor kWarmWhite(250, 247, 243);    // #FAF7F3
inline const QColor kSoftPeach(243, 220, 216);    // #F3DCD8
inline const QColor kMistViolet(217, 214, 238);   // #D9D6EE
inline const QColor kCeladonTeal(191, 218, 213);  // #BFDAD5
inline const QColor kAccentViolet(130, 122, 168); // #827AA8
inline const QColor kInkDark(63, 64, 87);         // #3F4057
inline const QColor kInkMuted(126, 125, 148);     // #7E7D94
inline const QColor kWarmGold(197, 163, 107);     // #C5A36B

ChapterPalette coverPalette();
ChapterPalette paletteFor(Difficulty difficulty);
ChapterPalette lerpPalette(const ChapterPalette &a, const ChapterPalette &b, qreal t);

QString formatDuration(int totalSeconds);

QFont uiFont(int pixelSize, QFont::Weight weight = QFont::Normal);
QFont serifDisplayFont(int pixelSize, QFont::Weight weight = QFont::Normal);
QFont tabularFont(int pixelSize, QFont::Weight weight = QFont::DemiBold);

void drawIsoPrism(QPainter &painter, const QPointF &topCorner, qreal halfW, qreal halfH,
                  qreal height, const QColor &topCol, const QColor &leftCol,
                  const QColor &rightCol, const QColor &outlineCol = QColor(63, 64, 87, 34));

void drawIsoStairFlight(QPainter &painter, const QPointF &startTop, int steps,
                        qreal stepW, qreal stepH, qreal stepRise, bool ascendingRight,
                        const QColor &topCol, const QColor &leftCol, const QColor &rightCol,
                        const QColor &outlineCol = QColor(63, 64, 87, 32));

void drawArchOpening(QPainter &painter, const QRectF &bounds, const QColor &fillColor);

void drawInteractivePortal(QPainter &painter, const QRectF &bounds,
                           const QColor &frameColor, const QColor &doorColor,
                           qreal glowIntensity, qreal doorOpenProgress);

void drawWindowSlot(QPainter &painter, const QRectF &bounds, bool lit,
                    const QColor &frameColor);

void drawIdaSilhouette(QPainter &painter, const QPointF &feetCenter, qreal height,
                       const QColor &cloakColor, const QColor &accentColor);

void drawSacredDiamond(QPainter &painter, const QPointF &center, qreal radius,
                       const QColor &lightCol, const QColor &darkCol);

void drawSoftShadow(QPainter &painter, const QRectF &rect, qreal radius,
                    const QColor &tint, qreal spread = 10.0, qreal yOffset = 4.0);

void drawAiryPanel(QPainter &painter, const QRectF &rect, qreal radius,
                   const ChapterPalette &pal, qreal hoverFactor = 0.0,
                   bool selected = false, qreal opacityScale = 1.0);

void drawArchitecturalDivider(QPainter &painter, const QRectF &rect, const QColor &color);

void drawIcon(QPainter &painter, MonumentIcon icon, const QRectF &bounds,
              const QColor &color, qreal strokeWidth = 1.65);

}  // namespace MonumentTheme
}  // namespace nonetgrid
