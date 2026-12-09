#pragma once

#include "core/model/Puzzle.h"

#include <QPointF>
#include <QVector>
#include <QWidget>

class QLabel;

namespace nonetgrid {

class MonumentButton;
class ProgressStore;

class DifficultyPage : public QWidget
{
    Q_OBJECT

public:
    explicit DifficultyPage(ProgressStore *progressStore, QWidget *parent = nullptr);

    void refreshProgress();
    void setAnimationsEnabled(bool enabled);
    void setRandomMode(bool enabled);
    bool randomMode() const;

signals:
    void backRequested();
    void difficultySelected(Difficulty difficulty, const QPointF &bridgeDirection);

private:
    ProgressStore *m_progressStore = nullptr;
    MonumentButton *m_backBtn = nullptr;
    QLabel *m_titleLabel = nullptr;
    QVector<QWidget *> m_islands;
    bool m_randomMode = false;
};

}  // namespace nonetgrid
