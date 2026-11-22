#pragma once

#include "puzzle.h"

#include <QWidget>

class BoardWidget;
class QLabel;
class QPushButton;
class QTimer;

class GamePage : public QWidget
{
    Q_OBJECT

public:
    explicit GamePage(QWidget *parent = nullptr);
    void setPuzzle(const Puzzle &puzzle);

signals:
    void backRequested();

protected:
    void paintEvent(QPaintEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

private:
    BoardWidget *m_board;
    QLabel *m_titleLabel;
    QLabel *m_timeLabel;
    QPushButton *m_undoButton;
    QPushButton *m_redoButton;
    QPushButton *m_fillButton;
    QPushButton *m_crossButton;
    QWidget *m_successOverlay;
    QTimer *m_timer;
    int m_seconds = 0;
};
