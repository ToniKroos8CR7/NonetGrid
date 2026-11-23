#include "core/model/Puzzle.h"

namespace nonetgrid {

bool Puzzle::isFilled(int row, int col) const
{
    if (row < 0 || row >= rows.size() || col < 0 || col >= rows.at(row).size())
        return false;
    return rows.at(row).at(col) == QLatin1Char('#');
}

QVector<QVector<int>> Puzzle::rowClues() const
{
    QVector<QVector<int>> clues;
    clues.reserve(size);
    for (int row = 0; row < size; ++row)
        clues.append(computeLineClues(rows.value(row)));
    return clues;
}

QVector<QVector<int>> Puzzle::columnClues() const
{
    QVector<QVector<int>> clues;
    clues.reserve(size);
    for (int col = 0; col < size; ++col) {
        QString column;
        column.reserve(size);
        for (int row = 0; row < size; ++row)
            column.append(isFilled(row, col) ? QLatin1Char('#') : QLatin1Char('.'));
        clues.append(computeLineClues(column));
    }
    return clues;
}

QVector<int> Puzzle::computeLineClues(const QString &line)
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

QString Puzzle::difficultyName(Difficulty difficulty)
{
    return infoFor(difficulty).name;
}

int Puzzle::gridSizeFor(Difficulty difficulty)
{
    return infoFor(difficulty).gridSize;
}

DifficultyInfo Puzzle::infoFor(Difficulty difficulty)
{
    const auto all = allDifficulties();
    const int idx = static_cast<int>(difficulty);
    if (idx >= 0 && idx < all.size())
        return all.at(idx);
    return all.first();
}

QVector<DifficultyInfo> Puzzle::allDifficulties()
{
    static const QVector<DifficultyInfo> infos = {
        {Difficulty::Easy, QStringLiteral("easy"), QStringLiteral("I"),
         QStringLiteral("简单"), QStringLiteral("翠微水亭"),
         QStringLiteral("轻叩石阶 · 碧波初映"), 8},
        {Difficulty::Medium, QStringLiteral("medium"), QStringLiteral("II"),
         QStringLiteral("进阶"), QStringLiteral("澄空回廊"),
         QStringLiteral("风过穹拱 · 几何舒展"), 10},
        {Difficulty::Hard, QStringLiteral("hard"), QStringLiteral("III"),
         QStringLiteral("复杂"), QStringLiteral("紫晶星台"),
         QStringLiteral("暮色旋转 · 秘境推演"), 15},
        {Difficulty::Master, QStringLiteral("master"), QStringLiteral("IV"),
         QStringLiteral("大师"), QStringLiteral("金沙神殿"),
         QStringLiteral("落日尖碑 · 圣殿终章"), 20}
    };
    return infos;
}

}  // namespace nonetgrid
