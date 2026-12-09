#include "core/generator/RandomPuzzleGenerator.h"

#include "core/model/PuzzleLibrary.h"
#include "core/solver/NonogramSolver.h"

#include <QCryptographicHash>
#include <QRandomGenerator>

namespace nonetgrid {
namespace {

QStringList transformPattern(const QStringList &rows, int transformation)
{
    const int n = rows.size();
    QStringList result(n, QString(n, QLatin1Char('.')));
    for (int row = 0; row < n; ++row) {
        for (int col = 0; col < n; ++col) {
            int targetRow = row;
            int targetCol = col;
            switch (transformation) {
            case 1: targetCol = n - 1 - col; break;
            case 2: targetRow = n - 1 - row; break;
            case 3:
                targetRow = n - 1 - row;
                targetCol = n - 1 - col;
                break;
            case 4:
                targetRow = col;
                targetCol = row;
                break;
            case 5:
                targetRow = col;
                targetCol = n - 1 - row;
                break;
            case 6:
                targetRow = n - 1 - col;
                targetCol = row;
                break;
            case 7:
                targetRow = n - 1 - col;
                targetCol = n - 1 - row;
                break;
            default: break;
            }
            result[targetRow][targetCol] = rows.at(row).at(col);
        }
    }
    return result;
}

bool matchesBuiltInPattern(const QStringList &rows)
{
    const auto &builtIn = PuzzleLibrary::all();
    for (const Puzzle &puzzle : builtIn) {
        for (int transformation = 0; transformation < 8; ++transformation) {
            if (rows == transformPattern(puzzle.rows, transformation))
                return true;
        }
    }
    return false;
}

int filledCount(const QStringList &rows)
{
    int count = 0;
    for (const QString &row : rows)
        count += row.count(QLatin1Char('#'));
    return count;
}

QVector<int> randomBands(int size, QRandomGenerator &random)
{
    QVector<int> bands;
    int remaining = size;
    while (remaining > 0) {
        const int block = remaining <= 5 ? remaining : random.bounded(2, 6);
        bands.append(block);
        remaining -= block;
        if (remaining > 0)
            --remaining;
    }
    return bands;
}

QStringList randomPattern(int size, QRandomGenerator &random)
{
    const QVector<int> bands = randomBands(size, random);
    QStringList rows(size, QString(size, QLatin1Char('.')));
    int rowStart = 0;
    int colStart = 0;
    for (int blockRow = 0; blockRow < bands.size(); ++blockRow) {
        colStart = 0;
        for (int blockCol = 0; blockCol < bands.size(); ++blockCol) {
            const int blockSize = qMin(bands.at(blockRow), bands.at(blockCol));
            QStringList block;
            for (int row = 0; row < blockSize; ++row)
                block.append(QString(row + 1, QLatin1Char('#')) +
                             QString(blockSize - row - 1, QLatin1Char('.')));
            block = transformPattern(block, random.bounded(8));
            for (int row = 0; row < blockSize; ++row) {
                for (int col = 0; col < blockSize; ++col) {
                    if (block.at(row).at(col) == QLatin1Char('#'))
                        rows[rowStart + row][colStart + col] = QLatin1Char('#');
                }
            }
            colStart += bands.at(blockCol) + 1;
        }
        rowStart += bands.at(blockRow) + 1;
    }
    return transformPattern(rows, random.bounded(8));
}

QStringList fallbackPattern(int size, QRandomGenerator &random)
{
    QStringList rows;
    rows.reserve(size);
    for (int row = 0; row < size; ++row)
        rows.append(QString(row + 1, QLatin1Char('#')) +
                    QString(size - row - 1, QLatin1Char('.')));
    return transformPattern(rows, random.bounded(8));
}

Puzzle makePuzzle(Difficulty difficulty, int size, const QStringList &rows)
{
    Puzzle puzzle;
    puzzle.id = QStringLiteral("random_") +
                QString::fromLatin1(QCryptographicHash::hash(rows.join(QLatin1Char('\n')).toUtf8(),
                                                              QCryptographicHash::Sha256)
                                        .toHex()
                                        .left(16));
    puzzle.title = QStringLiteral("随机关卡");
    puzzle.difficulty = difficulty;
    puzzle.size = size;
    puzzle.rows = rows;
    puzzle.valid = true;
    return puzzle;
}

Puzzle generateWithRandom(Difficulty difficulty, QRandomGenerator &random)
{
    const int size = Puzzle::gridSizeFor(difficulty);

    for (int attempt = 0; attempt < 16; ++attempt) {
        const QStringList rows = randomPattern(size, random);
        if (filledCount(rows) < size || matchesBuiltInPattern(rows))
            continue;
        if (NonogramSolver::hasUniqueSolution(size, rows))
            return makePuzzle(difficulty, size, rows);
    }

    const QStringList fallback = fallbackPattern(size, random);
    return makePuzzle(difficulty, size, fallback);
}

}  // namespace

Puzzle RandomPuzzleGenerator::generate(Difficulty difficulty)
{
    return generateWithRandom(difficulty, *QRandomGenerator::global());
}

Puzzle RandomPuzzleGenerator::generate(Difficulty difficulty, quint32 seed)
{
    QRandomGenerator random(seed);
    return generateWithRandom(difficulty, random);
}

}  // namespace nonetgrid
