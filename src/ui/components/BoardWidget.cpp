#include "ui/components/BoardWidget.h"

#include "audio/PianoAudioEngine.h"
#include "theme/MonumentCursor.h"

#include <QFontMetricsF>
#include <QLinearGradient>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QTimer>

#include <algorithm>
#include <cmath>

namespace nonetgrid {
namespace {

qreal easeOutCubic(qreal t)
{
    const qreal u = 1.0 - std::clamp(t, 0.0, 1.0);
    return 1.0 - u * u * u;
}

QColor blendColor(const QColor &a, const QColor &b, qreal t)
{
    const qreal k = std::clamp(t, 0.0, 1.0);
    const qreal u = 1.0 - k;
    return QColor(
        static_cast<int>(a.red() * u + b.red() * k),
        static_cast<int>(a.green() * u + b.green() * k),
        static_cast<int>(a.blue() * u + b.blue() * k),
        static_cast<int>(a.alpha() * u + b.alpha() * k));
}

}  // namespace

BoardWidget::BoardWidget(GameSession *session, QWidget *parent)
    : QWidget(parent), m_session(session)
{
    setMouseTracking(true);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setMinimumSize(320, 320);

    m_tickTimer = new QTimer(this);
    m_tickTimer->setInterval(16);
    connect(m_tickTimer, &QTimer::timeout, this, &BoardWidget::tickAnimations);

    if (m_session) {
        connect(m_session, &GameSession::boardChanged, this, &BoardWidget::syncFromSession);
        connect(m_session, &GameSession::hintApplied, this, &BoardWidget::flashHintCell);
    }
}

void BoardWidget::setCrossMode(bool crossMode)
{
    m_crossMode = crossMode;
    updateBoardCursor();
}

void BoardWidget::updateBoardCursor()
{
    if (!m_session || m_session->size() <= 0 || m_session->isSolved()) {
        setCursor(MonumentCursor::arrow());
        return;
    }
    const ChapterPalette pal = MonumentTheme::paletteFor(m_session->puzzle().difficulty);
    setCursor(m_crossMode ? MonumentCursor::boardCross(pal.accent)
                          : MonumentCursor::boardFill(pal.accent));
}

bool BoardWidget::crossMode() const
{
    return m_crossMode;
}

void BoardWidget::setCrosshairEnabled(bool enabled)
{
    if (m_crosshairEnabled == enabled)
        return;
    m_crosshairEnabled = enabled;
    update();
}

bool BoardWidget::crosshairEnabled() const
{
    return m_crosshairEnabled;
}

void BoardWidget::setAnimationsEnabled(bool enabled)
{
    if (m_animationsEnabled == enabled)
        return;
    m_animationsEnabled = enabled;
    if (!m_animationsEnabled) {
        m_tickTimer->stop();
        for (CellAnim &anim : m_cellAnims)
            anim.active = false;
        for (int i = 0; i < m_rowSatAnim.size(); ++i)
            m_rowSatAnim[i] = m_rowSatTarget.value(i) ? 1.0 : 0.0;
        for (int i = 0; i < m_colSatAnim.size(); ++i)
            m_colSatAnim[i] = m_colSatTarget.value(i) ? 1.0 : 0.0;
        m_hintActive = false;
        update();
    }
}

bool BoardWidget::animationsEnabled() const
{
    return m_animationsEnabled;
}

void BoardWidget::setClueOpacity(qreal opacity)
{
    const qreal clamped = std::clamp(opacity, 0.0, 1.0);
    if (qFuzzyCompare(m_clueOpacity, clamped))
        return;
    m_clueOpacity = clamped;
    update();
}

qreal BoardWidget::clueOpacity() const
{
    return m_clueOpacity;
}

void BoardWidget::flashHintCell(int row, int col)
{
    m_hintCell = {col, row};
    m_hintElapsedMs = 0.0;
    m_hintActive = true;
    if (m_animationsEnabled) {
        ensureTicking();
    } else {
        // Brief static confirmation then clear
        QTimer::singleShot(420, this, [this] {
            m_hintActive = false;
            update();
        });
    }
    update();
}

QSize BoardWidget::sizeHint() const
{
    return {520, 540};
}

void BoardWidget::syncFromSession()
{
    if (!m_session)
        return;

    const int n = m_session->size();
    const QString puzzleId = m_session->puzzle().id;
    const bool newPuzzle = (n != m_loadedSize || puzzleId != m_loadedPuzzleId ||
                            m_knownCells.size() != n * n);

    if (newPuzzle) {
        m_loadedSize = n;
        m_loadedPuzzleId = puzzleId;
        m_clueOpacity = 1.0;
        m_hintActive = false;
        m_hoverCell = {-1, -1};
        m_knownCells.resize(n * n);
        m_cellAnims.fill(CellAnim{}, n * n);
        m_rowSatTarget.resize(n);
        m_colSatTarget.resize(n);
        m_rowSatAnim.resize(n);
        m_colSatAnim.resize(n);

        for (int r = 0; r < n; ++r) {
            const bool rSat = m_session->isLineSatisfied(true, r);
            m_rowSatTarget[r] = rSat;
            m_rowSatAnim[r] = rSat ? 1.0 : 0.0;
            const bool cSat = m_session->isLineSatisfied(false, r);
            m_colSatTarget[r] = cSat;
            m_colSatAnim[r] = cSat ? 1.0 : 0.0;
            for (int c = 0; c < n; ++c)
                m_knownCells[r * n + c] = m_session->cellAt(r, c);
        }
        m_tickTimer->stop();
        updateBoardCursor();
        update();
        return;
    }

    bool needsTick = false;
    for (int r = 0; r < n; ++r) {
        for (int c = 0; c < n; ++c) {
            const int idx = r * n + c;
            const CellState now = m_session->cellAt(r, c);
            const CellState prev = m_knownCells.at(idx);
            if (now != prev) {
                m_knownCells[idx] = now;
                if (m_animationsEnabled) {
                    CellAnim anim;
                    anim.from = prev;
                    anim.to = now;
                    anim.elapsedMs = 0.0;
                    if (now == CellState::Filled)
                        anim.durationMs = 140.0;
                    else if (now == CellState::Crossed)
                        anim.durationMs = 165.0;
                    else
                        anim.durationMs = 120.0;
                    anim.active = true;
                    m_cellAnims[idx] = anim;
                    needsTick = true;
                } else {
                    m_cellAnims[idx].active = false;
                }
            }
        }
    }

    // Public clue satisfaction transitions (purely from player fills vs public clues)
    bool anyNewlySatisfied = false;
    for (int i = 0; i < n; ++i) {
        const bool rSat = m_session->isLineSatisfied(true, i);
        if (m_rowSatTarget.at(i) != rSat) {
            if (!m_rowSatTarget.at(i) && rSat)
                anyNewlySatisfied = true;
            m_rowSatTarget[i] = rSat;
            if (!m_animationsEnabled)
                m_rowSatAnim[i] = rSat ? 1.0 : 0.0;
            else
                needsTick = true;
        }
        const bool cSat = m_session->isLineSatisfied(false, i);
        if (m_colSatTarget.at(i) != cSat) {
            if (!m_colSatTarget.at(i) && cSat)
                anyNewlySatisfied = true;
            m_colSatTarget[i] = cSat;
            if (!m_animationsEnabled)
                m_colSatAnim[i] = cSat ? 1.0 : 0.0;
            else
                needsTick = true;
        }
    }

    if (anyNewlySatisfied && !m_session->isSolved())
        PianoAudioEngine::instance().playLineComplete();
    if (m_session->isSolved())
        updateBoardCursor();

    if (needsTick)
        ensureTicking();
    update();
}

void BoardWidget::ensureTicking()
{
    if (!m_tickTimer->isActive()) {
        m_frameClock.restart();
        m_tickTimer->start();
    }
}

void BoardWidget::tickAnimations()
{
    const qreal dt = qBound(1.0, static_cast<qreal>(m_frameClock.restart()), 50.0);
    bool anyActive = false;

    for (CellAnim &anim : m_cellAnims) {
        if (!anim.active)
            continue;
        anim.elapsedMs += dt;
        if (anim.elapsedMs >= anim.durationMs) {
            anim.elapsedMs = anim.durationMs;
            anim.active = false;
        } else {
            anyActive = true;
        }
    }

    const qreal lineStep = dt / 160.0;
    for (int i = 0; i < m_rowSatAnim.size(); ++i) {
        const qreal target = m_rowSatTarget.at(i) ? 1.0 : 0.0;
        if (!qFuzzyCompare(m_rowSatAnim.at(i), target)) {
            if (m_rowSatAnim[i] < target)
                m_rowSatAnim[i] = qMin(target, m_rowSatAnim[i] + lineStep);
            else
                m_rowSatAnim[i] = qMax(target, m_rowSatAnim[i] - lineStep);
            if (!qFuzzyCompare(m_rowSatAnim.at(i), target))
                anyActive = true;
        }
    }
    for (int i = 0; i < m_colSatAnim.size(); ++i) {
        const qreal target = m_colSatTarget.at(i) ? 1.0 : 0.0;
        if (!qFuzzyCompare(m_colSatAnim.at(i), target)) {
            if (m_colSatAnim[i] < target)
                m_colSatAnim[i] = qMin(target, m_colSatAnim[i] + lineStep);
            else
                m_colSatAnim[i] = qMax(target, m_colSatAnim[i] - lineStep);
            if (!qFuzzyCompare(m_colSatAnim.at(i), target))
                anyActive = true;
        }
    }

    if (m_hintActive) {
        m_hintElapsedMs += dt;
        if (m_hintElapsedMs >= m_hintDurationMs) {
            m_hintActive = false;
        } else {
            anyActive = true;
        }
    }

    if (!anyActive)
        m_tickTimer->stop();

    update();
}

BoardWidget::BoardGeometry BoardWidget::computeGeometry() const
{
    BoardGeometry g;
    if (!m_session || m_session->size() <= 0)
        return g;

    const int n = m_session->size();
    const double outerPad = (n >= 15) ? 14.0 : 20.0;
    const double availW = qMax(200.0, width() - outerPad * 2.0);
    const double availH = qMax(200.0, height() - outerPad * 2.0);

    // Measure actual clues with real QFontMetrics so 8/10/15/20 clues never clip or overlap
    int maxColClues = 1;
    for (const auto &clues : m_session->columnClues())
        maxColClues = qMax(maxColClues, static_cast<int>(clues.size()));

    // First estimate cell size to pick an optimal readable clue font size
    const double estHeaderRatio = (n >= 20) ? 0.21 : (n >= 15 ? 0.22 : 0.23);
    const double estCell = qMin(availW * (1.0 - estHeaderRatio) / n,
                                availH * (1.0 - estHeaderRatio) / n);
    int fontPx = qBound(9, static_cast<int>(std::round(estCell * (n >= 20 ? 0.50 : 0.44))), 16);
    if (n >= 20 && width() < 560)
        fontPx = qMin(fontPx, 10);

    const QFontMetricsF fm(MonumentTheme::tabularFont(fontPx, QFont::DemiBold));

    double maxRowTextW = fm.horizontalAdvance(QStringLiteral("0"));
    for (const auto &clues : m_session->rowClues()) {
        QStringList nums;
        for (int c : clues)
            nums.append(QString::number(c));
        if (!nums.isEmpty())
            maxRowTextW = qMax(maxRowTextW, fm.horizontalAdvance(nums.join(QLatin1Char(' '))));
    }

    const double clueLineH = qMax(fm.height() * 0.94, fontPx * 1.15);
    g.leftHeader = maxRowTextW + 18.0;
    g.topHeader = maxColClues * clueLineH + 14.0;
    g.clueFontPx = fontPx;

    // Guarantee generous playable grid space even on 20x20 in minimum window
    const double maxHeaderW = availW * 0.30;
    const double maxHeaderH = availH * 0.29;
    if (g.leftHeader > maxHeaderW || g.topHeader > maxHeaderH) {
        const double shrink = qMin(maxHeaderW / qMax(1.0, g.leftHeader),
                                   maxHeaderH / qMax(1.0, g.topHeader));
        g.clueFontPx = qMax(8, static_cast<int>(std::floor(fontPx * shrink)));
        const QFontMetricsF fm2(MonumentTheme::tabularFont(g.clueFontPx, QFont::DemiBold));
        maxRowTextW = fm2.horizontalAdvance(QStringLiteral("0"));
        for (const auto &clues : m_session->rowClues()) {
            QStringList nums;
            for (int c : clues)
                nums.append(QString::number(c));
            if (!nums.isEmpty())
                maxRowTextW = qMax(maxRowTextW, fm2.horizontalAdvance(nums.join(QLatin1Char(' '))));
        }
        g.leftHeader = qMin(maxHeaderW, maxRowTextW + 14.0);
        g.topHeader = qMin(maxHeaderH, maxColClues * qMax(fm2.height() * 0.90, g.clueFontPx * 1.12) + 12.0);
    }

    g.cell = qMin((availW - g.leftHeader) / n, (availH - g.topHeader) / n);
    g.cell = qMax(8.0, g.cell);

    const double totalW = g.leftHeader + g.cell * n;
    const double totalH = g.topHeader + g.cell * n;
    g.gridX = (width() - totalW) * 0.5 + g.leftHeader;
    g.gridY = (height() - totalH) * 0.5 + g.topHeader;
    return g;
}

QPoint BoardWidget::cellAt(const QPointF &position) const
{
    if (!m_session || m_session->size() <= 0)
        return {-1, -1};
    const BoardGeometry g = computeGeometry();
    if (g.cell <= 0.0)
        return {-1, -1};

    const int col = static_cast<int>(std::floor((position.x() - g.gridX) / g.cell));
    const int row = static_cast<int>(std::floor((position.y() - g.gridY) / g.cell));
    const int n = m_session->size();
    if (row < 0 || col < 0 || row >= n || col >= n)
        return {-1, -1};
    return {col, row};
}

void BoardWidget::paintStoneTile(QPainter &painter, const QRectF &cellRect, qreal cellSize,
                                 const ChapterPalette &pal, qreal scale, qreal alpha,
                                 bool solved) const
{
    if (alpha <= 0.01)
        return;

    const qreal baseInset = solved ? qMax(0.25, cellSize * 0.03) : qMax(0.95, cellSize * 0.08);
    const QRectF fullTile = cellRect.adjusted(baseInset, baseInset, -baseInset, -baseInset);
    const qreal w = fullTile.width() * scale;
    const qreal h = fullTile.height() * scale;
    const QRectF tile(fullTile.center().x() - w * 0.5, fullTile.center().y() - h * 0.5, w, h);
    const qreal rad = qMax(1.6, cellSize * (solved ? 0.12 : 0.18));

    painter.save();
    painter.setOpacity(painter.opacity() * std::clamp(alpha, 0.0, 1.0));

    QLinearGradient face(tile.topLeft(), tile.bottomLeft());
    face.setColorAt(0.0, pal.accent.lighter(110));
    face.setColorAt(0.65, pal.accent);
    face.setColorAt(1.0, pal.accentDeep.lighter(106));

    painter.setPen(Qt::NoPen);
    painter.setBrush(face);
    painter.drawRoundedRect(tile, rad, rad);

    // Subtle sunlit stone rim on top edge
    if (cellSize >= 14.0 && !solved) {
        painter.setPen(QPen(QColor(255, 253, 249, 90), 0.75));
        painter.drawLine(QPointF(tile.left() + rad * 0.6, tile.top() + 0.6),
                         QPointF(tile.right() - rad * 0.6, tile.top() + 0.6));
    }

    painter.restore();
}

void BoardWidget::paintCrossStrokes(QPainter &painter, const QRectF &cellRect, qreal cellSize,
                                    const ChapterPalette &pal, qreal progress, qreal alpha) const
{
    if (alpha <= 0.01 || progress <= 0.01)
        return;

    const qreal margin = cellSize * 0.31;
    const QPointF tl = cellRect.topLeft() + QPointF(margin, margin);
    const QPointF br = cellRect.bottomRight() - QPointF(margin, margin);
    const QPointF tr = cellRect.topRight() + QPointF(-margin, margin);
    const QPointF bl = cellRect.bottomLeft() + QPointF(margin, -margin);

    painter.save();
    QColor tickCol = pal.inkMuted;
    tickCol.setAlpha(static_cast<int>(120 * std::clamp(alpha, 0.0, 1.0)));
    painter.setPen(QPen(tickCol, qMax(1.2, cellSize * 0.075), Qt::SolidLine, Qt::RoundCap));

    // Stroke 1: top-left -> bottom-right over [0.0, 0.56]
    const qreal s1 = easeOutCubic(progress / 0.56);
    if (s1 > 0.01) {
        const QPointF end1 = tl + (br - tl) * s1;
        painter.drawLine(tl, end1);
    }

    // Stroke 2: top-right -> bottom-left over [0.38, 1.0]
    if (progress > 0.38) {
        const qreal s2 = easeOutCubic((progress - 0.38) / 0.62);
        if (s2 > 0.01) {
            const QPointF end2 = tr + (bl - tr) * s2;
            painter.drawLine(tr, end2);
        }
    }

    painter.restore();
}

void BoardWidget::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event)
    if (!m_session || m_session->size() <= 0)
        return;

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);

    const BoardGeometry g = computeGeometry();
    const int n = m_session->size();
    const Puzzle &puzzle = m_session->puzzle();
    const ChapterPalette pal = MonumentTheme::paletteFor(puzzle.difficulty);
    const bool solved = m_session->isSolved();

    const QRectF gridRect(g.gridX, g.gridY, g.cell * n, g.cell * n);
    const double slabPad = (n >= 15) ? 10.0 : 14.0;
    const QRectF slabRect(g.gridX - g.leftHeader - slabPad,
                          g.gridY - g.topHeader - slabPad,
                          g.leftHeader + g.cell * n + slabPad * 2.0,
                          g.topHeader + g.cell * n + slabPad * 2.0);

    // Clean warm-white alabaster surface with whisper-light shadow
    MonumentTheme::drawAiryPanel(painter, slabRect, 20.0, pal, 0.0, false, 1.08);

    const QRectF rowHeader(g.gridX - g.leftHeader, g.gridY, g.leftHeader - 6.0, g.cell * n);
    const QRectF colHeader(g.gridX, g.gridY - g.topHeader, g.cell * n, g.topHeader - 6.0);

    // Subtle sacred diamond in top-left intersection (fades with clues on victory)
    if (m_clueOpacity > 0.02) {
        painter.save();
        painter.setOpacity(m_clueOpacity);
        const QPointF cornerCenter(g.gridX - g.leftHeader * 0.50, g.gridY - g.topHeader * 0.50);
        MonumentTheme::drawSacredDiamond(painter, cornerCenter,
                                         qBound(3.5, qMin(g.leftHeader, g.topHeader) * 0.12, 7.5),
                                         pal.warmGold.lighter(115), pal.warmGold);
        painter.restore();
    }

    // Subtle crosshair highlight in clue lanes
    if (m_crosshairEnabled && !solved && m_clueOpacity > 0.5 &&
        m_hoverCell.x() >= 0 && m_hoverCell.y() >= 0) {
        QColor stripHi = pal.accentSoft;
        stripHi.setAlpha(90);
        painter.setPen(Qt::NoPen);
        painter.setBrush(stripHi);
        painter.drawRoundedRect(
            QRectF(rowHeader.left() + 4.0, g.gridY + m_hoverCell.y() * g.cell + 1.0,
                   rowHeader.width() - 4.0, g.cell - 2.0),
            5.0, 5.0);
        painter.drawRoundedRect(
            QRectF(g.gridX + m_hoverCell.x() * g.cell + 1.0, colHeader.top() + 4.0,
                   g.cell - 2.0, colHeader.height() - 4.0),
            5.0, 5.0);
    }

    // Main square grid clipped cleanly
    QPainterPath gridClip;
    gridClip.addRoundedRect(gridRect, 8.0, 8.0);
    painter.save();
    painter.setClipPath(gridClip);

    const QColor cellA(252, 249, 245);
    const QColor cellB(246, 242, 236);
    QColor crossHi = pal.accentSoft;
    crossHi.setAlpha(68);
    QColor focusHi = pal.accentSoft;
    focusHi.setAlpha(122);

    for (int row = 0; row < n; ++row) {
        for (int col = 0; col < n; ++col) {
            const int idx = row * n + col;
            const QRectF cellRect(g.gridX + col * g.cell, g.gridY + row * g.cell, g.cell, g.cell);
            painter.fillRect(cellRect, ((row + col) % 2 == 0) ? cellA : cellB);

            if (m_crosshairEnabled && !solved && m_hoverCell.x() >= 0) {
                if (row == m_hoverCell.y() || col == m_hoverCell.x())
                    painter.fillRect(cellRect, crossHi);
                if (row == m_hoverCell.y() && col == m_hoverCell.x())
                    painter.fillRect(cellRect, focusHi);
            }

            const CellState state = m_session->cellAt(row, col);
            const bool animActive = idx < m_cellAnims.size() && m_cellAnims.at(idx).active;

            if (animActive) {
                const CellAnim &a = m_cellAnims.at(idx);
                const qreal t = std::clamp(a.elapsedMs / qMax(1.0, a.durationMs), 0.0, 1.0);
                const qreal eased = easeOutCubic(t);

                if (a.to == CellState::Filled) {
                    // Thin stone tile settling: 0.92 -> 1.00
                    const qreal scale = 0.92 + 0.08 * eased;
                    const qreal alpha = 0.78 + 0.22 * eased;
                    paintStoneTile(painter, cellRect, g.cell, pal, scale, alpha, solved);
                } else if (a.to == CellState::Crossed) {
                    if (!solved)
                        paintCrossStrokes(painter, cellRect, g.cell, pal, t, 1.0);
                } else {
                    // Reverse feedback when removing a fill or cross (toggle / undo)
                    if (a.from == CellState::Filled) {
                        const qreal scale = 1.0 - 0.10 * eased;
                        const qreal alpha = 1.0 - eased;
                        paintStoneTile(painter, cellRect, g.cell, pal, scale, alpha, solved);
                    } else if (a.from == CellState::Crossed) {
                        paintCrossStrokes(painter, cellRect, g.cell, pal, 1.0 - eased, 1.0 - eased);
                    }
                }
            } else {
                if (state == CellState::Filled) {
                    paintStoneTile(painter, cellRect, g.cell, pal, 1.0, 1.0, solved);
                } else if (state == CellState::Crossed && !solved) {
                    paintCrossStrokes(painter, cellRect, g.cell, pal, 1.0, 1.0);
                }
            }

            // Hint warm-gold echo inside the hinted cell (in unison with toolbar Lantern)
            if (m_hintActive && m_hintCell == QPoint(col, row)) {
                const qreal t = m_animationsEnabled
                                    ? (1.0 - easeOutCubic(m_hintElapsedMs / m_hintDurationMs))
                                    : 0.85;
                QColor warmWash(248, 224, 174, static_cast<int>(135 * t));
                painter.setPen(QPen(QColor(197, 163, 107, static_cast<int>(235 * t)), 1.8));
                painter.setBrush(warmWash);
                painter.drawRoundedRect(cellRect.adjusted(1.0, 1.0, -1.0, -1.0), 4.0, 4.0);
            }
        }
    }

    // Crisp architectural grid hairlines (soften gracefully on victory)
    for (int i = 1; i < n; ++i) {
        const bool major = (i % 5 == 0);
        const int alpha = solved ? static_cast<int>((major ? 46 : 16) * m_clueOpacity)
                                 : (major ? 115 : 40);
        if (alpha <= 0)
            continue;
        QColor lineCol = major ? pal.accentDeep : pal.inkMuted;
        lineCol.setAlpha(alpha);
        painter.setPen(QPen(lineCol, major ? 1.15 : 0.6));
        painter.drawLine(QPointF(g.gridX + i * g.cell, g.gridY),
                         QPointF(g.gridX + i * g.cell, g.gridY + g.cell * n));
        painter.drawLine(QPointF(g.gridX, g.gridY + i * g.cell),
                         QPointF(g.gridX + g.cell * n, g.gridY + i * g.cell));
    }

    painter.restore();

    // Clues + closing satisfaction hairlines (fades out cleanly during Victory Phase 2)
    if (m_clueOpacity > 0.01) {
        painter.save();
        painter.setOpacity(m_clueOpacity);
        painter.setFont(MonumentTheme::tabularFont(g.clueFontPx, QFont::DemiBold));

        const QColor satisfiedInk(142, 152, 162);
        const QColor closeLineCol = pal.accent;

        const auto &rowClues = m_session->rowClues();
        for (int row = 0; row < n; ++row) {
            const auto &clues = rowClues.at(row);
            QStringList nums;
            if (clues.isEmpty()) {
                nums.append(QStringLiteral("0"));
            } else {
                for (int clue : clues)
                    nums.append(QString::number(clue));
            }

            const qreal sat = (row < m_rowSatAnim.size()) ? easeOutCubic(m_rowSatAnim.at(row)) : 0.0;
            const bool hi = (m_crosshairEnabled && !solved && m_hoverCell.y() == row);
            const QColor baseInk = hi ? pal.accentDeep : pal.inkPrimary;
            painter.setPen(blendColor(baseInk, satisfiedInk, sat));

            const QRectF area(rowHeader.left() + 6.0, g.gridY + row * g.cell,
                              rowHeader.width() - 9.0, g.cell);
            painter.drawText(area, Qt::AlignRight | Qt::AlignVCenter, nums.join(QLatin1Char(' ')));

            // Small hairline closing alongside satisfied row clue
            if (sat > 0.01) {
                QColor barCol = closeLineCol;
                barCol.setAlpha(static_cast<int>(165 * sat));
                painter.setPen(QPen(barCol, 1.4, Qt::SolidLine, Qt::RoundCap));
                const qreal bx = rowHeader.left() + 2.0;
                const qreal yTop = g.gridY + row * g.cell + g.cell * 0.20;
                const qreal yBot = g.gridY + (row + 1) * g.cell - g.cell * 0.20;
                const qreal midY = (yTop + yBot) * 0.5;
                const qreal halfSeg = (yBot - yTop) * 0.5 * sat;
                // Converging from outer tips inward to close cleanly at midpoint
                painter.drawLine(QPointF(bx, yTop), QPointF(bx, yTop + halfSeg));
                painter.drawLine(QPointF(bx, yBot), QPointF(bx, yBot - halfSeg));
                Q_UNUSED(midY)
            }
        }

        const auto &colClues = m_session->columnClues();
        for (int col = 0; col < n; ++col) {
            const auto &clues = colClues.at(col);
            const qreal sat = (col < m_colSatAnim.size()) ? easeOutCubic(m_colSatAnim.at(col)) : 0.0;
            const bool hi = (m_crosshairEnabled && !solved && m_hoverCell.x() == col);
            const QColor baseInk = hi ? pal.accentDeep : pal.inkPrimary;
            painter.setPen(blendColor(baseInk, satisfiedInk, sat));

            if (clues.isEmpty()) {
                const QRectF area(g.gridX + col * g.cell, colHeader.top() + 5.0,
                                  g.cell, colHeader.height() - 6.0);
                painter.drawText(area, Qt::AlignHCenter | Qt::AlignBottom, QStringLiteral("0"));
            } else {
                const double usableH = qMax(10.0, colHeader.height() - 7.0);
                const double lineH = qMin(usableH / clues.size(), g.cell * 0.90);
                const double bottom = colHeader.bottom() - 1.0;
                for (int i = 0; i < clues.size(); ++i) {
                    const QRectF area(g.gridX + col * g.cell,
                                      bottom - (clues.size() - i) * lineH,
                                      g.cell, lineH);
                    painter.drawText(area, Qt::AlignCenter, QString::number(clues.at(i)));
                }
            }

            // Small hairline closing alongside satisfied column clue
            if (sat > 0.01) {
                QColor barCol = closeLineCol;
                barCol.setAlpha(static_cast<int>(165 * sat));
                painter.setPen(QPen(barCol, 1.4, Qt::SolidLine, Qt::RoundCap));
                const qreal by = colHeader.top() + 2.0;
                const qreal xL = g.gridX + col * g.cell + g.cell * 0.20;
                const qreal xR = g.gridX + (col + 1) * g.cell - g.cell * 0.20;
                const qreal halfSeg = (xR - xL) * 0.5 * sat;
                painter.drawLine(QPointF(xL, by), QPointF(xL + halfSeg, by));
                painter.drawLine(QPointF(xR, by), QPointF(xR - halfSeg, by));
            }
        }
        painter.restore();
    }

    // Crisp outer perimeter border (warm gold accent when solved!)
    QColor borderCol = solved ? pal.warmGold : pal.accentDeep;
    borderCol.setAlpha(solved ? 190 : 120);
    painter.setPen(QPen(borderCol, solved ? 1.5 : 1.1));
    painter.setBrush(Qt::NoBrush);
    painter.drawRoundedRect(gridRect, 8.0, 8.0);
}

void BoardWidget::mousePressEvent(QMouseEvent *event)
{
    if (!m_session || m_session->isSolved())
        return;

    const QPoint cell = cellAt(event->position());
    if (cell.x() < 0 || cell.y() < 0)
        return;

    if (event->button() != Qt::LeftButton && event->button() != Qt::RightButton)
        return;

    m_session->beginStroke();
    // Left click uses the selected drawing mode. Right click temporarily uses
    // the opposite mode, so both fill and exclusion marks remain one click away.
    const bool useCross = (event->button() == Qt::LeftButton) ? m_crossMode : !m_crossMode;
    const CellState desired = useCross ? CellState::Crossed : CellState::Filled;
    const CellState current = m_session->cellAt(cell.y(), cell.x());
    m_dragState = (current == desired) ? CellState::Unknown : desired;
    m_dragging = true;
    m_lastCell = cell;
    if (m_session->paintCell(cell.y(), cell.x(), m_dragState) && !m_session->isSolved()) {
        if (m_dragState == CellState::Filled)
            PianoAudioEngine::instance().playTileFill(cell.y(), cell.x());
        else if (m_dragState == CellState::Crossed)
            PianoAudioEngine::instance().playTileCross();
        else
            PianoAudioEngine::instance().playTileErase();
    }
    event->accept();
}

void BoardWidget::mouseMoveEvent(QMouseEvent *event)
{
    const QPoint cell = cellAt(event->position());
    if (m_hoverCell != cell) {
        m_hoverCell = cell;
        update();
    }
    if (m_dragging && m_session && cell.x() >= 0 && cell.y() >= 0 && cell != m_lastCell) {
        m_lastCell = cell;
        if (m_session->paintCell(cell.y(), cell.x(), m_dragState) && !m_session->isSolved()) {
            if (m_dragState == CellState::Filled)
                PianoAudioEngine::instance().playTileFill(cell.y(), cell.x());
            else if (m_dragState == CellState::Crossed)
                PianoAudioEngine::instance().playTileCross();
            else
                PianoAudioEngine::instance().playTileErase();
        }
    }
}

void BoardWidget::mouseReleaseEvent(QMouseEvent *event)
{
    Q_UNUSED(event)
    if (m_dragging) {
        m_dragging = false;
        m_lastCell = {-1, -1};
        if (m_session)
            m_session->endStroke();
    }
}

void BoardWidget::leaveEvent(QEvent *event)
{
    Q_UNUSED(event)
    if (m_hoverCell != QPoint(-1, -1)) {
        m_hoverCell = {-1, -1};
        update();
    }
}

}  // namespace nonetgrid
