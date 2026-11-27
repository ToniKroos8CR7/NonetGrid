#include "ui/components/MapEditorWidget.h"

#include "audio/PianoAudioEngine.h"

#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>

#include <algorithm>
#include <cmath>

namespace nonetgrid {
namespace {

constexpr int kMinSize = 2;
constexpr int kMaxSize = 30;

}  // namespace

MapEditorWidget::MapEditorWidget(QWidget *parent)
    : QWidget(parent)
{
    setMouseTracking(true);
    setMinimumSize(280, 280);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setCursor(Qt::CrossCursor);
    m_cells = QVector<bool>(m_size * m_size, false);
}

void MapEditorWidget::setGridSize(int size)
{
    const int clamped = std::clamp(size, kMinSize, kMaxSize);
    m_size = clamped;
    m_cells = QVector<bool>(m_size * m_size, false);
    m_strokeVisited.clear();
    m_painting = false;
    m_hover = QPoint(-1, -1);
    emit cellsChanged();
    update();
}

int MapEditorWidget::gridSize() const
{
    return m_size;
}

void MapEditorWidget::setDifficulty(Difficulty difficulty)
{
    m_difficulty = difficulty;
    m_palette = MonumentTheme::paletteFor(difficulty);
    update();
}

Difficulty MapEditorWidget::difficulty() const
{
    return m_difficulty;
}

void MapEditorWidget::setAnimationsEnabled(bool enabled)
{
    m_animationsEnabled = enabled;
    update();
}

bool MapEditorWidget::animationsEnabled() const
{
    return m_animationsEnabled;
}

void MapEditorWidget::clear()
{
    m_cells.fill(false);
    m_strokeVisited.clear();
    m_painting = false;
    emit cellsChanged();
    update();
}

QStringList MapEditorWidget::rows() const
{
    QStringList result;
    result.reserve(m_size);
    for (int row = 0; row < m_size; ++row) {
        QString line;
        line.reserve(m_size);
        for (int col = 0; col < m_size; ++col)
            line.append(m_cells.value(row * m_size + col, false) ? QLatin1Char('#')
                                                                 : QLatin1Char('.'));
        result.append(line);
    }
    return result;
}

void MapEditorWidget::setRows(const QStringList &rows)
{
    if (rows.isEmpty())
        return;
    m_size = std::clamp(static_cast<int>(rows.size()), kMinSize, kMaxSize);
    m_cells = QVector<bool>(m_size * m_size, false);
    for (int row = 0; row < m_size; ++row) {
        const QString line = rows.at(row);
        for (int col = 0; col < m_size && col < line.size(); ++col)
            m_cells[row * m_size + col] = line.at(col) == QLatin1Char('#');
    }
    m_strokeVisited.clear();
    m_painting = false;
    emit cellsChanged();
    update();
}

int MapEditorWidget::filledCount() const
{
    int count = 0;
    for (const bool filled : m_cells) {
        if (filled)
            ++count;
    }
    return count;
}

QSize MapEditorWidget::sizeHint() const
{
    return QSize(460, 460);
}

MapEditorWidget::Geometry MapEditorWidget::computeGeometry() const
{
    Geometry g;
    const double pad = 14.0;
    const double availW = std::max(40.0, width() - pad * 2.0);
    const double availH = std::max(40.0, height() - pad * 2.0);
    const double raw = std::min(availW, availH) / static_cast<double>(m_size);
    g.cell = std::max(6.0, std::floor(raw));
    const double total = g.cell * m_size;
    g.gridX = (width() - total) * 0.5;
    g.gridY = (height() - total) * 0.5;
    return g;
}

QPoint MapEditorWidget::cellAt(const QPointF &position) const
{
    const Geometry g = computeGeometry();
    if (g.cell <= 0.0)
        return {-1, -1};
    const int col = static_cast<int>(std::floor((position.x() - g.gridX) / g.cell));
    const int row = static_cast<int>(std::floor((position.y() - g.gridY) / g.cell));
    if (row < 0 || col < 0 || row >= m_size || col >= m_size)
        return {-1, -1};
    return {col, row};
}

void MapEditorWidget::toggleAt(int row, int col)
{
    if (row < 0 || col < 0 || row >= m_size || col >= m_size)
        return;
    const int index = row * m_size + col;
    if (m_strokeVisited.contains(index))
        return;

    m_strokeVisited.insert(index);
    m_cells[index] = !m_cells[index];
    if (m_cells.at(index)) {
        if (m_animationsEnabled)
            PianoAudioEngine::instance().playTileFill(row, col);
    } else {
        PianoAudioEngine::instance().playTileErase();
    }
    emit cellsChanged();
    update();
}

void MapEditorWidget::paintFilledTile(QPainter &painter, const QRectF &cellRect) const
{
    const qreal inset = std::max(0.6, cellRect.width() * 0.06);
    const QRectF tile = cellRect.adjusted(inset, inset, -inset, -inset);
    const qreal radius = std::max(1.6, cellRect.width() * 0.16);

    QLinearGradient face(tile.topLeft(), tile.bottomLeft());
    face.setColorAt(0.0, m_palette.accent.lighter(110));
    face.setColorAt(0.65, m_palette.accent);
    face.setColorAt(1.0, m_palette.accentDeep.lighter(106));

    painter.setPen(Qt::NoPen);
    painter.setBrush(face);
    painter.drawRoundedRect(tile, radius, radius);

    if (cellRect.width() >= 14.0) {
        painter.setPen(QPen(QColor(255, 253, 249, 90), 0.75));
        painter.drawLine(QPointF(tile.left() + radius * 0.7, tile.top() + 0.6),
                         QPointF(tile.right() - radius * 0.7, tile.top() + 0.6));
    }
}

void MapEditorWidget::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event)
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);

    const Geometry g = computeGeometry();
    const double total = g.cell * m_size;

    const double slabPad = (m_size >= 15) ? 10.0 : 14.0;
    const QRectF slabRect(g.gridX - slabPad, g.gridY - slabPad, total + slabPad * 2.0,
                          total + slabPad * 2.0);
    MonumentTheme::drawAiryPanel(painter, slabRect, 20.0, m_palette, 0.0, false, 1.08);

    // Empty cell lattice: whisper-thin hairline pads, filled cells become stones.
    for (int row = 0; row < m_size; ++row) {
        for (int col = 0; col < m_size; ++col) {
            const QRectF cellRect(g.gridX + col * g.cell, g.gridY + row * g.cell, g.cell, g.cell);
            const bool filled = m_cells.value(row * m_size + col, false);
            const bool hovered = m_hover.x() == col && m_hover.y() == row;

            if (filled) {
                paintFilledTile(painter, cellRect);
                continue;
            }

            const qreal inset = std::max(0.8, g.cell * 0.075);
            const QRectF tile = cellRect.adjusted(inset, inset, -inset, -inset);
            const qreal radius = std::max(1.4, g.cell * 0.14);

            QColor fillCol = m_palette.surface;
            fillCol.setAlpha(hovered ? 210 : 150);
            painter.setBrush(fillCol);
            QColor lineCol = m_palette.hairline;
            lineCol.setAlpha(hovered ? 220 : 120);
            painter.setPen(QPen(lineCol, hovered ? 1.25 : 0.9));
            painter.drawRoundedRect(tile, radius, radius);
        }
    }

    // Outer frame + faint 5-cell rhythm guides keep big grids readable.
    painter.setPen(QPen(QColor(m_palette.blockOutline), 1.1));
    painter.setBrush(Qt::NoBrush);
    painter.drawRect(QRectF(g.gridX, g.gridY, total, total));
}

void MapEditorWidget::mousePressEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton) {
        QWidget::mousePressEvent(event);
        return;
    }

    const QPoint cell = cellAt(event->position());
    if (cell.x() < 0) {
        QWidget::mousePressEvent(event);
        return;
    }

    m_painting = true;
    m_strokeVisited.clear();
    m_hover = cell;
    toggleAt(cell.y(), cell.x());
    event->accept();
}

void MapEditorWidget::mouseMoveEvent(QMouseEvent *event)
{
    const QPoint cell = cellAt(event->position());
    if (cell != m_hover) {
        m_hover = cell;
        update();
    }

    if (m_painting && (event->buttons() & Qt::LeftButton) && cell.x() >= 0)
        toggleAt(cell.y(), cell.x());

    QWidget::mouseMoveEvent(event);
}

void MapEditorWidget::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        m_painting = false;
        m_strokeVisited.clear();
    }
    QWidget::mouseReleaseEvent(event);
}

void MapEditorWidget::leaveEvent(QEvent *event)
{
    m_hover = QPoint(-1, -1);
    update();
    QWidget::leaveEvent(event);
}

}  // namespace nonetgrid
