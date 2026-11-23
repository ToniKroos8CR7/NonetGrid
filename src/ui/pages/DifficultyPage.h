#pragma once

#include "core/model/Puzzle.h"

#include <QPointF>
#include <QVector>
#include <QWidget>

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

signals:
    void backRequested();
    void difficultySelected(Difficulty difficulty, const QPointF &bridgeDirection);

private:
    ProgressStore *m_progressStore = nullptr;
    MonumentButton *m_backBtn = nullptr;
    QVector<QWidget *> m_islands;
};

}  // namespace nonetgrid
