#pragma once

#include "core/model/Puzzle.h"

#include <QList>
#include <QString>

namespace nonetgrid {

class PuzzleLibrary
{
public:
    static const QList<Puzzle> &all();
    static QList<Puzzle> puzzles(Difficulty difficulty);
    static Puzzle byId(const QString &id);
    static Puzzle nextPuzzle(const Puzzle &current);
};

}  // namespace nonetgrid
