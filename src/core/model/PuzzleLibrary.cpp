#include "core/model/PuzzleLibrary.h"

#include "core/solver/NonogramSolver.h"

#include <QDebug>

namespace nonetgrid {
namespace {

bool isValidGrid(int size, const QStringList &rows)
{
    if (size <= 0 || rows.size() != size)
        return false;
    for (const QString &row : rows) {
        if (row.size() != size)
            return false;
        for (const QChar ch : row) {
            if (ch != QLatin1Char('#') && ch != QLatin1Char('.'))
                return false;
        }
    }
    return true;
}

Puzzle patternPuzzle(const QString &id, const QString &title, Difficulty difficulty,
                     const QStringList &rows)
{
    Puzzle puzzle;
    puzzle.id = id;
    puzzle.title = title;
    puzzle.difficulty = difficulty;
    puzzle.size = rows.size();
    puzzle.rows = rows;
    puzzle.valid = isValidGrid(puzzle.size, puzzle.rows);
    return puzzle;
}

Puzzle scaledPuzzle(const QString &id, const QString &title, Difficulty difficulty,
                    const QStringList &source)
{
    QStringList rows;
    rows.reserve(source.size() * 2);
    for (const QString &line : source) {
        QString scaled;
        scaled.reserve(line.size() * 2);
        for (const QChar cell : line) {
            scaled.append(cell);
            scaled.append(cell);
        }
        rows << scaled << scaled;
    }
    return patternPuzzle(id, title, difficulty, rows);
}

Puzzle cluePuzzle(const QString &id, const QString &title, Difficulty difficulty, int size,
                  const NonogramSolver::ClueList &rowClues,
                  const NonogramSolver::ClueList &columnClues)
{
    const QList<QStringList> solutions = NonogramSolver::solve(size, rowClues, columnClues, 2);
    if (solutions.size() != 1)
        qWarning().noquote() << title << QStringLiteral("题目解的数量异常：") << solutions.size();

    Puzzle puzzle;
    puzzle.id = id;
    puzzle.title = title;
    puzzle.difficulty = difficulty;
    puzzle.size = size;
    puzzle.rows = solutions.value(0);
    puzzle.valid = (solutions.size() == 1) && isValidGrid(size, puzzle.rows);
    return puzzle;
}

}  // namespace

const QList<Puzzle> &PuzzleLibrary::all()
{
    static const QList<Puzzle> catalog = {
        patternPuzzle(QStringLiteral("easy_01"), QStringLiteral("第 1 题"), Difficulty::Easy,
                      {"...###..", "..##.##.", "..######", "...###..",
                       "#...###.", "########", "########", "########"}),
        patternPuzzle(QStringLiteral("easy_02"), QStringLiteral("第 2 题"), Difficulty::Easy,
                      {"..####..", ".######.", "########", "########",
                       "...###..", "...###..", "..####..", "..###..."}),
        patternPuzzle(QStringLiteral("easy_03"), QStringLiteral("第 3 题"), Difficulty::Easy,
                      {"...##...", "..####..", "..####..", ".######.",
                       ".######.", "########", "...##...", "..####.."}),

        cluePuzzle(QStringLiteral("medium_01"), QStringLiteral("第 1 题"), Difficulty::Medium, 10,
                   {{1}, {4, 1}, {6}, {1, 2}, {1, 2, 1},
                    {4}, {2, 1}, {1, 1}, {3, 4}, {3, 3}},
                   {{2, 2}, {5, 3}, {2, 1, 2}, {3, 2}, {5},
                    {3, 3}, {1, 1}, {2}, {2}, {1, 1}}),
        patternPuzzle(QStringLiteral("medium_02"), QStringLiteral("小屋"), Difficulty::Medium,
                      {"...##.....", "..####....", ".######...", "##########",
                       "..######..", "..######..", "..##..##..", "..##..##..",
                       "..######..", "##########"}),
        patternPuzzle(QStringLiteral("medium_03"), QStringLiteral("花朵"), Difficulty::Medium,
                      {"...##.....", "..####....", ".########.", "..####....",
                       "...##.....", "...##.....", "..####....", ".######...",
                       "...##.....", "..####...."}),

        patternPuzzle(QStringLiteral("hard_01"), QStringLiteral("猫咪"), Difficulty::Hard,
                      {"...##.....##...", "..####...####..", ".#############.",
                       "###############", "###..#####..###", "###..#####..###",
                       "###############", "#####.....#####", "###############",
                       "###.#######.###", "####..###..####", ".#############.",
                       "..###########..", "...#########...", "....#######...."}),
        patternPuzzle(QStringLiteral("hard_02"), QStringLiteral("火箭"), Difficulty::Hard,
                      {".......#.......", "......###......", ".....#####.....",
                       ".....#####.....", "....#######....", "....#######....",
                       "...#########...", "...#########...", "..###########..",
                       "..###..#..###..", ".####..#..####.", "####...#...####",
                       "##.....#.....##", "......###......", ".....##.##....."}),
        patternPuzzle(QStringLiteral("hard_03"), QStringLiteral("乌龟"), Difficulty::Hard,
                      {"......###......", "....#######....", "...#########...",
                       "..###########..", ".#############.", "###############",
                       ".#############.", "..###########..", "...#########...",
                       "....#######....", "......###......", ".....##.##.....",
                       "....##...##....", "...##.....##...", "..##.......##.."}),

        cluePuzzle(QStringLiteral("master_01"), QStringLiteral("第 1 题"), Difficulty::Master, 20,
                   {{6}, {4, 8}, {13}, {6, 3}, {7, 7}, {6, 1, 8},
                    {4, 4, 4}, {6, 4, 2}, {6, 4, 1}, {2, 3, 5, 3},
                    {1, 15}, {7, 6}, {6, 6}, {8, 6}, {18}, {17},
                    {15}, {4, 8}, {1, 8}, {2, 8}},
                   {{3}, {6}, {8, 3}, {7, 5}, {5, 3, 7}, {5, 11},
                    {4, 12}, {5, 8, 1}, {1, 10}, {11, 4}, {12, 3},
                    {11, 6}, {3, 3, 2, 6}, {3, 2, 1, 6}, {3, 3, 10},
                    {3, 3, 10}, {1, 3, 11}, {14}, {7, 3}, {5}}),
        cluePuzzle(QStringLiteral("master_02"), QStringLiteral("第 2 题"), Difficulty::Master, 20,
                   {{1, 1}, {3, 3}, {3, 3}, {9, 1}, {9, 2, 1},
                    {6, 6, 2}, {5, 5, 3}, {1, 2, 2, 1, 3}, {1, 5},
                    {7, 6, 4}, {2, 9}, {3, 9}, {3, 3, 3}, {3, 3, 2},
                    {5, 5, 4}, {8, 2, 3}, {3, 3, 7}, {3, 3, 6}, {14}, {3, 3}},
                   {{3}, {2, 1}, {7, 1, 5}, {8, 1, 8}, {6, 11},
                    {4, 7, 2}, {3, 1, 2, 2}, {2, 4}, {3, 1, 6},
                    {4, 2, 8}, {6, 2, 3, 2}, {3, 3, 10}, {7, 3, 5},
                    {3, 3, 3}, {2, 2, 1, 3}, {4, 5}, {5, 4}, {11},
                    {5, 3}, {3, 2}}),
        scaledPuzzle(QStringLiteral("master_03"), QStringLiteral("熊猫"), Difficulty::Master,
                     {"..######..", ".########.", "###....###", "###.##.###",
                      "###.##.###", "###....###", ".########.", "..######..",
                      "...##.....", "..####...."})
    };
    return catalog;
}

QList<Puzzle> PuzzleLibrary::puzzles(Difficulty difficulty)
{
    QList<Puzzle> result;
    for (const Puzzle &puzzle : all()) {
        if (puzzle.difficulty == difficulty)
            result.append(puzzle);
    }
    return result;
}

Puzzle PuzzleLibrary::byId(const QString &id)
{
    for (const Puzzle &puzzle : all()) {
        if (puzzle.id == id)
            return puzzle;
    }
    return {};
}

Puzzle PuzzleLibrary::nextPuzzle(const Puzzle &current)
{
    const QList<Puzzle> group = puzzles(current.difficulty);
    for (int i = 0; i < group.size(); ++i) {
        if (group.at(i).id == current.id) {
            if (i + 1 < group.size())
                return group.at(i + 1);
            break;
        }
    }
    return {};
}

}  // namespace nonetgrid
