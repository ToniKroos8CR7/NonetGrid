#pragma once

#include <QList>
#include <QStringList>
#include <QVector>

namespace nonetgrid {

class NonogramSolver
{
public:
    using ClueList = QVector<QVector<int>>;

    static QStringList lineCandidates(const QVector<int> &clues, int size);
    static QList<QStringList> solve(int size, const ClueList &rowClues,
                                    const ClueList &columnClues, int maxSolutions = 2);
    static int countSolutions(int size, const ClueList &rowClues,
                              const ClueList &columnClues, int maxSolutions = 2);
    static bool hasUniqueSolution(int size, const QStringList &rows);
};

}  // namespace nonetgrid
