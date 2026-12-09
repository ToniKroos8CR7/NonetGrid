#include "core/generator/RandomPuzzleGenerator.h"

#include "core/model/PuzzleLibrary.h"
#include "core/solver/NonogramSolver.h"

#include <QCryptographicHash>
#include <QElapsedTimer>
#include <QQueue>
#include <QRandomGenerator>

#include <numeric>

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

bool connectedPattern(const QStringList &rows)
{
    const int n = rows.size();
    int start = -1;
    int filled = 0;
    for (int row = 0; row < n; ++row) {
        for (int col = 0; col < n; ++col) {
            if (rows.at(row).at(col) == QLatin1Char('#')) {
                ++filled;
                if (start < 0)
                    start = row * n + col;
            }
        }
    }
    if (start < 0)
        return false;

    QVector<bool> visited(n * n, false);
    QQueue<int> pending;
    pending.enqueue(start);
    visited[start] = true;
    int reached = 0;
    while (!pending.isEmpty()) {
        const int index = pending.dequeue();
        ++reached;
        const int col = index % n;
        const int neighbors[] = {index - n, index + n,
                                 col > 0 ? index - 1 : -1,
                                 col + 1 < n ? index + 1 : -1};
        for (const int next : neighbors) {
            if (next < 0 || next >= n * n || visited.at(next) ||
                rows.at(next / n).at(next % n) != QLatin1Char('#'))
                continue;
            visited[next] = true;
            pending.enqueue(next);
        }
    }
    return reached == filled;
}

void shuffle(QVector<int> &values, QRandomGenerator &random)
{
    for (int i = values.size() - 1; i > 0; --i) {
        const int other = random.bounded(i + 1);
        std::swap(values[i], values[other]);
    }
}

QStringList randomPattern(int size, QRandomGenerator &random)
{
    QStringList rows(size, QString(size, QLatin1Char('#')));
    int filled = size * size;
    const int target = qMax(size, filled * random.bounded(46, 63) / 100);
    QElapsedTimer timer;
    timer.start();

    for (int pass = 0; pass < 3 && filled > target && timer.elapsed() < 700; ++pass) {
        QVector<int> order(size * size);
        std::iota(order.begin(), order.end(), 0);
        shuffle(order, random);
        for (const int index : order) {
            if (filled <= target || timer.elapsed() >= 700)
                break;
            const int row = index / size;
            const int col = index % size;
            rows[row][col] = QLatin1Char('.');
            if (!connectedPattern(rows) || !NonogramSolver::hasUniqueSolution(size, rows)) {
                rows[row][col] = QLatin1Char('#');
                continue;
            }
            --filled;
        }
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
