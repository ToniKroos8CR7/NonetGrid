#include "boardwidget.h"

#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>

BoardWidget::BoardWidget(QWidget *parent)
    : QWidget(parent)
{
    setMouseTracking(true);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setMinimumSize(300, 330);
}

void BoardWidget::setPuzzle(const Puzzle &puzzle)
{
    m_puzzle = puzzle;
    m_cells = QVector<int>(puzzle.size * puzzle.size, Unknown);
    m_rowClues.clear();
    m_colClues.clear();
    for (int row = 0; row < puzzle.size; ++row)
        m_rowClues.append(PuzzleLibrary::clues(puzzle.rows.value(row)));
    for (int col = 0; col < puzzle.size; ++col) {
        QString column;
        for (int row = 0; row < puzzle.size; ++row)
            column.append(puzzle.rows.value(row).at(col));
        m_colClues.append(PuzzleLibrary::clues(column));
    }
    m_undo.clear();
    m_redo.clear();
    m_solved = false;
    m_dragging = false;
    m_hoverCell = -1;
    applyAutoCross();
    update();
    updateHistoryState();
}

void BoardWidget::setCrossMode(bool crossMode)
{
    m_crossMode = crossMode;
}

bool BoardWidget::crossMode() const
{
    return m_crossMode;
}

void BoardWidget::reset()
{
    if (m_puzzle.size <= 0)
        return;
    m_undo.append(m_cells);
    m_redo.clear();
    m_cells.fill(Unknown);
    m_solved = false;
    applyAutoCross();
    update();
    updateHistoryState();
}

void BoardWidget::undo()
{
    if (m_undo.isEmpty())
        return;
    m_redo.append(m_cells);
    m_cells = m_undo.takeLast();
    m_solved = isComplete();
    update();
    updateHistoryState();
}

void BoardWidget::redo()
{
    if (m_redo.isEmpty())
        return;
    m_undo.append(m_cells);
    m_cells = m_redo.takeLast();
    m_solved = isComplete();
    update();
    updateHistoryState();
    if (m_solved)
        emit solved();
}

void BoardWidget::hint()
{
    if (m_solved)
        return;
    for (int row = 0; row < m_puzzle.size; ++row) {
        for (int col = 0; col < m_puzzle.size; ++col) {
            const int index = row * m_puzzle.size + col;
            const CellState correct = m_puzzle.rows.at(row).at(col) == QLatin1Char('#')
                                          ? Filled : Crossed;
            if (m_cells.at(index) != correct) {
                beginAction();
                paintCell(index, correct);
                finishAction();
                return;
            }
        }
    }
}

bool BoardWidget::canUndo() const
{
    return !m_undo.isEmpty();
}

bool BoardWidget::canRedo() const
{
    return !m_redo.isEmpty();
}

QSize BoardWidget::sizeHint() const
{
    return {520, 570};
}

BoardWidget::Geometry BoardWidget::geometry() const
{
    Geometry result;
    const int n = m_puzzle.size;
    if (n <= 0)
        return result;

    int rowNumbers = 1;
    int columnNumbers = 1;
    for (const auto &clues : m_rowClues)
        rowNumbers = qMax(rowNumbers, static_cast<int>(clues.size()));
    for (const auto &clues : m_colClues)
        columnNumbers = qMax(columnNumbers, static_cast<int>(clues.size()));

    const double numberWidth = n <= 10 ? 29.0 : 22.0;
    const double numberHeight = n <= 10 ? 27.0 : 20.0;
    result.left = rowNumbers * numberWidth + 12;
    result.top = columnNumbers * numberHeight + 12;
    result.cell = qMin((width() - result.left - 18) / n,
                       (height() - result.top - 18) / n);
    result.cell = qMax(5.0, result.cell);
    const double totalWidth = result.left + result.cell * n;
    const double totalHeight = result.top + result.cell * n;
    result.x = (width() - totalWidth) / 2 + result.left;
    result.y = (height() - totalHeight) / 2 + result.top;
    return result;
}

int BoardWidget::cellAt(const QPointF &position) const
{
    const Geometry g = geometry();
    const int col = static_cast<int>((position.x() - g.x) / g.cell);
    const int row = static_cast<int>((position.y() - g.y) / g.cell);
    if (row < 0 || col < 0 || row >= m_puzzle.size || col >= m_puzzle.size)
        return -1;
    return row * m_puzzle.size + col;
}

void BoardWidget::beginAction()
{
    if (m_solved)
        return;
    m_undo.append(m_cells);
    m_redo.clear();
    m_actionChanged = false;
}

void BoardWidget::paintCell(int index, CellState state)
{
    if (index < 0 || index >= m_cells.size() || m_solved)
        return;
    if (m_cells.at(index) == state)
        return;
    m_cells[index] = state;
    m_actionChanged = true;
    applyAutoCross();
    update();
}

void BoardWidget::finishAction()
{
    m_dragging = false;
    m_lastCell = -1;
    if (!m_actionChanged) {
        if (!m_undo.isEmpty())
            m_undo.removeLast();
        updateHistoryState();
        return;
    }
    updateHistoryState();
    if (isComplete()) {
        m_solved = true;
        update();
        emit solved();
    }
}

void BoardWidget::applyAutoCross()
{
    bool changed = true;
    while (changed) {
        changed = false;
        for (int row = 0; row < m_puzzle.size; ++row) {
            if (!lineSatisfied(true, row))
                continue;
            for (int col = 0; col < m_puzzle.size; ++col) {
                int &cell = m_cells[row * m_puzzle.size + col];
                if (cell == Unknown) {
                    cell = Crossed;
                    changed = true;
                    m_actionChanged = true;
                }
            }
        }
        for (int col = 0; col < m_puzzle.size; ++col) {
            if (!lineSatisfied(false, col))
                continue;
            for (int row = 0; row < m_puzzle.size; ++row) {
                int &cell = m_cells[row * m_puzzle.size + col];
                if (cell == Unknown) {
                    cell = Crossed;
                    changed = true;
                    m_actionChanged = true;
                }
            }
        }
    }
}

bool BoardWidget::lineSatisfied(bool row, int index) const
{
    QVector<int> runs;
    int run = 0;
    for (int i = 0; i < m_puzzle.size; ++i) {
        const int cell = row ? m_cells.at(index * m_puzzle.size + i)
                             : m_cells.at(i * m_puzzle.size + index);
        if (cell == Filled) {
            ++run;
        } else if (run > 0) {
            runs.append(run);
            run = 0;
        }
    }
    if (run > 0)
        runs.append(run);
    return runs == (row ? m_rowClues.at(index) : m_colClues.at(index));
}

bool BoardWidget::isComplete() const
{
    if (m_puzzle.size <= 0 || m_cells.size() != m_puzzle.size * m_puzzle.size)
        return false;
    for (int row = 0; row < m_puzzle.size; ++row) {
        for (int col = 0; col < m_puzzle.size; ++col) {
            const int expected = m_puzzle.rows.at(row).at(col) == QLatin1Char('#')
                                     ? Filled : Crossed;
            if (m_cells.at(row * m_puzzle.size + col) != expected)
                return false;
        }
    }
    return true;
}

void BoardWidget::updateHistoryState()
{
    emit changed();
}

void BoardWidget::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event)
    if (m_puzzle.size <= 0 || m_puzzle.rows.size() != m_puzzle.size)
        return;

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    const Geometry g = geometry();
    const int n = m_puzzle.size;
    const QRectF grid(g.x, g.y, g.cell * n, g.cell * n);
    const QRectF rowHeader(g.x - g.left, g.y, g.left, g.cell * n);
    const QRectF columnHeader(g.x, g.y - g.top, g.cell * n, g.top);

    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(248, 247, 253));
    painter.drawRect(rowHeader);
    painter.drawRect(columnHeader);

    for (int row = 0; row < n; ++row) {
        for (int col = 0; col < n; ++col) {
            const int index = row * n + col;
            QRectF cell(g.x + col * g.cell, g.y + row * g.cell, g.cell, g.cell);
            QColor color = (row + col) % 2 == 0 ? QColor(255, 252, 211)
                                                : QColor(255, 250, 199);
            if (index == m_hoverCell)
                color = QColor(255, 239, 157);
            painter.fillRect(cell, color);
            if (m_cells.at(index) == Filled) {
                painter.fillRect(cell.adjusted(0.6, 0.6, -0.6, -0.6), QColor(0, 94, 70));
            } else if (m_cells.at(index) == Crossed) {
                painter.setPen(QPen(QColor(0, 100, 72), qMax(1.8, g.cell * 0.12),
                                    Qt::SolidLine, Qt::RoundCap));
                const double margin = g.cell * 0.24;
                painter.drawLine(cell.topLeft() + QPointF(margin, margin),
                                 cell.bottomRight() - QPointF(margin, margin));
                painter.drawLine(cell.topRight() + QPointF(-margin, margin),
                                 cell.bottomLeft() + QPointF(margin, -margin));
                painter.setPen(Qt::NoPen);
            }
        }
    }

    for (int i = 0; i <= n; ++i) {
        const bool major = i % 5 == 0;
        painter.setPen(QPen(major ? QColor(151, 166, 151) : QColor(211, 211, 179),
                            major ? 1.25 : 0.75));
        painter.drawLine(QPointF(g.x + i * g.cell, g.y),
                         QPointF(g.x + i * g.cell, g.y + g.cell * n));
        painter.drawLine(QPointF(g.x, g.y + i * g.cell),
                         QPointF(g.x + g.cell * n, g.y + i * g.cell));
    }

    painter.setPen(QPen(QColor(197, 196, 216), 0.8));
    for (int i = 0; i <= n; ++i) {
        painter.drawLine(QPointF(g.x + i * g.cell, g.y - g.top),
                         QPointF(g.x + i * g.cell, g.y));
        painter.drawLine(QPointF(g.x - g.left, g.y + i * g.cell),
                         QPointF(g.x, g.y + i * g.cell));
    }

    QFont clueFont(QStringLiteral("Microsoft YaHei UI"));
    clueFont.setBold(true);
    clueFont.setPixelSize(qMax(9, static_cast<int>(g.cell * (n >= 20 ? 0.52 : 0.43))));
    painter.setFont(clueFont);
    for (int row = 0; row < n; ++row) {
        QStringList numbers;
        for (int clue : m_rowClues.at(row))
            numbers.append(QString::number(clue));
        painter.setPen(lineSatisfied(true, row) ? QColor(99, 139, 95) : QColor(72, 42, 54));
        QRectF area(g.x - g.left + 3, g.y + row * g.cell, g.left - 8, g.cell);
        painter.drawText(area, Qt::AlignRight | Qt::AlignVCenter, numbers.join(QLatin1Char(' ')));
    }
    for (int col = 0; col < n; ++col) {
        const auto clues = m_colClues.at(col);
        painter.setPen(lineSatisfied(false, col) ? QColor(99, 139, 95) : QColor(72, 42, 54));
        const double lineHeight = qMin(g.top / qMax(1, static_cast<int>(clues.size()) + 1), g.cell);
        const double bottom = g.y - 5;
        for (int i = 0; i < clues.size(); ++i) {
            QRectF area(g.x + col * g.cell, bottom - (clues.size() - i) * lineHeight,
                        g.cell, lineHeight);
            painter.drawText(area, Qt::AlignCenter, QString::number(clues.at(i)));
        }
    }

    painter.setPen(QPen(QColor(101, 173, 19), 3));
    painter.setBrush(Qt::NoBrush);
    painter.drawRect(grid.adjusted(-1.5, -1.5, 1.5, 1.5));
}

void BoardWidget::mousePressEvent(QMouseEvent *event)
{
    const int index = cellAt(event->position());
    if (index < 0 || m_solved || (event->button() != Qt::LeftButton &&
                                  event->button() != Qt::RightButton))
        return;
    beginAction();
    const CellState desired = event->button() == Qt::RightButton || m_crossMode ? Crossed : Filled;
    m_dragState = m_cells.at(index) == desired ? Unknown : desired;
    m_dragging = true;
    m_lastCell = index;
    paintCell(index, m_dragState);
    event->accept();
}

void BoardWidget::mouseMoveEvent(QMouseEvent *event)
{
    const int index = cellAt(event->position());
    if (m_hoverCell != index) {
        m_hoverCell = index;
        update();
    }
    if (m_dragging && index >= 0 && index != m_lastCell) {
        m_lastCell = index;
        paintCell(index, m_dragState);
    }
}

void BoardWidget::mouseReleaseEvent(QMouseEvent *event)
{
    Q_UNUSED(event)
    if (m_dragging)
        finishAction();
}

void BoardWidget::leaveEvent(QEvent *event)
{
    Q_UNUSED(event)
    m_hoverCell = -1;
    update();
}
