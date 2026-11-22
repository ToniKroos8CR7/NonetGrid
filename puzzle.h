#pragma once

#include <QList>
#include <QString>
#include <QStringList>
#include <QVector>

struct Puzzle
{
    QString title;
    int difficulty = 0;
    int size = 0;
    QStringList rows;
    bool available = false;
};

class PuzzleLibrary
{
public:
    static QList<Puzzle> puzzles(int difficulty);
    static QString difficultyName(int difficulty);
    static int gridSize(int difficulty);
    static QVector<int> clues(const QString &line);

private:
    static QList<Puzzle> all();
};
