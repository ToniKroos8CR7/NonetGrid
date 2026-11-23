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

    bool isSolved() const;
    bool canUndo() const;
    bool canRedo() const;
    int hintsUsed() const;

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
    void emitStateChanges(bool newlySolved);

    Puzzle m_puzzle;
    QVector<CellState> m_cells;
    QVector<QVector<int>> m_rowClues;
    QVector<QVector<int>> m_colClues;
    QVector<QVector<CellState>> m_undo;
    QVector<QVector<CellState>> m_redo;
    bool m_autoCross = true;
    bool m_solved = false;
    bool m_inStroke = false;
    bool m_strokeChanged = false;
    int m_hintsUsed = 0;
};

}  // namespace nonetgrid
