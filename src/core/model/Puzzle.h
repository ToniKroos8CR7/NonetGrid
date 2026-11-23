#pragma once

#include <QString>
#include <QStringList>
#include <QVector>

namespace nonetgrid {

enum class Difficulty : int {
    Easy = 0,
    Medium = 1,
    Hard = 2,
    Master = 3
};

struct DifficultyInfo {
    Difficulty level = Difficulty::Easy;
    QString key;
    QString chapterRoman;
    QString name;
    QString monumentTitle;
    QString subtitle;
    int gridSize = 8;
};

struct Puzzle {
    QString id;
    QString title;
    Difficulty difficulty = Difficulty::Easy;
    int size = 0;
    QStringList rows;
    bool valid = false;

    bool isFilled(int row, int col) const;
    QVector<QVector<int>> rowClues() const;
    QVector<QVector<int>> columnClues() const;

    static QVector<int> computeLineClues(const QString &line);
    static QString difficultyName(Difficulty difficulty);
    static int gridSizeFor(Difficulty difficulty);
    static DifficultyInfo infoFor(Difficulty difficulty);
    static QVector<DifficultyInfo> allDifficulties();
};

}  // namespace nonetgrid
