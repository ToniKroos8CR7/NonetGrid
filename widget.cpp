#include "widget.h"

#include "gamepage.h"
#include "puzzle.h"
#include "referencepage.h"

#include <QStackedWidget>
#include <QVBoxLayout>

Widget::Widget(QWidget *parent)
    : QWidget(parent)
{
    setWindowTitle(QStringLiteral("NonetGrid - 数独填空"));
    resize(564, 1000);
    setMinimumSize(420, 420);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    m_stack = new QStackedWidget;
    layout->addWidget(m_stack);

    m_coverPage = new ReferencePage(ReferencePage::Cover, QStringLiteral(":/images/cover.png"));
    m_difficultyPage = new ReferencePage(ReferencePage::Difficulty,
                                         QStringLiteral(":/images/difficulty.png"));
    m_stack->addWidget(m_coverPage);
    m_stack->addWidget(m_difficultyPage);

    const QStringList levelImages = {
        QStringLiteral(":/images/level-easy.jpg"), QStringLiteral(":/images/level-medium.jpg"),
        QStringLiteral(":/images/level-hard.jpg"), QStringLiteral(":/images/level-master.jpg")
    };
    for (int difficulty = 0; difficulty < 4; ++difficulty) {
        auto *page = new ReferencePage(ReferencePage::Level, levelImages.at(difficulty));
        const QList<Puzzle> puzzles = PuzzleLibrary::puzzles(difficulty);
        QVector<bool> available;
        for (const Puzzle &puzzle : puzzles)
            available.append(puzzle.available);
        page->setAvailableLevels(available);
        m_levelPages[difficulty] = page;
        m_stack->addWidget(page);
        connect(page, &ReferencePage::backRequested, this, [this] {
            resize(564, 1000);
            m_stack->setCurrentWidget(m_difficultyPage);
        });
        connect(page, &ReferencePage::levelSelected, this,
                [this, difficulty](int level) { openPuzzle(difficulty, level); });
    }

    m_gamePage = new GamePage;
    m_stack->addWidget(m_gamePage);
    connect(m_coverPage, &ReferencePage::startRequested, this, [this] {
        m_stack->setCurrentWidget(m_difficultyPage);
    });
    connect(m_difficultyPage, &ReferencePage::backRequested, this, [this] {
        m_stack->setCurrentWidget(m_coverPage);
    });
    connect(m_difficultyPage, &ReferencePage::difficultySelected, this, [this](int difficulty) {
        m_currentDifficulty = difficulty;
        resize(700, 700);
        m_stack->setCurrentWidget(m_levelPages[difficulty]);
    });
    connect(m_gamePage, &GamePage::backRequested, this, [this] {
        resize(700, 700);
        m_stack->setCurrentWidget(m_levelPages[m_currentDifficulty]);
    });
    m_stack->setCurrentWidget(m_coverPage);
}

void Widget::openPuzzle(int difficulty, int level)
{
    const QList<Puzzle> puzzles = PuzzleLibrary::puzzles(difficulty);
    if (level < 0 || level >= puzzles.size())
        return;
    const Puzzle &puzzle = puzzles.at(level);
    if (!puzzle.available || puzzle.rows.size() != puzzle.size)
        return;
    m_currentDifficulty = difficulty;
    resize(564, 1000);
    m_gamePage->setPuzzle(puzzle);
    m_stack->setCurrentWidget(m_gamePage);
}
