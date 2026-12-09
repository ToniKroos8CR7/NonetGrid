#pragma once

#include "core/model/Puzzle.h"

namespace nonetgrid {

class RandomPuzzleGenerator
{
public:
    static Puzzle generate(Difficulty difficulty);
    static Puzzle generate(Difficulty difficulty, quint32 seed);
};

}  // namespace nonetgrid
