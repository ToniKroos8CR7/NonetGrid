#pragma once

#include "puzzle.h"

#include <QWidget>

class BoardWidget : public QWidget
{
    Q_OBJECT

public:
    enum CellState { Unknown, Filled, Crossed };

    explicit BoardWidget(QWidget *parent = nullptr);

    void setPuzzle(const Puzzle &puzzle);
    void setCrossMode(bool crossMode);
    bool crossMode() const;
    void reset();
    void undo();
    void redo();
    void hint();
    bool canUndo() const;
    bool canRedo() const;
    QSize sizeHint() const override;

signals:
    void changed();
    void solved();

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *event) override;

private:
    struct Geometry {
        double cell = 0;
        double left = 0;
        double top = 0;
        double x = 0;
        double y = 0;
    };

    Geometry geometry() const;
    int cellAt(const QPointF &position) const;
    void beginAction();
    void paintCell(int index, CellState state);
    void finishAction();
    void applyAutoCross();
    bool lineSatisfied(bool row, int index) const;
    bool isComplete() const;
    void updateHistoryState();

    Puzzle m_puzzle;
    QVector<int> m_cells;
    QVector<QVector<int>> m_rowClues;
    QVector<QVector<int>> m_colClues;
    QVector<QVector<int>> m_undo;
    QVector<QVector<int>> m_redo;
    bool m_crossMode = false;
    bool m_solved = false;
    bool m_dragging = false;
    bool m_actionChanged = false;
    CellState m_dragState = Filled;
    int m_lastCell = -1;
    int m_hoverCell = -1;
};
