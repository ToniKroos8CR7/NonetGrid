#include "core/model/Puzzle.h"
#include "core/model/PuzzleLibrary.h"
#include "core/session/GameSession.h"
#include "core/solver/NonogramSolver.h"
#include "core/storage/ProgressStore.h"

#include <QSet>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

using namespace nonetgrid;

class NonogramTests : public QObject
{
    Q_OBJECT

private slots:
    void testClueComputation();
    void testSolverCounts();
    void testAllLibraryPuzzlesValidAndUnique();
    void testGameSessionStrokeUndoRedoAndSolve();
    void testGameSessionHintCorrectsMistake();
    void testProgressStorePersistence();
};

void NonogramTests::testClueComputation()
{
    QCOMPARE(Puzzle::computeLineClues(QStringLiteral("........")), QVector<int>({}));
    QCOMPARE(Puzzle::computeLineClues(QStringLiteral("###.##.#")), QVector<int>({3, 2, 1}));
    QCOMPARE(Puzzle::computeLineClues(QStringLiteral("########")), QVector<int>({8}));
}

void NonogramTests::testSolverCounts()
{
    // Unique 2x2 diagonal is ambiguous (2 solutions)
    const NonogramSolver::ClueList diagClues = {{1}, {1}};
    QCOMPARE(NonogramSolver::countSolutions(2, diagClues, diagClues, 2), 2);

    // Unsolvable 2x2 clues
    const NonogramSolver::ClueList badRows = {{2}, {2}};
    const NonogramSolver::ClueList badCols = {{1}, {1}};
    QCOMPARE(NonogramSolver::countSolutions(2, badRows, badCols, 2), 0);

    // Unique 2x2 L-shape
    const NonogramSolver::ClueList lRows = {{2}, {1}};
    const NonogramSolver::ClueList lCols = {{2}, {1}};
    const auto sols = NonogramSolver::solve(2, lRows, lCols, 2);
    QCOMPARE(sols.size(), 1);
    QCOMPARE(sols.first(), QStringList({QStringLiteral("##"), QStringLiteral("#.")}));
}

void NonogramTests::testAllLibraryPuzzlesValidAndUnique()
{
    const auto &all = PuzzleLibrary::all();
    QCOMPARE(all.size(), 12);

    QSet<QString> ids;
    for (const DifficultyInfo &info : Puzzle::allDifficulties()) {
        const auto group = PuzzleLibrary::puzzles(info.level);
        QCOMPARE(group.size(), 3);
        for (const Puzzle &puzzle : group) {
            QVERIFY2(puzzle.valid, qPrintable(puzzle.id + QStringLiteral(" is invalid")));
            QCOMPARE(puzzle.size, info.gridSize);
            QCOMPARE(puzzle.rows.size(), puzzle.size);
            QVERIFY(!ids.contains(puzzle.id));
            ids.insert(puzzle.id);
            QVERIFY2(NonogramSolver::hasUniqueSolution(puzzle.size, puzzle.rows),
                     qPrintable(puzzle.id + QStringLiteral(" does not have a unique solution")));
        }
    }
}

void NonogramTests::testGameSessionStrokeUndoRedoAndSolve()
{
    Puzzle p;
    p.id = QStringLiteral("test_3x3");
    p.title = QStringLiteral("测试");
    p.difficulty = Difficulty::Easy;
    p.size = 3;
    p.rows = {QStringLiteral("###"), QStringLiteral("#.."), QStringLiteral("...")};
    p.valid = true;

    GameSession session;
    session.loadPuzzle(p);
    QVERIFY(!session.isSolved());
    QVERIFY(!session.canUndo());
    // Row 2 has empty clues {}, so auto-cross should mark row 2 immediately!
    QCOMPARE(session.cellAt(2, 0), CellState::Crossed);
    QCOMPARE(session.cellAt(2, 1), CellState::Crossed);
    QCOMPARE(session.cellAt(2, 2), CellState::Crossed);

    QSignalSpy solvedSpy(&session, &GameSession::puzzleSolved);

    // Fill row 0 completely -> should auto-cross nothing extra on row 0 (no blank cells),
    // and column clues for col 1 & 2 ({1}, {1}) become satisfied so (1,1) and (1,2) auto-cross!
    session.beginStroke();
    QVERIFY(session.paintCell(0, 0, CellState::Filled));
    QVERIFY(session.paintCell(0, 1, CellState::Filled));
    QVERIFY(session.paintCell(0, 2, CellState::Filled));
    session.endStroke();

    QVERIFY(session.canUndo());
    QCOMPARE(session.cellAt(1, 1), CellState::Crossed);
    QCOMPARE(session.cellAt(1, 2), CellState::Crossed);
    QVERIFY(!session.isSolved());

    // Undo and redo stroke
    session.undo();
    QCOMPARE(session.cellAt(0, 0), CellState::Unknown);
    QVERIFY(session.canRedo());

    session.redo();
    QCOMPARE(session.cellAt(0, 2), CellState::Filled);

    // Complete final cell (1, 0)
    session.beginStroke();
    session.paintCell(1, 0, CellState::Filled);
    session.endStroke();

    QVERIFY(session.isSolved());
    QCOMPARE(solvedSpy.count(), 1);
    QCOMPARE(session.progressPercent(), 100);
}

void NonogramTests::testGameSessionHintCorrectsMistake()
{
    Puzzle p;
    p.id = QStringLiteral("test_hint");
    p.title = QStringLiteral("提示测试");
    p.difficulty = Difficulty::Easy;
    p.size = 2;
    p.rows = {QStringLiteral("#."), QStringLiteral(".#")};
    p.valid = true;

    GameSession session;
    session.setAutoCross(false);
    session.loadPuzzle(p);

    // Deliberately make a mistake at (0, 1) without auto-cross touching (0, 0)
    session.beginStroke();
    session.paintCell(0, 1, CellState::Filled);
    session.endStroke();

    const QPoint fixed = session.applyHint();
    QCOMPARE(fixed, QPoint(1, 0));
    QCOMPARE(session.cellAt(0, 1), CellState::Crossed);
    QCOMPARE(session.hintsUsed(), 1);

    // Next hint should fill (0, 0)
    const QPoint filled = session.applyHint();
    QCOMPARE(filled, QPoint(0, 0));
    QCOMPARE(session.cellAt(0, 0), CellState::Filled);
    QCOMPARE(session.hintsUsed(), 2);
}

void NonogramTests::testProgressStorePersistence()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString iniPath = dir.filePath(QStringLiteral("test_progress.ini"));

    ProgressStore store(iniPath);
    QCOMPARE(store.solvedCount(), 0);
    QVERIFY(store.recordCompletion(QStringLiteral("easy_01"), 45, 1));
    QVERIFY(!store.recordCompletion(QStringLiteral("easy_01"), 60, 0));
    QVERIFY(store.recordCompletion(QStringLiteral("easy_01"), 32, 0));

    const PuzzleRecord rec = store.recordFor(QStringLiteral("easy_01"));
    QVERIFY(rec.solved);
    QCOMPARE(rec.bestSeconds, 32);
    QCOMPARE(rec.bestHints, 0);
    QCOMPARE(store.solvedCountFor(Difficulty::Easy), 1);

    store.setAutoCross(false);
    QCOMPARE(store.settings().autoCross, false);
    QCOMPARE(store.settings().soundEnabled, true);
    store.setSoundEnabled(false);
    QCOMPARE(store.settings().soundEnabled, false);
    store.setSoundEnabled(true);
    QCOMPARE(store.settings().soundEnabled, true);

    store.resetAllProgress();
    QCOMPARE(store.solvedCount(), 0);
}

QTEST_MAIN(NonogramTests)
#include "tst_nonogram.moc"
