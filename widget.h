#pragma once

#include <QWidget>

class GamePage;
class QStackedWidget;
class ReferencePage;

class Widget : public QWidget
{
    Q_OBJECT

public:
    explicit Widget(QWidget *parent = nullptr);

private:
    void openPuzzle(int difficulty, int level);

    QStackedWidget *m_stack;
    ReferencePage *m_coverPage;
    ReferencePage *m_difficultyPage;
    ReferencePage *m_levelPages[4];
    GamePage *m_gamePage;
    int m_currentDifficulty = 0;
};
