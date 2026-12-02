#include "core/storage/ProgressStore.h"

#include "core/model/PuzzleLibrary.h"

#include <QSettings>

#include <memory>

namespace nonetgrid {
namespace {

std::unique_ptr<QSettings> makeSettings(const QString &customPath)
{
    if (!customPath.isEmpty())
        return std::make_unique<QSettings>(customPath, QSettings::IniFormat);
    return std::make_unique<QSettings>(QStringLiteral("NonetGrid"), QStringLiteral("NonetGrid"));
}

QString encodeCells(const QVector<CellState> &cells)
{
    QString result;
    result.reserve(cells.size());
    for (const CellState state : cells)
        result.append(QChar::fromLatin1(static_cast<char>('0' + static_cast<int>(state))));
    return result;
}

QString encodeFlags(const QVector<bool> &flags)
{
    QString result;
    result.reserve(flags.size());
    for (const bool flag : flags)
        result.append(flag ? QLatin1Char('1') : QLatin1Char('0'));
    return result;
}

bool decodeCells(const QString &text, int expectedSize, QVector<CellState> &cells)
{
    if (text.size() != expectedSize)
        return false;
    cells.clear();
    cells.reserve(expectedSize);
    for (const QChar value : text) {
        if (value < QLatin1Char('0') || value > QLatin1Char('2'))
            return false;
        cells.append(static_cast<CellState>(value.digitValue()));
    }
    return true;
}

bool decodeFlags(const QString &text, int expectedSize, QVector<bool> &flags)
{
    if (text.size() != expectedSize)
        return false;
    flags.clear();
    flags.reserve(expectedSize);
    for (const QChar value : text) {
        if (value != QLatin1Char('0') && value != QLatin1Char('1'))
            return false;
        flags.append(value == QLatin1Char('1'));
    }
    return true;
}

}  // namespace

ProgressStore::ProgressStore(QObject *parent)
    : QObject(parent)
{
}

ProgressStore::ProgressStore(const QString &iniFilePath, QObject *parent)
    : QObject(parent), m_customFilePath(iniFilePath)
{
}

PuzzleRecord ProgressStore::recordFor(const QString &puzzleId) const
{
    auto store = makeSettings(m_customFilePath);
    store->beginGroup(QStringLiteral("progress/") + puzzleId);
    PuzzleRecord record;
    record.solved = store->value(QStringLiteral("solved"), false).toBool();
    record.bestSeconds = store->value(QStringLiteral("bestSeconds"), -1).toInt();
    record.bestHints = store->value(QStringLiteral("bestHints"), 0).toInt();
    store->endGroup();
    return record;
}

bool ProgressStore::recordCompletion(const QString &puzzleId, int seconds, int hintsUsed)
{
    if (puzzleId.isEmpty())
        return false;

    const PuzzleRecord prev = recordFor(puzzleId);
    const bool isNewRecord = !prev.solved || prev.bestSeconds < 0 || seconds < prev.bestSeconds;

    auto store = makeSettings(m_customFilePath);
    store->beginGroup(QStringLiteral("progress/") + puzzleId);
    store->setValue(QStringLiteral("solved"), true);
    if (prev.bestSeconds < 0 || seconds < prev.bestSeconds)
        store->setValue(QStringLiteral("bestSeconds"), seconds);
    if (!prev.solved || hintsUsed < prev.bestHints)
        store->setValue(QStringLiteral("bestHints"), hintsUsed);
    store->endGroup();
    store->sync();

    emit progressChanged();
    return isNewRecord;
}

void ProgressStore::saveInProgress(const Puzzle &puzzle, int seconds, int hintsUsed,
                                   const GameSession::SessionSnapshot &board)
{
    if (puzzle.id.isEmpty() || puzzle.size <= 0 || seconds < 0 ||
        board.cells.size() != puzzle.size * puzzle.size ||
        board.automaticCrosses.size() != board.cells.size() ||
        board.retractedCrosses.size() != board.cells.size())
        return;

    auto store = makeSettings(m_customFilePath);
    store->beginGroup(QStringLiteral("inProgress/") + puzzle.id);
    store->setValue(QStringLiteral("size"), puzzle.size);
    store->setValue(QStringLiteral("seconds"), seconds);
    store->setValue(QStringLiteral("hintsUsed"), qMax(0, hintsUsed));
    store->setValue(QStringLiteral("cells"), encodeCells(board.cells));
    store->setValue(QStringLiteral("automaticCrosses"), encodeFlags(board.automaticCrosses));
    store->setValue(QStringLiteral("retractedCrosses"), encodeFlags(board.retractedCrosses));
    store->endGroup();
    store->sync();
}

InProgressRecord ProgressStore::inProgressFor(const Puzzle &puzzle) const
{
    InProgressRecord record;
    if (puzzle.id.isEmpty() || puzzle.size <= 0)
        return record;

    auto store = makeSettings(m_customFilePath);
    store->beginGroup(QStringLiteral("inProgress/") + puzzle.id);
    const int savedSize = store->value(QStringLiteral("size"), 0).toInt();
    const int seconds = store->value(QStringLiteral("seconds"), 0).toInt();
    const int hintsUsed = store->value(QStringLiteral("hintsUsed"), 0).toInt();
    const QString cells = store->value(QStringLiteral("cells")).toString();
    const QString automatic = store->value(QStringLiteral("automaticCrosses")).toString();
    const QString retracted = store->value(QStringLiteral("retractedCrosses")).toString();
    store->endGroup();

    const int cellCount = puzzle.size * puzzle.size;
    if (savedSize != puzzle.size || seconds < 0 || hintsUsed < 0)
        return record;
    if (!decodeCells(cells, cellCount, record.board.cells) ||
        !decodeFlags(automatic, cellCount, record.board.automaticCrosses) ||
        !decodeFlags(retracted, cellCount, record.board.retractedCrosses))
        return record;

    record.valid = true;
    record.seconds = seconds;
    record.hintsUsed = hintsUsed;
    return record;
}

void ProgressStore::clearInProgress(const QString &puzzleId)
{
    if (puzzleId.isEmpty())
        return;
    auto store = makeSettings(m_customFilePath);
    store->remove(QStringLiteral("inProgress/") + puzzleId);
    store->sync();
}

int ProgressStore::solvedCount() const
{
    int count = 0;
    for (const Puzzle &puzzle : PuzzleLibrary::all()) {
        if (recordFor(puzzle.id).solved)
            ++count;
    }
    return count;
}

int ProgressStore::solvedCountFor(Difficulty difficulty) const
{
    int count = 0;
    for (const Puzzle &puzzle : PuzzleLibrary::puzzles(difficulty)) {
        if (recordFor(puzzle.id).solved)
            ++count;
    }
    return count;
}

AppSettings ProgressStore::settings() const
{
    auto store = makeSettings(m_customFilePath);
    store->beginGroup(QStringLiteral("settings"));
    AppSettings s;
    s.autoCross = store->value(QStringLiteral("autoCross"), true).toBool();
    s.crosshairHighlight = store->value(QStringLiteral("crosshairHighlight"), true).toBool();
    s.animatedBackdrop = store->value(QStringLiteral("animatedBackdrop"), true).toBool();
    s.soundEnabled = store->value(QStringLiteral("soundEnabled"), true).toBool();
    store->endGroup();
    return s;
}

void ProgressStore::setAutoCross(bool enabled)
{
    auto store = makeSettings(m_customFilePath);
    store->setValue(QStringLiteral("settings/autoCross"), enabled);
    store->sync();
    emit settingsChanged();
}

void ProgressStore::setCrosshairHighlight(bool enabled)
{
    auto store = makeSettings(m_customFilePath);
    store->setValue(QStringLiteral("settings/crosshairHighlight"), enabled);
    store->sync();
    emit settingsChanged();
}

void ProgressStore::setAnimatedBackdrop(bool enabled)
{
    auto store = makeSettings(m_customFilePath);
    store->setValue(QStringLiteral("settings/animatedBackdrop"), enabled);
    store->sync();
    emit settingsChanged();
}

void ProgressStore::setSoundEnabled(bool enabled)
{
    auto store = makeSettings(m_customFilePath);
    store->setValue(QStringLiteral("settings/soundEnabled"), enabled);
    store->sync();
    emit settingsChanged();
}

void ProgressStore::resetAllProgress()
{
    auto store = makeSettings(m_customFilePath);
    store->remove(QStringLiteral("progress"));
    store->remove(QStringLiteral("inProgress"));
    store->sync();
    emit progressChanged();
}

}  // namespace nonetgrid
