#pragma once

#include "core/model/Puzzle.h"

#include <QVector>
#include <QWidget>

class QLabel;

namespace nonetgrid {

class IsometricPreview;
class MonumentButton;
class MonumentCard;
class ProgressStore;

class LevelSelectPage : public QWidget
{
    Q_OBJECT

public:
    explicit LevelSelectPage(ProgressStore *progressStore, QWidget *parent = nullptr);

    void setDifficulty(Difficulty difficulty);
    void refresh();
    void setAnimationsEnabled(bool enabled);

signals:
    void backRequested();
    void puzzleSelected(const Puzzle &puzzle);

private:
    ProgressStore *m_progressStore = nullptr;
    Difficulty m_difficulty = Difficulty::Easy;
    QList<Puzzle> m_puzzles;

    MonumentButton *m_backBtn = nullptr;
    QLabel *m_headerTitle = nullptr;
    QLabel *m_sizeLabel = nullptr;

    QVector<MonumentCard *> m_cards;
    QVector<IsometricPreview *> m_previews;
    QVector<QLabel *> m_indexLabels;
    QVector<QLabel *> m_cardTitles;
    QVector<QLabel *> m_cardTime;
};

}  // namespace nonetgrid
