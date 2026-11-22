#include "puzzle.h"

#include <QDebug>

#include <utility>

namespace {
Puzzle scaledPuzzle(const QString &title, int difficulty, const QStringList &source)
{
    Puzzle puzzle;
    puzzle.title = title;
    puzzle.difficulty = difficulty;
    puzzle.size = source.size() * 2;
    for (const QString &line : source) {
        QString scaled;
        for (const QChar cell : line) {
            scaled.append(cell);
            scaled.append(cell);
        }
        puzzle.rows << scaled << scaled;
    }
    return puzzle;
}

using ClueList = QVector<QVector<int>>;
using LineOptions = QVector<QStringList>;
using Grid = QVector<int>;

QStringList lineCandidates(const QVector<int> &clues, int size)
{
    QStringList result;
    QString line(size, QLatin1Char('.'));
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
    if (clues.isEmpty())
        result.append(line);
    else
        place(place, 0, 0, line);
    return result;
}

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
            const bool row = pass == 0;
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
                    const int value = first == QLatin1Char('#') ? 1 : 0;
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

void solve(Grid grid, LineOptions rowOptions, LineOptions colOptions,
           int size, QList<QStringList> &solutions)
{
    if (solutions.size() >= 2 || !propagate(grid, rowOptions, colOptions, size))
        return;
    if (!grid.contains(-1)) {
        QStringList rows;
        for (int row = 0; row < size; ++row)
            rows.append(lineAt(grid, size, row, true));
        solutions.append(rows);
        return;
    }

    bool chooseRow = true;
    int chosen = -1;
    int fewest = size + 1;
    for (int pass = 0; pass < 2; ++pass) {
        const LineOptions &options = pass == 0 ? rowOptions : colOptions;
        for (int i = 0; i < size; ++i) {
            if (options.at(i).size() > 1 && options.at(i).size() < fewest) {
                chooseRow = pass == 0;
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
            const int value = choice.at(i) == QLatin1Char('#') ? 1 : 0;
            if (chooseRow)
                nextGrid[chosen * size + i] = value;
            else
                nextGrid[i * size + chosen] = value;
        }
        LineOptions nextRows = rowOptions;
        LineOptions nextCols = colOptions;
        (chooseRow ? nextRows : nextCols)[chosen] = {choice};
        solve(nextGrid, nextRows, nextCols, size, solutions);
        if (solutions.size() >= 2)
            return;
    }
}

Puzzle cluePuzzle(const QString &title, int difficulty, int size,
                  const ClueList &rowClues, const ClueList &columnClues)
{
    LineOptions rowOptions;
    LineOptions columnOptions;
    for (const QVector<int> &clues : rowClues)
        rowOptions.append(lineCandidates(clues, size));
    for (const QVector<int> &clues : columnClues)
        columnOptions.append(lineCandidates(clues, size));

    QList<QStringList> solutions;
    solve(Grid(size * size, -1), rowOptions, columnOptions, size, solutions);
    if (solutions.size() != 1)
        qWarning().noquote() << title << QStringLiteral("题目解的数量：") << solutions.size();

    Puzzle puzzle;
    puzzle.title = title;
    puzzle.difficulty = difficulty;
    puzzle.size = size;
    puzzle.rows = solutions.value(0);
    puzzle.available = solutions.size() == 1;
    return puzzle;
}
}

QList<Puzzle> PuzzleLibrary::all()
{
    static const QList<Puzzle> puzzles = {
        {QStringLiteral("第 1 题"), 0, 8,
         {"...###..", "..##.##.", "..######", "...###..",
          "#...###.", "########", "########", "########"}, true},
        {QStringLiteral("第 2 题"), 0, 8,
         {"..####..", ".######.", "########", "########",
          "...###..", "...###..", "..####..", "..###..."}, true},
        {QStringLiteral("第 3 题"), 0, 8,
         {"...##...", "..####..", "..####..", ".######.",
          ".######.", "########", "...##...", "..####.."}, true},
        cluePuzzle(QStringLiteral("第 1 题"), 1, 10,
                   {{1}, {4, 1}, {6}, {1, 2}, {1, 2, 1},
                    {4}, {2, 1}, {1, 1}, {3, 4}, {3, 3}},
                   {{2, 2}, {5, 3}, {2, 1, 2}, {3, 2}, {5},
                    {3, 3}, {1, 1}, {2}, {2}, {1, 1}}),
        {QStringLiteral("小屋"), 1, 10,
         {"...##.....", "..####....", ".######...", "##########",
          "..######..", "..######..", "..##..##..", "..##..##..",
          "..######..", "##########"}},
        {QStringLiteral("花朵"), 1, 10,
         {"...##.....", "..####....", ".########.", "..####....",
          "...##.....", "...##.....", "..####....", ".######...",
          "...##.....", "..####...."}},
        {QStringLiteral("猫咪"), 2, 15,
         {"...##.....##...", "..####...####..", ".#############.",
          "###############", "###..#####..###", "###..#####..###",
          "###############", "#####.....#####", "###############",
          "###.#######.###", "####..###..####", ".#############.",
          "..###########..", "...#########...", "....#######...."}},
        {QStringLiteral("火箭"), 2, 15,
         {".......#.......", "......###......", ".....#####.....",
          ".....#####.....", "....#######....", "....#######....",
          "...#########...", "...#########...", "..###########..",
          "..###..#..###..", ".####..#..####.", "####...#...####",
          "##.....#.....##", "......###......", ".....##.##....."}},
        {QStringLiteral("乌龟"), 2, 15,
         {"......###......", "....#######....", "...#########...",
          "..###########..", ".#############.", "###############",
          ".#############.", "..###########..", "...#########...",
          "....#######....", "......###......", ".....##.##.....",
          "....##...##....", "...##.....##...", "..##.......##.."}},
        cluePuzzle(QStringLiteral("第 1 题"), 3, 20,
                   {{6}, {4, 8}, {13}, {6, 3}, {7, 7}, {6, 1, 8},
                    {4, 4, 4}, {6, 4, 2}, {6, 4, 1}, {2, 3, 5, 3},
                    {1, 15}, {7, 6}, {6, 6}, {8, 6}, {18}, {17},
                    {15}, {4, 8}, {1, 8}, {2, 8}},
                   {{3}, {6}, {8, 3}, {7, 5}, {5, 3, 7}, {5, 11},
                    {4, 12}, {5, 8, 1}, {1, 10}, {11, 4}, {12, 3},
                    {11, 6}, {3, 3, 2, 6}, {3, 2, 1, 6}, {3, 3, 10},
                    {3, 3, 10}, {1, 3, 11}, {14}, {7, 3}, {5}}),
        cluePuzzle(QStringLiteral("第 2 题"), 3, 20,
                   {{1, 1}, {3, 3}, {3, 3}, {9, 1}, {9, 2, 1},
                    {6, 6, 2}, {5, 5, 3}, {1, 2, 2, 1, 3}, {1, 5},
                    {7, 6, 4}, {2, 9}, {3, 9}, {3, 3, 3}, {3, 3, 2},
                    {5, 5, 4}, {8, 2, 3}, {3, 3, 7}, {3, 3, 6}, {14}, {3, 3}},
                   {{3}, {2, 1}, {7, 1, 5}, {8, 1, 8}, {6, 11},
                    {4, 7, 2}, {3, 1, 2, 2}, {2, 4}, {3, 1, 6},
                    {4, 2, 8}, {6, 2, 3, 2}, {3, 3, 10}, {7, 3, 5},
                    {3, 3, 3}, {2, 2, 1, 3}, {4, 5}, {5, 4}, {11},
                    {5, 3}, {3, 2}}),
        scaledPuzzle(QStringLiteral("熊猫"), 3,
                     {"..######..", ".########.", "###....###", "###.##.###",
                      "###.##.###", "###....###", ".########.", "..######..",
                      "...##.....", "..####...."})
    };
    return puzzles;
}

QList<Puzzle> PuzzleLibrary::puzzles(int difficulty)
{
    QList<Puzzle> result;
    const QList<Puzzle> available = all();
    for (const Puzzle &puzzle : available) {
        if (puzzle.difficulty == difficulty)
            result.append(puzzle);
    }
    return result;
}

QString PuzzleLibrary::difficultyName(int difficulty)
{
    static const QStringList names = {QStringLiteral("简单"), QStringLiteral("进阶"),
                                      QStringLiteral("复杂"), QStringLiteral("大师")};
    return names.value(difficulty);
}

int PuzzleLibrary::gridSize(int difficulty)
{
    static const QVector<int> sizes = {8, 10, 15, 20};
    return sizes.value(difficulty);
}

QVector<int> PuzzleLibrary::clues(const QString &line)
{
    QVector<int> result;
    int run = 0;
    for (const QChar cell : line) {
        if (cell == QLatin1Char('#')) {
            ++run;
        } else if (run > 0) {
            result.append(run);
            run = 0;
        }
    }
    if (run > 0)
        result.append(run);
    return result;
}
