#include "core/solver/NonogramSolver.h"

#include "core/model/Puzzle.h"

#include <utility>

namespace nonetgrid {
namespace {

using LineOptions = QVector<QStringList>;
using Grid = QVector<int>;

QString lineAt(const Grid &grid, int size, int index, bool row)
{
    QString line(size, QLatin1Char('.'));
    for (int i = 0; i < size; ++i) {
        const int cell = row ? grid.at(index * size + i) : grid.at(i * size + index);
        if (cell == 1)
            line[i] = QLatin1Char('#');
        else if (cell == -1)
            line[i] = QLatin1Char('?');
    }
    return line;
}

bool propagate(Grid &grid, LineOptions &rowOptions, LineOptions &colOptions, int size)
{
    bool changed = true;
    while (changed) {
        changed = false;
        for (int pass = 0; pass < 2; ++pass) {
            const bool row = (pass == 0);
            LineOptions &allOptions = row ? rowOptions : colOptions;
            for (int index = 0; index < size; ++index) {
                const QString known = lineAt(grid, size, index, row);
                QStringList filtered;
                for (const QString &candidate : std::as_const(allOptions[index])) {
                    bool matches = true;
                    for (int i = 0; i < size; ++i) {
                        if (known.at(i) != QLatin1Char('?') && known.at(i) != candidate.at(i)) {
                            matches = false;
                            break;
                        }
                    }
                    if (matches)
                        filtered.append(candidate);
                }
                if (filtered.isEmpty())
                    return false;
                allOptions[index] = filtered;

                for (int i = 0; i < size; ++i) {
                    const QChar first = filtered.first().at(i);
                    bool common = true;
                    for (const QString &candidate : std::as_const(filtered)) {
                        if (candidate.at(i) != first) {
                            common = false;
                            break;
                        }
                    }
                    if (!common)
                        continue;
                    const int value = (first == QLatin1Char('#')) ? 1 : 0;
                    int &cell = row ? grid[index * size + i] : grid[i * size + index];
                    if (cell != -1 && cell != value)
                        return false;
                    if (cell == -1) {
                        cell = value;
                        changed = true;
                    }
                }
            }
        }
    }
    return true;
}

void search(Grid grid, LineOptions rowOptions, LineOptions colOptions,
            int size, int maxSolutions, QList<QStringList> &solutions)
{
    if (solutions.size() >= maxSolutions || !propagate(grid, rowOptions, colOptions, size))
        return;

    if (!grid.contains(-1)) {
        QStringList rows;
        rows.reserve(size);
        for (int row = 0; row < size; ++row)
            rows.append(lineAt(grid, size, row, true));
        solutions.append(rows);
        return;
    }

    bool chooseRow = true;
    int chosen = -1;
    int fewest = size + 1;
    for (int pass = 0; pass < 2; ++pass) {
        const LineOptions &options = (pass == 0) ? rowOptions : colOptions;
        for (int i = 0; i < size; ++i) {
            if (options.at(i).size() > 1 && options.at(i).size() < fewest) {
                chooseRow = (pass == 0);
                chosen = i;
                fewest = options.at(i).size();
            }
        }
    }
    if (chosen < 0)
        return;

    const QStringList choices = chooseRow ? rowOptions.at(chosen) : colOptions.at(chosen);
    for (const QString &choice : choices) {
        Grid nextGrid = grid;
        for (int i = 0; i < size; ++i) {
            const int value = (choice.at(i) == QLatin1Char('#')) ? 1 : 0;
            if (chooseRow)
                nextGrid[chosen * size + i] = value;
            else
                nextGrid[i * size + chosen] = value;
        }
        LineOptions nextRows = rowOptions;
        LineOptions nextCols = colOptions;
        (chooseRow ? nextRows : nextCols)[chosen] = {choice};
        search(nextGrid, nextRows, nextCols, size, maxSolutions, solutions);
        if (solutions.size() >= maxSolutions)
            return;
    }
}

}  // namespace

QStringList NonogramSolver::lineCandidates(const QVector<int> &clues, int size)
{
    QStringList result;
    const QString emptyLine(size, QLatin1Char('.'));
    if (clues.isEmpty()) {
        result.append(emptyLine);
        return result;
    }

    auto place = [&](auto &&self, int group, int start, const QString &current) -> void {
        if (group == clues.size()) {
            result.append(current);
            return;
        }
        int remaining = 0;
        for (int i = group; i < clues.size(); ++i)
            remaining += clues.at(i) + 1;
        --remaining;
        const int lastStart = size - remaining;
        for (int position = start; position <= lastStart; ++position) {
            QString candidate = current;
            for (int i = 0; i < clues.at(group); ++i)
                candidate[position + i] = QLatin1Char('#');
            self(self, group + 1, position + clues.at(group) + 1, candidate);
        }
    };

    place(place, 0, 0, emptyLine);
    return result;
}

QList<QStringList> NonogramSolver::solve(int size, const ClueList &rowClues,
                                         const ClueList &columnClues, int maxSolutions)
{
    if (size <= 0 || rowClues.size() != size || columnClues.size() != size || maxSolutions <= 0)
        return {};

    LineOptions rowOptions;
    LineOptions columnOptions;
    rowOptions.reserve(size);
    columnOptions.reserve(size);
    for (const QVector<int> &clues : rowClues)
        rowOptions.append(lineCandidates(clues, size));
    for (const QVector<int> &clues : columnClues)
        columnOptions.append(lineCandidates(clues, size));

    QList<QStringList> solutions;
    search(Grid(size * size, -1), rowOptions, columnOptions, size, maxSolutions, solutions);
    return solutions;
}

int NonogramSolver::countSolutions(int size, const ClueList &rowClues,
                                   const ClueList &columnClues, int maxSolutions)
{
    return solve(size, rowClues, columnClues, maxSolutions).size();
}

bool NonogramSolver::hasUniqueSolution(int size, const QStringList &rows)
{
    if (size <= 0 || rows.size() != size)
        return false;
    Puzzle temp;
    temp.size = size;
    temp.rows = rows;
    return countSolutions(size, temp.rowClues(), temp.columnClues(), 2) == 1;
}

}  // namespace nonetgrid
