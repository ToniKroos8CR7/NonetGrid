#include "ui/pages/LevelSelectPage.h"

#include "audio/PianoAudioEngine.h"
#include "core/model/PuzzleLibrary.h"
#include "core/storage/ProgressStore.h"
#include "theme/MonumentTheme.h"
#include "ui/components/IsometricPreview.h"
#include "ui/components/MonumentButton.h"
#include "ui/components/MonumentCard.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QVBoxLayout>

namespace nonetgrid {

LevelSelectPage::LevelSelectPage(ProgressStore *progressStore, QWidget *parent)
    : QWidget(parent), m_progressStore(progressStore)
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(26, 22, 26, 40);
    root->setSpacing(12);

    // Sparse floating header
    auto *header = new QHBoxLayout;
    m_backBtn = new MonumentButton(QString(), MonumentButton::Variant::CircleStone);
    m_backBtn->setFixedSize(42, 42);
    m_backBtn->setMonumentIcon(MonumentIcon::Back);

    auto *titleCol = new QVBoxLayout;
    titleCol->setSpacing(2);
    m_headerTitle = new QLabel;
    m_headerTitle->setAlignment(Qt::AlignCenter);
    m_headerTitle->setFont(MonumentTheme::uiFont(21, QFont::Medium));

    m_sizeLabel = new QLabel;
    m_sizeLabel->setAlignment(Qt::AlignCenter);
    m_sizeLabel->setFont(MonumentTheme::tabularFont(12, QFont::Normal));

    titleCol->addWidget(m_headerTitle);
    titleCol->addWidget(m_sizeLabel);

    auto *spacer = new QWidget;
    spacer->setFixedSize(42, 42);

    header->addWidget(m_backBtn);
    header->addStretch();
    header->addLayout(titleCol);
    header->addStretch();
    header->addWidget(spacer);
    root->addLayout(header);

    root->addStretch(2);

    // Three tall airy tablets — single click opens immediately!
    auto *cardsRow = new QHBoxLayout;
    cardsRow->setSpacing(12);

    static const char *romans[3] = {"I", "II", "III"};
    for (int i = 0; i < 3; ++i) {
        auto *card = new MonumentCard;
        card->setInteractive(true);
        card->setCornerRadius(24.0);
        card->setFixedHeight(278);

        auto *cardLayout = new QVBoxLayout(card);
        cardLayout->setContentsMargins(16, 24, 16, 22);
        cardLayout->setSpacing(12);

        auto *indexLabel = new QLabel(QLatin1String(romans[i]));
        indexLabel->setAlignment(Qt::AlignCenter);
        indexLabel->setFont(MonumentTheme::serifDisplayFont(16, QFont::Normal));
        cardLayout->addWidget(indexLabel);

        auto *preview = new IsometricPreview;
        preview->setFixedSize(108, 108);
        cardLayout->addWidget(preview, 0, Qt::AlignCenter);

        auto *title = new QLabel;
        title->setAlignment(Qt::AlignCenter);
        title->setFont(MonumentTheme::uiFont(16, QFont::DemiBold));
        cardLayout->addWidget(title);

        auto *timeLabel = new QLabel;
        timeLabel->setAlignment(Qt::AlignCenter);
        timeLabel->setFont(MonumentTheme::tabularFont(12, QFont::Normal));
        cardLayout->addWidget(timeLabel);

        m_cards.append(card);
        m_previews.append(preview);
        m_indexLabels.append(indexLabel);
        m_cardTitles.append(title);
        m_cardTime.append(timeLabel);
        cardsRow->addWidget(card, 1);

        connect(card, &MonumentCard::clicked, this, [this, i] {
            if (i < m_puzzles.size()) {
                PianoAudioEngine::instance().playUiClick();
                emit puzzleSelected(m_puzzles.at(i));
            }
        });
    }

    root->addLayout(cardsRow);
    root->addStretch(3);

    connect(m_backBtn, &MonumentButton::clicked, this, &LevelSelectPage::backRequested);
    if (m_progressStore) {
        connect(m_progressStore, &ProgressStore::progressChanged,
                this, &LevelSelectPage::refresh);
    }
}

void LevelSelectPage::setDifficulty(Difficulty difficulty)
{
    m_difficulty = difficulty;
    m_puzzles = PuzzleLibrary::puzzles(difficulty);
    refresh();
}

void LevelSelectPage::setAnimationsEnabled(bool enabled)
{
    m_backBtn->setAnimationsEnabled(enabled);
    for (MonumentCard *card : m_cards)
        card->setAnimationsEnabled(enabled);
}

void LevelSelectPage::refresh()
{
    const DifficultyInfo info = Puzzle::infoFor(m_difficulty);
    const ChapterPalette pal = MonumentTheme::paletteFor(m_difficulty);

    m_backBtn->setChapterPalette(pal);

    m_headerTitle->setText(QStringLiteral("%1 · %2").arg(info.chapterRoman, info.monumentTitle));
    m_headerTitle->setStyleSheet(QStringLiteral("color: %1; letter-spacing: 3px;")
                                     .arg(pal.inkPrimary.name()));
    m_sizeLabel->setText(QStringLiteral("%1 × %1").arg(info.gridSize));
    m_sizeLabel->setStyleSheet(QStringLiteral("color: %1; letter-spacing: 2px;")
                                   .arg(pal.inkMuted.name()));

    for (int i = 0; i < m_cards.size(); ++i) {
        const bool hasPuzzle = i < m_puzzles.size();
        m_cards.at(i)->setVisible(hasPuzzle);
        if (!hasPuzzle)
            continue;

        const Puzzle &puzzle = m_puzzles.at(i);
        const PuzzleRecord rec = m_progressStore
                                     ? m_progressStore->recordFor(puzzle.id)
                                     : PuzzleRecord{};

        m_cards.at(i)->setChapterPalette(pal);
        m_previews.at(i)->setPuzzle(puzzle);
        m_previews.at(i)->setRevealed(rec.solved);
        m_indexLabels.at(i)->setStyleSheet(QStringLiteral("color: %1;").arg(pal.accentDeep.name()));
        m_cardTitles.at(i)->setText(puzzle.title);
        m_cardTitles.at(i)->setStyleSheet(QStringLiteral("color: %1;").arg(pal.inkPrimary.name()));

        if (rec.solved) {
            m_cardTime.at(i)->setText(MonumentTheme::formatDuration(rec.bestSeconds));
            m_cardTime.at(i)->setStyleSheet(QStringLiteral("color: %1;").arg(pal.accentDeep.name()));
        } else {
            m_cardTime.at(i)->setText(QStringLiteral("◇"));
            m_cardTime.at(i)->setStyleSheet(QStringLiteral("color: %1;").arg(pal.inkMuted.name()));
        }
    }
}

}  // namespace nonetgrid
