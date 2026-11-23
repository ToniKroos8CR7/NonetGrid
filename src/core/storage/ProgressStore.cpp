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
    store->sync();
    emit progressChanged();
}

}  // namespace nonetgrid
