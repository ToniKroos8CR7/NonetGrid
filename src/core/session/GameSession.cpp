#include "core/session/GameSession.h"

namespace nonetgrid {

GameSession::GameSession(QObject *parent)
    : QObject(parent)
{
}

void GameSession::loadPuzzle(const Puzzle &puzzle)
{
    m_puzzle = puzzle;
    const int n = puzzle.size;
    m_cells = QVector<CellState>(n * n, CellState::Unknown);
    m_automaticCrosses = QVector<bool>(n * n, false);
    m_retractedCrosses = QVector<bool>(n * n, false);
    m_rowWasSatisfied = QVector<bool>(n, false);
    m_colWasSatisfied = QVector<bool>(n, false);
    m_rowClues = puzzle.rowClues();
    m_colClues = puzzle.columnClues();
    m_undo.clear();
    m_redo.clear();
    m_solved = false;
    m_inStroke = false;
    m_strokeChanged = false;
    m_hintsUsed = 0;

    if (m_autoCross)
        applyAutoCross();

    emit boardChanged();
    emit historyChanged();
}

const Puzzle &GameSession::puzzle() const
{
    return m_puzzle;
}

void GameSession::setAutoCross(bool enabled)
{
    if (m_autoCross == enabled)
        return;
    m_autoCross = enabled;
    if (m_autoCross && !m_solved && m_puzzle.size > 0) {
        syncLineSatisfactionCache();
        if (applyAutoCross()) {
            const bool solvedNow = checkSolved();
            if (solvedNow)
                m_solved = true;
            emitStateChanges(solvedNow);
        }
    }
}

bool GameSession::autoCross() const
{
    return m_autoCross;
}

int GameSession::size() const
{
    return m_puzzle.size;
}

CellState GameSession::cellAt(int row, int col) const
{
    if (row < 0 || col < 0 || row >= m_puzzle.size || col >= m_puzzle.size)
        return CellState::Unknown;
    return m_cells.at(row * m_puzzle.size + col);
}

const QVector<QVector<int>> &GameSession::rowClues() const
{
    return m_rowClues;
}

const QVector<QVector<int>> &GameSession::columnClues() const
{
    return m_colClues;
}

bool GameSession::isLineSatisfied(bool isRow, int index) const
{
    const int n = m_puzzle.size;
    if (index < 0 || index >= n)
        return false;

    QVector<int> runs;
    int run = 0;
    for (int i = 0; i < n; ++i) {
        const CellState state = isRow ? m_cells.at(index * n + i) : m_cells.at(i * n + index);
        if (state == CellState::Filled) {
            ++run;
        } else if (run > 0) {
            runs.append(run);
            run = 0;
        }
    }
    if (run > 0)
        runs.append(run);

    return runs == (isRow ? m_rowClues.at(index) : m_colClues.at(index));
}

int GameSession::filledCorrectCount() const
{
    int correct = 0;
    for (int row = 0; row < m_puzzle.size; ++row) {
        for (int col = 0; col < m_puzzle.size; ++col) {
            if (!m_puzzle.isFilled(row, col))
                continue;
            if (m_cells.value(row * m_puzzle.size + col, CellState::Unknown) == CellState::Filled)
                ++correct;
        }
    }
    return correct;
}

int GameSession::filledTargetCount() const
{
    int total = 0;
    for (int row = 0; row < m_puzzle.size; ++row) {
        for (int col = 0; col < m_puzzle.size; ++col) {
            if (m_puzzle.isFilled(row, col))
                ++total;
        }
    }
    return total;
}

int GameSession::fillProgressPercent() const
{
    const int total = filledTargetCount();
    if (total <= 0)
        return 0;
    return qBound(0, (filledCorrectCount() * 100) / total, 100);
}

int GameSession::satisfiedLineCount() const
{
    const int n = m_puzzle.size;
    int satisfied = 0;
    for (int i = 0; i < n; ++i) {
        if (isLineSatisfied(true, i))
            ++satisfied;
        if (isLineSatisfied(false, i))
            ++satisfied;
    }
    return satisfied;
}

int GameSession::totalLineCount() const
{
    return m_puzzle.size * 2;
}

int GameSession::progressPercent() const
{
    if (m_solved)
        return 100;
    const int total = m_puzzle.size * m_puzzle.size;
    if (total <= 0)
        return 0;

    int filledTarget = 0;
    int filledCurrent = 0;
    for (int r = 0; r < m_puzzle.size; ++r) {
        for (int c = 0; c < m_puzzle.size; ++c) {
            if (m_puzzle.isFilled(r, c))
                ++filledTarget;
            if (cellAt(r, c) == CellState::Filled)
                ++filledCurrent;
        }
    }

    const int lineScore = (satisfiedLineCount() * 100) / qMax(1, totalLineCount());
    const int fillScore = filledTarget > 0
                              ? qMin(99, (qMin(filledCurrent, filledTarget) * 100) / filledTarget)
                              : 0;
    return qMin(99, (lineScore + fillScore) / 2);
}

bool GameSession::isSolved() const
{
    return m_solved;
}

bool GameSession::canUndo() const
{
    return !m_undo.isEmpty();
}

bool GameSession::canRedo() const
{
    return !m_redo.isEmpty();
}

int GameSession::hintsUsed() const
{
    return m_hintsUsed;
}

GameSession::SessionSnapshot GameSession::snapshot() const
{
    return {m_cells, m_automaticCrosses, m_retractedCrosses};
}

bool GameSession::restoreSnapshot(const SessionSnapshot &snapshot, int hintsUsed)
{
    const int n = m_puzzle.size;
    if (n <= 0 || snapshot.cells.size() != n * n || snapshot.automaticCrosses.size() != n * n ||
        snapshot.retractedCrosses.size() != n * n)
        return false;
    m_cells = snapshot.cells;
    m_automaticCrosses = snapshot.automaticCrosses;
    m_retractedCrosses = snapshot.retractedCrosses;
    syncLineSatisfactionCache();
    if (hintsUsed >= 0)
        m_hintsUsed = hintsUsed;
    m_undo.clear();
    m_redo.clear();
    m_inStroke = false;
    m_strokeChanged = false;
    m_solved = checkSolved();
    emit boardChanged();
    emit historyChanged();
    return true;
}

void GameSession::beginStroke()
{
    if (m_solved || m_puzzle.size <= 0)
        return;
    m_undo.append(snapshot());
    m_redo.clear();
    m_inStroke = true;
    m_strokeChanged = false;
}

bool GameSession::paintCell(int row, int col, CellState target)
{
    const int n = m_puzzle.size;
    if (m_solved || row < 0 || col < 0 || row >= n || col >= n)
        return false;

    const int idx = row * n + col;
    if (m_cells.at(idx) == target)
        return false;

    m_cells[idx] = target;
    m_automaticCrosses[idx] = false;
    m_retractedCrosses[idx] = false;
    m_strokeChanged = true;
    if (m_autoCross)
        applyAutoCross();

    emit boardChanged();
    return true;
}

void GameSession::endStroke()
{
    if (!m_inStroke)
        return;
    m_inStroke = false;

    if (!m_strokeChanged) {
        if (!m_undo.isEmpty())
            m_undo.removeLast();
        emit historyChanged();
        return;
    }

    const bool newlySolved = !m_solved && checkSolved();
    if (newlySolved)
        m_solved = true;

    emitStateChanges(newlySolved);
}

void GameSession::undo()
{
    if (m_undo.isEmpty())
        return;
    m_redo.append(snapshot());
    const SessionSnapshot previous = m_undo.takeLast();
    m_cells = previous.cells;
    m_automaticCrosses = previous.automaticCrosses;
    m_retractedCrosses = previous.retractedCrosses;
    syncLineSatisfactionCache();
    m_solved = checkSolved();
    emit boardChanged();
    emit historyChanged();
}

void GameSession::redo()
{
    if (m_redo.isEmpty())
        return;
    m_undo.append(snapshot());
    const SessionSnapshot next = m_redo.takeLast();
    m_cells = next.cells;
    m_automaticCrosses = next.automaticCrosses;
    m_retractedCrosses = next.retractedCrosses;
    syncLineSatisfactionCache();
    const bool newlySolved = !m_solved && checkSolved();
    m_solved = checkSolved();
    emitStateChanges(newlySolved);
}

void GameSession::reset()
{
    if (m_puzzle.size <= 0)
        return;
    m_undo.append(snapshot());
    m_redo.clear();
    m_cells.fill(CellState::Unknown);
    m_automaticCrosses.fill(false);
    m_retractedCrosses.fill(false);
    m_solved = false;
    syncLineSatisfactionCache();
    if (m_autoCross)
        applyAutoCross();
    emit boardChanged();
    emit historyChanged();
}

QPoint GameSession::applyHint()
{
    const int n = m_puzzle.size;
    if (m_solved || n <= 0)
        return {-1, -1};

    // Prefer correcting an explicit mistake first, then filling a target cell,
    // then crossing out a blank cell.
    int mistakeRow = -1;
    int mistakeCol = -1;
    int fillRow = -1;
    int fillCol = -1;
    int crossRow = -1;
    int crossCol = -1;

    for (int row = 0; row < n; ++row) {
        for (int col = 0; col < n; ++col) {
            const CellState expected = m_puzzle.isFilled(row, col)
                                           ? CellState::Filled
                                           : CellState::Crossed;
            const CellState actual = cellAt(row, col);
            if (actual == expected)
                continue;
            if (actual != CellState::Unknown && mistakeRow < 0) {
                mistakeRow = row;
                mistakeCol = col;
            } else if (expected == CellState::Filled && fillRow < 0) {
                fillRow = row;
                fillCol = col;
            } else if (expected == CellState::Crossed && crossRow < 0) {
                crossRow = row;
                crossCol = col;
            }
        }
    }

    int targetRow = -1;
    int targetCol = -1;
    if (mistakeRow >= 0) {
        targetRow = mistakeRow;
        targetCol = mistakeCol;
    } else if (fillRow >= 0) {
        targetRow = fillRow;
        targetCol = fillCol;
    } else if (crossRow >= 0) {
        targetRow = crossRow;
        targetCol = crossCol;
    } else {
        return {-1, -1};
    }

    const CellState expected = m_puzzle.isFilled(targetRow, targetCol)
                                   ? CellState::Filled
                                   : CellState::Crossed;
    beginStroke();
    paintCell(targetRow, targetCol, expected);
    ++m_hintsUsed;
    endStroke();
    emit hintApplied(targetRow, targetCol);
    return {targetCol, targetRow};
}

bool GameSession::applyAutoCross()
{
    const int n = m_puzzle.size;
    bool anyChanged = false;

    for (int pass = 0; pass < 2; ++pass) {
        const bool isRow = pass == 0;
        for (int index = 0; index < n; ++index) {
            const bool satisfied = isLineSatisfied(isRow, index);
            const bool wasSatisfied = isRow ? m_rowWasSatisfied.at(index)
                                            : m_colWasSatisfied.at(index);
            if (satisfied == wasSatisfied)
                continue;

            for (int cellIndex = 0; cellIndex < n; ++cellIndex) {
                const int row = isRow ? index : cellIndex;
                const int col = isRow ? cellIndex : index;
                const int gridIndex = row * n + col;
                if (satisfied) {
                    m_retractedCrosses[gridIndex] = false;
                } else if (m_automaticCrosses.at(gridIndex) &&
                           m_cells.at(gridIndex) == CellState::Crossed) {
                    m_cells[gridIndex] = CellState::Unknown;
                    m_automaticCrosses[gridIndex] = false;
                    m_retractedCrosses[gridIndex] = true;
                    anyChanged = true;
                }
            }
        }
    }

    bool changed = true;
    while (changed) {
        changed = false;
        for (int pass = 0; pass < 2; ++pass) {
            const bool isRow = pass == 0;
            for (int index = 0; index < n; ++index) {
                if (!isLineSatisfied(isRow, index))
                    continue;
                for (int cellIndex = 0; cellIndex < n; ++cellIndex) {
                    const int row = isRow ? index : cellIndex;
                    const int col = isRow ? cellIndex : index;
                    const int gridIndex = row * n + col;
                    CellState &cell = m_cells[gridIndex];
                    if (cell == CellState::Unknown && !m_retractedCrosses.at(gridIndex)) {
                        cell = CellState::Crossed;
                        m_automaticCrosses[gridIndex] = true;
                        changed = true;
                        anyChanged = true;
                    }
                }
            }
        }
    }
    syncLineSatisfactionCache();
    return anyChanged;
}

void GameSession::syncLineSatisfactionCache()
{
    const int n = m_puzzle.size;
    m_rowWasSatisfied = QVector<bool>(n, false);
    m_colWasSatisfied = QVector<bool>(n, false);
    for (int i = 0; i < n; ++i) {
        m_rowWasSatisfied[i] = isLineSatisfied(true, i);
        m_colWasSatisfied[i] = isLineSatisfied(false, i);
    }
}

bool GameSession::checkSolved() const
{
    const int n = m_puzzle.size;
    if (n <= 0 || m_cells.size() != n * n)
        return false;

    for (int row = 0; row < n; ++row) {
        for (int col = 0; col < n; ++col) {
            const bool shouldFill = m_puzzle.isFilled(row, col);
            const bool isFill = (cellAt(row, col) == CellState::Filled);
            if (shouldFill != isFill)
                return false;
        }
    }
    return true;
}

void GameSession::emitStateChanges(bool newlySolved)
{
    emit boardChanged();
    emit historyChanged();
    if (newlySolved)
        emit puzzleSolved();
}

}  // namespace nonetgrid
