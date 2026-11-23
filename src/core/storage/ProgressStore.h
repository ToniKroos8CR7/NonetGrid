#pragma once

#include "core/model/Puzzle.h"

#include <QObject>
#include <QString>

namespace nonetgrid {

struct PuzzleRecord {
    bool solved = false;
    int bestSeconds = -1;
    int bestHints = 0;
};

struct AppSettings {
    bool autoCross = true;
    bool crosshairHighlight = true;
    bool animatedBackdrop = true;
    bool soundEnabled = true;
};

class ProgressStore : public QObject
{
    Q_OBJECT

public:
    explicit ProgressStore(QObject *parent = nullptr);
    explicit ProgressStore(const QString &iniFilePath, QObject *parent = nullptr);

    PuzzleRecord recordFor(const QString &puzzleId) const;
    bool recordCompletion(const QString &puzzleId, int seconds, int hintsUsed);

    int solvedCount() const;
    int solvedCountFor(Difficulty difficulty) const;

    AppSettings settings() const;
    void setAutoCross(bool enabled);
    void setCrosshairHighlight(bool enabled);
    void setAnimatedBackdrop(bool enabled);
    void setSoundEnabled(bool enabled);
    void resetAllProgress();

signals:
    void progressChanged();
    void settingsChanged();

private:
    QString m_customFilePath;
};

}  // namespace nonetgrid
