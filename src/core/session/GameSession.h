#pragma once

#include "core/model/Puzzle.h"

#include <QObject>
#include <QPoint>
#include <QVector>

namespace nonetgrid {

enum class CellState : int {
    Unknown = 0,
    Filled = 1,
    Crossed = 2
};

class GameSession : public QObject
{
    Q_OBJECT

public:
    struct SessionSnapshot {
        QVector<CellState> cells;
        QVector<bool> automaticCrosses;
        QVector<bool> retractedCrosses;
    };

    explicit GameSession(QObject *parent = nullptr);

    void loadPuzzle(const Puzzle &puzzle);
    const Puzzle &puzzle() const;

    void setAutoCross(bool enabled);
    bool autoCross() const;

    int size() const;
    CellState cellAt(int row, int col) const;
    const QVector<QVector<int>> &rowClues() const;
    const QVector<QVector<int>> &columnClues() const;

    bool isLineSatisfied(bool isRow, int index) const;
    int satisfiedLineCount() const;
    int totalLineCount() const;
    int progressPercent() const;

    /// Cell-accurate progress: correctly filled target cells / all target cells.
    int filledCorrectCount() const;
    int filledTargetCount() const;
    int fillProgressPercent() const;

    bool isSolved() const;
    bool canUndo() const;
    bool canRedo() const;
    int hintsUsed() const;
    SessionSnapshot snapshot() const;
    bool restoreSnapshot(const SessionSnapshot &snapshot, int hintsUsed = -1);

    void beginStroke();
    bool paintCell(int row, int col, CellState target);
    void endStroke();

    void undo();
    void redo();
    void reset();
    QPoint applyHint();

signals:
    void boardChanged();
    void historyChanged();
    void hintApplied(int row, int col);
    void puzzleSolved();

private:
    bool applyAutoCross();
    bool checkSolved() const;
    void syncLineSatisfactionCache();
    void emitStateChanges(bool newlySolved);

    Puzzle m_puzzle;
    QVector<CellState> m_cells;
    QVector<QVector<int>> m_rowClues;
    QVector<QVector<int>> m_colClues;
    QVector<SessionSnapshot> m_undo;
    QVector<SessionSnapshot> m_redo;
    QVector<bool> m_automaticCrosses;
    QVector<bool> m_retractedCrosses;
    QVector<bool> m_rowWasSatisfied;
    QVector<bool> m_colWasSatisfied;
    bool m_autoCross = true;
    bool m_solved = false;
    bool m_inStroke = false;
    bool m_strokeChanged = false;
    int m_hintsUsed = 0;
};

}  // namespace nonetgrid
