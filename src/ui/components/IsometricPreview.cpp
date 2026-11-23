#include "ui/components/IsometricPreview.h"

#include <QPainter>
#include <QPainterPath>

#include <algorithm>
#include <cmath>

namespace nonetgrid {
namespace {

qreal easeOutCubic(qreal t)
{
    const qreal u = 1.0 - std::clamp(t, 0.0, 1.0);
    return 1.0 - u * u * u;
}

QColor mixColor(const QColor &a, const QColor &b, qreal t)
{
    const qreal k = std::clamp(t, 0.0, 1.0);
    const qreal u = 1.0 - k;
    return QColor(static_cast<int>(a.red() * u + b.red() * k),
                  static_cast<int>(a.green() * u + b.green() * k),
                  static_cast<int>(a.blue() * u + b.blue() * k),
                  static_cast<int>(a.alpha() * u + b.alpha() * k));
}

}  // namespace

IsometricPreview::IsometricPreview(QWidget *parent)
    : QWidget(parent)
{
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
}

void IsometricPreview::setPuzzle(const Puzzle &puzzle)
{
    m_puzzle = puzzle;
    rebuildCubeSchedule();
    update();
}

void IsometricPreview::rebuildCubeSchedule()
{
    const int n = m_puzzle.size;
    m_cubeStartTimes.fill(0.0, qMax(0, n * n));
    if (n <= 0)
        return;

    struct CellOrder {
        int r;
        int c;
        qreal score;
    };
    QVector<CellOrder> filled;
    filled.reserve(n * n);

    for (int r = 0; r < n; ++r) {
        for (int c = 0; c < n; ++c) {
            if (!m_puzzle.isFilled(r, c))
                continue;
            // Graceful architectural wave from distant back apex sweeping forward,
            // with gentle central-spine lead & micro-stagger so cubes rise individually
            const qreal diag = static_cast<qreal>(r + c);
            const qreal spine = std::abs(r - c) * 0.14;
            const qreal micro = static_cast<qreal>((r * 5 + c * 11) % 7) * 0.03;
            filled.append({r, c, diag + spine + micro});
        }
    }

    std::sort(filled.begin(), filled.end(), [](const CellOrder &a, const CellOrder &b) {
        if (!qFuzzyCompare(a.score, b.score))
            return a.score < b.score;
        return (a.r != b.r) ? (a.r < b.r) : (a.c < b.c);
    });

    const int total = filled.size();
    constexpr qreal kFirstStart = 0.05;
    constexpr qreal kLocalRiseSpan = 0.18;
    constexpr qreal kSpread = 1.0 - kFirstStart - kLocalRiseSpan; // 0.77
    for (int i = 0; i < total; ++i) {
        const qreal frac = (total > 1) ? (static_cast<qreal>(i) / static_cast<qreal>(total - 1)) : 0.0;
        const int idx = filled.at(i).r * n + filled.at(i).c;
        m_cubeStartTimes[idx] = kFirstStart + frac * kSpread;
    }
}

void IsometricPreview::setRevealed(bool revealed)
{
    if (m_revealed == revealed)
        return;
    m_revealed = revealed;
    update();
}

void IsometricPreview::setIsometricMonument(bool isometric)
{
    if (m_isometric == isometric)
        return;
    m_isometric = isometric;
    update();
}

void IsometricPreview::setElevationProgress(qreal progress)
{
    m_elevation = std::clamp(progress, 0.0, 1.0);
    update();
}

QSize IsometricPreview::sizeHint() const
{
    return m_isometric ? QSize(236, 190) : QSize(96, 96);
}

void IsometricPreview::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event)
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);

    const ChapterPalette pal = MonumentTheme::paletteFor(m_puzzle.difficulty);
    const QRectF bounds = rect().adjusted(4, 4, -4, -4);

    if (!m_revealed || m_puzzle.size <= 0) {
        // Hidden mystery silhouette (strictly hides answer before solving!)
        const QRectF archRect(bounds.center().x() - bounds.width() * 0.27,
                              bounds.top() + bounds.height() * 0.14,
                              bounds.width() * 0.54,
                              bounds.height() * 0.72);
        QColor archTint = pal.accentSoft;
        archTint.setAlpha(95);
        MonumentTheme::drawArchOpening(painter, archRect, archTint);

        painter.setPen(QPen(pal.accent, 0.95));
        painter.setBrush(Qt::NoBrush);
        QPainterPath outline;
        outline.moveTo(archRect.left(), archRect.bottom());
        outline.lineTo(archRect.left(), archRect.top() + archRect.width() * 0.5);
        outline.arcTo(QRectF(archRect.left(), archRect.top(), archRect.width(), archRect.width()),
                      180, -180);
        outline.lineTo(archRect.right(), archRect.bottom());
        painter.drawPath(outline);

        MonumentTheme::drawSacredDiamond(painter,
                                         QPointF(bounds.center().x(), bounds.center().y() + 4.0),
                                         bounds.width() * 0.13,
                                         pal.warmGold.lighter(115),
                                         pal.warmGold);
        return;
    }

    if (m_isometric)
        paintIsometricSculpture(painter, bounds, pal);
    else
        paintFlatPreview(painter, bounds, pal);
}

void IsometricPreview::paintFlatPreview(QPainter &painter, const QRectF &bounds,
                                        const ChapterPalette &pal) const
{
    const QRectF inner = bounds.adjusted(4, 4, -4, -4);
    const int n = m_puzzle.size;
    const qreal cell = qMin(inner.width(), inner.height()) / n;
    const qreal ox = inner.center().x() - cell * n / 2.0;
    const qreal oy = inner.center().y() - cell * n / 2.0;

    painter.setPen(Qt::NoPen);
    for (int r = 0; r < n; ++r) {
        for (int c = 0; c < n; ++c) {
            const QRectF tile(ox + c * cell, oy + r * cell, cell, cell);
            if (m_puzzle.isFilled(r, c)) {
                const qreal pad = qMax(0.25, cell * 0.08);
                painter.setBrush(pal.accent);
                painter.drawRoundedRect(tile.adjusted(pad, pad, -pad, -pad),
                                        qMax(1.0, cell * 0.20), qMax(1.0, cell * 0.20));
            } else {
                QColor emptyTile = pal.inkMuted;
                emptyTile.setAlpha(20);
                painter.setBrush(emptyTile);
                painter.drawRoundedRect(tile.adjusted(0.4, 0.4, -0.4, -0.4), 1.0, 1.0);
            }
        }
    }
}

void IsometricPreview::paintIsometricSculpture(QPainter &painter, const QRectF &bounds,
                                               const ChapterPalette &pal) const
{
    const int n = m_puzzle.size;
    if (n <= 0)
        return;

    // Fit n x n isometric diamond cleanly inside bounds with generous headroom for cube extrusion
    const qreal maxHalfSpanW = bounds.width() * 0.44;
    const qreal maxHalfSpanH = bounds.height() * 0.32;
    const qreal halfW = qMin(maxHalfSpanW / n, (maxHalfSpanH * 2.0) / n);
    const qreal halfH = halfW * 0.52;
    const qreal plinthH = qMax(10.0, bounds.height() * 0.09);
    const qreal maxBlockH = qMax(3.6, halfW * 1.42);

    // Subtle initial settle of the architectural plinth slab
    const qreal plinthRise = easeOutCubic(std::clamp(m_elevation / 0.14, 0.0, 1.0));
    const qreal plinthDrop = (1.0 - plinthRise) * 6.0;

    const QPointF originTop(bounds.center().x(),
                            bounds.center().y() - n * halfH - plinthH * 0.10 + plinthDrop);

    // Subtle shadow beneath floating plinth
    QPolygonF shadowDia;
    const qreal padW = halfW * (n + 0.9);
    const qreal padH = halfH * (n + 0.9);
    const QPointF shTop(originTop.x(), originTop.y() + plinthH + 10.0 - halfH * 0.4 - plinthDrop * 0.4);
    shadowDia << shTop
              << QPointF(shTop.x() + padW, shTop.y() + padH)
              << QPointF(shTop.x(), shTop.y() + padH * 2.0)
              << QPointF(shTop.x() - padW, shTop.y() + padH);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(63, 64, 87, static_cast<int>(22 * plinthRise)));
    painter.drawPolygon(shadowDia);

    // Warm ivory architectural plinth slab supporting the relief sculpture
    const QPointF plinthTop(originTop.x(), originTop.y() - halfH * 0.55);
    MonumentTheme::drawIsoPrism(painter, plinthTop,
                                halfW * (n + 0.55), halfH * (n + 0.55), plinthH,
                                pal.blockTop, pal.blockLeft, pal.blockRight,
                                QColor(63, 64, 87, 42));

    // Delicate golden trim line along front two plinth edges
    const QPointF plLeft(plinthTop.x() - halfW * (n + 0.55),
                         plinthTop.y() + halfH * (n + 0.55) + plinthH * 0.55);
    const QPointF plBot(plinthTop.x(),
                        plinthTop.y() + halfH * (n + 0.55) * 2.0 + plinthH * 0.55);
    const QPointF plRight(plinthTop.x() + halfW * (n + 0.55),
                          plinthTop.y() + halfH * (n + 0.55) + plinthH * 0.55);
    painter.setPen(QPen(pal.warmGold, 1.0));
    painter.drawLine(plLeft, plBot);
    painter.drawLine(plBot, plRight);

    // Paint individually rising 3D relief blocks in exact painter's order (r + c ascending: back -> front)
    const QColor baseTop = pal.accent.lighter(118);
    const QColor baseLeft = pal.accent;
    const QColor baseRight = pal.accentDeep;
    const QColor outline = (n <= 10) ? QColor(63, 64, 87, 38) : QColor(63, 64, 87, 22);
    constexpr qreal kLocalRiseSpan = 0.18;

    for (int sum = 0; sum <= 2 * (n - 1); ++sum) {
        for (int r = 0; r < n; ++r) {
            const int c = sum - r;
            if (c < 0 || c >= n || !m_puzzle.isFilled(r, c))
                continue;

            const int idx = r * n + c;
            const qreal startT = (idx < m_cubeStartTimes.size()) ? m_cubeStartTimes.at(idx) : 0.0;
            const qreal localLinear = std::clamp((m_elevation - startT) / kLocalRiseSpan, 0.0, 1.0);

            const QPointF basePos(originTop.x() + (c - r) * halfW,
                                  originTop.y() + (c + r) * halfH);

            // Before this cube's turn: show a recessed pale blueprint tile on the plinth
            if (localLinear <= 0.001) {
                QPolygonF footprint;
                const qreal fw = halfW * 0.86;
                const qreal fh = halfH * 0.86;
                footprint << basePos
                          << QPointF(basePos.x() + fw, basePos.y() + fh)
                          << QPointF(basePos.x(), basePos.y() + fh * 2.0)
                          << QPointF(basePos.x() - fw, basePos.y() + fh);
                QColor ghost = pal.accentSoft;
                ghost.setAlpha(static_cast<int>(76 * plinthRise));
                painter.setPen(Qt::NoPen);
                painter.setBrush(ghost);
                painter.drawPolygon(footprint);
                continue;
            }

            // Smooth, solid architectural extrusion from flush surface up to full sculptural height
            const qreal eased = easeOutCubic(localLinear);
            const qreal curH = std::max(0.8, maxBlockH * eased);
            const qreal alpha = std::clamp(0.82 + 0.18 * (localLinear * 4.0), 0.82, 1.0);

            // Gentle warm-gold sunlit shimmer as each solid stone block locks into place
            qreal sheen = 0.0;
            if (localLinear > 0.45 && localLinear < 1.0) {
                const qreal phase = (localLinear - 0.45) / 0.55;
                sheen = std::sin(phase * 3.14159265358979323846) * 0.28;
            }

            QColor tTop = mixColor(baseTop, pal.warmGold.lighter(135), sheen);
            QColor tLeft = baseLeft;
            QColor tRight = baseRight;
            QColor tOut = outline;
            tTop.setAlpha(static_cast<int>(255 * alpha));
            tLeft.setAlpha(static_cast<int>(255 * alpha));
            tRight.setAlpha(static_cast<int>(255 * alpha));
            tOut.setAlpha(static_cast<int>(outline.alpha() * alpha));

            const QPointF cellTop(basePos.x(), basePos.y() - curH);
            MonumentTheme::drawIsoPrism(painter, cellTop,
                                        halfW * 0.96, halfH * 0.96, curH,
                                        tTop, tLeft, tRight, tOut);
        }
    }
}

}  // namespace nonetgrid
