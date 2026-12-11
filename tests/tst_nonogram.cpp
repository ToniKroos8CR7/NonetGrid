#include "core/model/MapDocument.h"
#include "core/generator/RandomPuzzleGenerator.h"
#include "core/model/Puzzle.h"
#include "core/model/PuzzleLibrary.h"
#include "core/session/GameSession.h"
#include "core/solver/NonogramSolver.h"
#include "core/storage/CustomMapStore.h"
#include "core/storage/ProgressStore.h"
#include "net/LanPeer.h"
#include "net/LanProtocol.h"
#include "net/OnlinePeer.h"
#include "net/RaceFlow.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSet>
#include <QElapsedTimer>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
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
    void testRandomPuzzleGenerator();
    void testGameSessionStrokeUndoRedoAndSolve();
    void testGameSessionHintCorrectsMistake();
    void testAutomaticCrossRetractsAndPreservesManualCrosses();
    void testAutomaticCrossRetractsWhenOtherLineRemainsSatisfied();
    void testProgressStorePersistence();
    void testInProgressPersistence();
    void testMapDocumentRoundTrip();
    void testMapDocumentRejectsBrokenFiles();
    void testMapDocumentTolerantDecoding();
    void testCustomMapStoreImportAndList();
    void testLanProtocolRoundTrip();
    void testLanProtocolRejectsGarbage();
    void testLanPeerHandshakeAndFinish();
    void testOnlineServerAddressParsing();
    void testOnlinePeerSession();
    void testRaceFlowTransitions();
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

    QVERIFY(!NonogramSolver::hasUniqueSolution(
        2, {QStringLiteral("#."), QStringLiteral(".#")}));
    QVERIFY(NonogramSolver::hasUniqueSolution(
        2, {QStringLiteral("##"), QStringLiteral("#.")}));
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

void NonogramTests::testRandomPuzzleGenerator()
{
    const Puzzle seededA = RandomPuzzleGenerator::generate(Difficulty::Easy, 12345);
    const Puzzle seededB = RandomPuzzleGenerator::generate(Difficulty::Easy, 12345);
    QCOMPARE(seededA.rows, seededB.rows);
    QCOMPARE(seededA.id, seededB.id);
    QVERIFY(NonogramSolver::hasUniqueSolution(seededA.size, seededA.rows));

    for (const DifficultyInfo &info : Puzzle::allDifficulties()) {
        const Puzzle generated = RandomPuzzleGenerator::generate(info.level);
        QVERIFY(generated.valid);
        QCOMPARE(generated.size, info.gridSize);
        QCOMPARE(generated.rows.size(), info.gridSize);
        QVERIFY(NonogramSolver::hasUniqueSolution(generated.size, generated.rows));
        for (const Puzzle &builtIn : PuzzleLibrary::puzzles(info.level))
            QVERIFY(generated.rows != builtIn.rows);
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

void NonogramTests::testAutomaticCrossRetractsAndPreservesManualCrosses()
{
    Puzzle puzzle;
    puzzle.id = QStringLiteral("test_auto_cross_retraction");
    puzzle.size = 3;
    puzzle.rows = {QStringLiteral("###"), QStringLiteral("#.."), QStringLiteral("...")};
    puzzle.valid = true;

    GameSession session;
    session.loadPuzzle(puzzle);
    session.beginStroke();
    session.paintCell(1, 1, CellState::Crossed);
    session.endStroke();

    session.beginStroke();
    session.paintCell(0, 0, CellState::Filled);
    session.paintCell(0, 1, CellState::Filled);
    session.paintCell(0, 2, CellState::Filled);
    session.endStroke();
    QCOMPARE(session.cellAt(1, 1), CellState::Crossed);
    QCOMPARE(session.cellAt(1, 2), CellState::Crossed);

    session.beginStroke();
    session.paintCell(0, 2, CellState::Unknown);
    session.endStroke();
    QCOMPARE(session.cellAt(1, 1), CellState::Crossed);
    QCOMPARE(session.cellAt(1, 2), CellState::Unknown);
    QCOMPARE(session.cellAt(2, 0), CellState::Crossed);

    session.undo();
    QCOMPARE(session.cellAt(1, 2), CellState::Crossed);
    session.redo();
    QCOMPARE(session.cellAt(1, 2), CellState::Unknown);
}

void NonogramTests::testAutomaticCrossRetractsWhenOtherLineRemainsSatisfied()
{
    Puzzle puzzle;
    puzzle.id = QStringLiteral("test_fourteen_cell_column");
    puzzle.size = 15;
    puzzle.rows = QStringList(14, QStringLiteral("#.............."));
    puzzle.rows[0] = QStringLiteral("##..............");
    puzzle.rows.append(QStringLiteral("..............."));
    puzzle.valid = true;

    GameSession session;
    session.loadPuzzle(puzzle);
    session.beginStroke();
    for (int row = 0; row < 14; ++row)
        session.paintCell(row, 0, CellState::Filled);
    session.endStroke();
    QVERIFY(!session.isSolved());
    QCOMPARE(session.cellAt(14, 0), CellState::Crossed);

    session.beginStroke();
    session.paintCell(5, 0, CellState::Unknown);
    session.endStroke();
    QCOMPARE(session.cellAt(14, 0), CellState::Unknown);

    const auto saved = session.snapshot();
    GameSession restored;
    restored.loadPuzzle(puzzle);
    QVERIFY(restored.restoreSnapshot(saved));
    restored.setAutoCross(false);
    restored.setAutoCross(true);
    QCOMPARE(restored.cellAt(14, 0), CellState::Unknown);

    session.beginStroke();
    session.paintCell(5, 0, CellState::Filled);
    session.endStroke();
    QCOMPARE(session.cellAt(14, 0), CellState::Crossed);
}

void NonogramTests::testInProgressPersistence()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    ProgressStore store(dir.filePath(QStringLiteral("progress.ini")));

    Puzzle puzzle;
    puzzle.id = QStringLiteral("test_saved_session");
    puzzle.size = 3;
    puzzle.rows = {QStringLiteral("###"), QStringLiteral("#.."), QStringLiteral("...")};
    puzzle.valid = true;

    GameSession session;
    session.loadPuzzle(puzzle);
    session.beginStroke();
    session.paintCell(0, 0, CellState::Filled);
    session.paintCell(0, 1, CellState::Filled);
    session.paintCell(0, 2, CellState::Filled);
    session.endStroke();
    store.saveInProgress(puzzle, 42, 2, session.snapshot());

    const InProgressRecord saved = store.inProgressFor(puzzle);
    QVERIFY(saved.valid);
    QCOMPARE(saved.seconds, 42);
    QCOMPARE(saved.hintsUsed, 2);

    GameSession restored;
    restored.loadPuzzle(puzzle);
    QVERIFY(restored.restoreSnapshot(saved.board, saved.hintsUsed));
    QCOMPARE(restored.cellAt(0, 2), CellState::Filled);
    QCOMPARE(restored.cellAt(1, 2), CellState::Crossed);
    QCOMPARE(restored.hintsUsed(), 2);

    store.clearInProgress(puzzle.id);
    QVERIFY(!store.inProgressFor(puzzle).valid);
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

void NonogramTests::testMapDocumentRoundTrip()
{
    MapDocument doc;
    doc.title = QStringLiteral("小房子");
    doc.difficulty = Difficulty::Medium;
    doc.size = 5;
    doc.rows = {QStringLiteral("#####"), QStringLiteral("#...#"), QStringLiteral("#.#.#"),
                QStringLiteral("#...#"), QStringLiteral("#####")};
    doc.valid = true;

    QString error;
    const MapDocument parsed = MapDocument::decode(doc.encode(), &error);
    QVERIFY2(parsed.valid, qPrintable(error));
    QCOMPARE(parsed.title, doc.title);
    QCOMPARE(parsed.size, 5);
    QCOMPARE(parsed.rows, doc.rows);
    QCOMPARE(parsed.difficulty, Difficulty::Medium);
    QCOMPARE(parsed.filledCount(), 17);
    QCOMPARE(parsed.stableId(), doc.stableId());
    QVERIFY(MapDocument::isExternalId(parsed.stableId()));

    const Puzzle puzzle = parsed.toPuzzle();
    QVERIFY(puzzle.valid);
    QCOMPARE(puzzle.size, 5);
    QCOMPARE(puzzle.title, doc.title);
    QCOMPARE(puzzle.id, parsed.stableId());
    QCOMPARE(puzzle.rowClues().size(), 5);
    QCOMPARE(puzzle.columnClues().size(), 5);

    // Re-encoding the same geometry keeps the identity stable, so replays keep
    // hitting the same progress record.
    QCOMPARE(MapDocument::fromPuzzle(puzzle).stableId(), parsed.stableId());
}

void NonogramTests::testMapDocumentRejectsBrokenFiles()
{
    QString error;
    QVERIFY(!MapDocument::decode("{ not json", &error).valid);
    QVERIFY(!error.isEmpty());

    const QByteArray shortRows = R"({"format":"nonetgrid-map","size":3,"rows":["###","###"]})";
    QVERIFY(!MapDocument::decode(shortRows, &error).valid);

    const QByteArray longRow = R"({"size":3,"rows":["####","...","..."]})";
    QVERIFY(!MapDocument::decode(longRow, &error).valid);

    const QByteArray empty = R"({"size":3,"rows":["...","...","..."]})";
    QVERIFY(!MapDocument::decode(empty, &error).valid);

    const QByteArray junk = R"({"size":2,"rows":["#?",".."]})";
    QVERIFY(!MapDocument::decode(junk, &error).valid);

    const QByteArray otherFormat = R"({"format":"other","size":2,"rows":["#.",".."]})";
    QVERIFY(!MapDocument::decode(otherFormat, &error).valid);

    const QByteArray tooSmall = R"({"size":1,"rows":["#"]})";
    QVERIFY(!MapDocument::decode(tooSmall, &error).valid);
}

void NonogramTests::testMapDocumentTolerantDecoding()
{
    QString error;
    const QByteArray tolerant = R"({"title":"  ","size":4,"rows":["X.X.","1.1.","....",".0.0"]})";
    const MapDocument doc = MapDocument::decode(tolerant, &error);
    QVERIFY2(doc.valid, qPrintable(error));
    QCOMPARE(doc.rows.at(0), QStringLiteral("#.#."));
    QCOMPARE(doc.rows.at(1), QStringLiteral("#.#."));
    QCOMPARE(doc.rows.at(3), QStringLiteral("...."));
    QVERIFY(!doc.title.isEmpty());
    QCOMPARE(doc.difficulty, Difficulty::Easy);
    QVERIFY(doc.stableId().startsWith(QStringLiteral("ex-")));
}

void NonogramTests::testCustomMapStoreImportAndList()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString shelf = dir.filePath(QStringLiteral("exmaps"));

    CustomMapStore store(shelf);
    QVERIFY(store.ensureDirectory());
    QVERIFY(QFileInfo::exists(shelf));
    QVERIFY(store.documents().isEmpty());

    MapDocument doc;
    doc.title = QStringLiteral("自制廊桥");
    doc.difficulty = Difficulty::Hard;
    doc.size = 6;
    doc.rows = {QStringLiteral("######"), QStringLiteral("#....#"), QStringLiteral("#.##.#"),
                QStringLiteral("#.##.#"), QStringLiteral("#....#"), QStringLiteral("######")};
    doc.valid = true;

    QString savedPath;
    QString error;
    QVERIFY2(store.saveDocument(doc, &savedPath, &error), qPrintable(error));
    QVERIFY(QFileInfo::exists(savedPath));
    QCOMPARE(store.documents().size(), 1);
    QVERIFY(store.contains(doc.stableId()));

    MapDocument other;
    other.title = QStringLiteral("外部关卡");
    other.difficulty = Difficulty::Medium;
    other.size = 4;
    other.rows = {QStringLiteral("####"), QStringLiteral("#..#"), QStringLiteral("#..#"),
                  QStringLiteral("####")};
    other.valid = true;

    const QString outside = dir.filePath(QStringLiteral("outside.ngmap"));
    QVERIFY(other.save(outside, &error));

    const MapDocument imported = store.importFile(outside, &error);
    QVERIFY2(imported.valid, qPrintable(error));
    QCOMPARE(imported.stableId(), other.stableId());
    QCOMPARE(store.documents().size(), 2);

    const QString broken = dir.filePath(QStringLiteral("broken.ngmap"));
    QFile brokenFile(broken);
    QVERIFY(brokenFile.open(QIODevice::WriteOnly));
    brokenFile.write("not a map");
    brokenFile.close();

    QVERIFY(!store.importFile(broken, &error).valid);
    QVERIFY(!error.isEmpty());
    QCOMPARE(store.documents().size(), 2);
}

void NonogramTests::testLanProtocolRoundTrip()
{
    using namespace nonetgrid::lan;

    const Message hello = makeHello(QStringLiteral("小明"));
    const Message helloBack = Message::decode(hello.encode());
    QCOMPARE(helloBack.type, MessageType::Hello);
    QCOMPARE(playerNameOf(helloBack), QStringLiteral("小明"));

    const Message welcome = makeWelcome(QStringLiteral("room-1"), QStringLiteral("房主"),
                                        Difficulty::Hard);
    const Message welcomeBack = Message::decode(welcome.encode());
    QCOMPARE(welcomeBack.type, MessageType::Welcome);
    QCOMPARE(roomIdOf(welcomeBack), QStringLiteral("room-1"));
    QCOMPARE(hostNameOf(welcomeBack), QStringLiteral("房主"));
    bool ok = false;
    QCOMPARE(difficultyOf(welcomeBack, &ok), Difficulty::Hard);
    QVERIFY(ok);

    const Puzzle puzzle = PuzzleLibrary::puzzles(Difficulty::Medium).value(0);
    QVERIFY(puzzle.valid);
    const Message start = makeStart(puzzle, 3000);
    const Message startBack = Message::decode(start.encode());
    QCOMPARE(startBack.type, MessageType::Start);
    QCOMPARE(countdownOf(startBack), 3000);
    const Puzzle transmitted = puzzleOf(startBack);
    QVERIFY(transmitted.valid);
    QCOMPARE(transmitted.id, puzzle.id);
    QCOMPARE(transmitted.size, puzzle.size);
    QCOMPARE(transmitted.rows, puzzle.rows);

    const Message finishBack = Message::decode(makeFinish(8342, 2).encode());
    QCOMPARE(finishBack.type, MessageType::Finish);
    QCOMPARE(elapsedMsOf(finishBack), 8342LL);
    QCOMPARE(hintsOf(finishBack), 2);

    const Message announceBack = Message::decode(
        makeAnnounce(QStringLiteral("room-2"), QStringLiteral("Bob"), Difficulty::Easy, 46000).encode());
    QCOMPARE(announceBack.type, MessageType::Announce);
    QCOMPARE(roomIdOf(announceBack), QStringLiteral("room-2"));
    QCOMPARE(tcpPortOf(announceBack), quint16(46000));
}

void NonogramTests::testLanProtocolRejectsGarbage()
{
    using namespace nonetgrid::lan;

    QCOMPARE(Message::decode("").type, MessageType::Unknown);
    QCOMPARE(Message::decode("not json").type, MessageType::Unknown);
    QCOMPARE(Message::decode(R"({"v":1})").type, MessageType::Unknown);
    QCOMPARE(Message::decode(R"({"t":"mystery"})").type, MessageType::Unknown);

    Message brokenStart;
    brokenStart.type = MessageType::Start;
    QVERIFY(!puzzleOf(Message::decode(brokenStart.encode())).valid);
}

void NonogramTests::testLanPeerHandshakeAndFinish()
{
    using namespace nonetgrid::lan;

    LanPeer host;
    host.setDiscoveryEnabled(false);
    QString error;
    QVERIFY2(host.host(0, QStringLiteral("Host"), QStringLiteral("测试房间"),
                       Difficulty::Easy, &error),
             qPrintable(error));
    QVERIFY(host.tcpPort() != 0);

    LanPeer guest;
    guest.setDiscoveryEnabled(false);
    QSignalSpy guestJoined(&guest, &LanPeer::joined);
    QSignalSpy hostJoined(&host, &LanPeer::opponentJoined);

    QVERIFY2(guest.join(QHostAddress::LocalHost, host.tcpPort(), QStringLiteral("Guest"), &error),
             qPrintable(error));
    QTRY_COMPARE_WITH_TIMEOUT(guestJoined.count(), 1, 5000);
    QTRY_COMPARE_WITH_TIMEOUT(hostJoined.count(), 1, 5000);
    QCOMPARE(host.opponentName(), QStringLiteral("Guest"));
    QCOMPARE(guest.opponentName(), QStringLiteral("Host"));
    QVERIFY(host.isConnected());

    QVERIFY(host.beginRace(1000));
    QTRY_VERIFY_WITH_TIMEOUT(guest.state() == LanPeer::State::Starting, 5000);
    QCOMPARE(guest.state(), LanPeer::State::Starting);
    QVERIFY(host.puzzle().valid);
    QCOMPARE(host.puzzle().title, QStringLiteral("随机关卡"));
    QVERIFY(NonogramSolver::hasUniqueSolution(host.puzzle().size, host.puzzle().rows));
    QCOMPARE(guest.puzzle().id, host.puzzle().id);
    QCOMPARE(guest.puzzle().size, host.puzzle().size);

    QSignalSpy guestFinish(&guest, &LanPeer::opponentFinished);
    host.reportLocalFinished(1234, 0);
    QTRY_COMPARE_WITH_TIMEOUT(guestFinish.count(), 1, 5000);
    QCOMPARE(guestFinish.first().at(0).toLongLong(), 1234LL);

    QSignalSpy guestLeft(&guest, &LanPeer::opponentLeft);
    host.leave();
    QTRY_COMPARE_WITH_TIMEOUT(guestLeft.count(), 1, 5000);
}

void NonogramTests::testOnlineServerAddressParsing()
{
    QString host;
    quint16 port = 0;

    QVERIFY(OnlinePeer::parseServerAddress(QStringLiteral("boardbuddy.cn:11451"), &host, &port));
    QCOMPARE(host, QStringLiteral("boardbuddy.cn"));
    QCOMPARE(port, quint16(11451));

    QVERIFY(OnlinePeer::parseServerAddress(QStringLiteral("tcp://127.0.0.1:1234"), &host, &port));
    QCOMPARE(host, QStringLiteral("127.0.0.1"));
    QCOMPARE(port, quint16(1234));

    QVERIFY(OnlinePeer::parseServerAddress(QStringLiteral("example.com"), &host, &port));
    QCOMPARE(host, QStringLiteral("example.com"));
    QCOMPARE(port, quint16(11451));

    QVERIFY(!OnlinePeer::parseServerAddress(QString(), &host, &port));
    QVERIFY(!OnlinePeer::parseServerAddress(QStringLiteral("host:99999"), &host, &port));
    QVERIFY(!OnlinePeer::parseServerAddress(QStringLiteral("host:abc"), &host, &port));
}

void NonogramTests::testOnlinePeerSession()
{
    QTcpServer server;
    QVERIFY(server.listen(QHostAddress::LocalHost, 0));
    const quint16 port = server.serverPort();

    // A null profile keeps the test away from QSettings; the explicit address
    // overload of connectToServer() is what the test drives.
    OnlinePeer peer(nullptr);
    QSignalSpy identified(&peer, &OnlinePeer::identified);
    QSignalSpy roomCreated(&peer, &OnlinePeer::roomCreated);
    QSignalSpy ready(&peer, &OnlinePeer::opponentReady);
    QSignalSpy startSpy(&peer, &OnlinePeer::raceStarting);
    QSignalSpy resultSpy(&peer, &OnlinePeer::raceResult);

    peer.connectToServer(QStringLiteral("127.0.0.1:%1").arg(port));

    QTRY_VERIFY_WITH_TIMEOUT(server.hasPendingConnections(), 5000);
    QTcpSocket *socket = server.nextPendingConnection();
    QVERIFY(socket);

    auto readFrame = [&socket](int timeoutMs) {
        QElapsedTimer timer;
        timer.start();
        while (timer.elapsed() < timeoutMs) {
            if (socket->canReadLine()) {
                const QByteArray line = socket->readLine().trimmed();
                if (line.isEmpty())
                    continue;
                const QJsonDocument document = QJsonDocument::fromJson(line);
                if (document.isObject())
                    return document.object();
            }
            // qWait() keeps the client socket's event loop alive so buffered
            // writes (and the fake server's reads) actually make progress.
            QTest::qWait(10);
        }
        return QJsonObject();
    };

    auto sendFrame = [&socket](const QJsonObject &frame) {
        QJsonObject copy = frame;
        copy.insert(QStringLiteral("v"), 1);
        socket->write(QJsonDocument(copy).toJson(QJsonDocument::Compact));
        socket->write("\n");
        socket->flush();
    };

    const QJsonObject identify = readFrame(5000);
    QCOMPARE(identify.value(QStringLiteral("t")).toString(), QStringLiteral("identify"));
    QVERIFY(!identify.value(QStringLiteral("name")).toString().isEmpty());

    sendFrame(QJsonObject{
        {QStringLiteral("t"), QStringLiteral("identified")},
        {QStringLiteral("player"), QJsonObject{{QStringLiteral("id"), 7},
                                               {QStringLiteral("name"), QStringLiteral("测试者")}}},
        {QStringLiteral("created"), true}});
    QTRY_COMPARE_WITH_TIMEOUT(identified.count(), 1, 5000);
    QCOMPARE(peer.playerName(), QStringLiteral("测试者"));

    peer.createRoom(Difficulty::Easy);
    const QJsonObject create = readFrame(5000);
    QCOMPARE(create.value(QStringLiteral("t")).toString(), QStringLiteral("room-create"));
    QCOMPARE(create.value(QStringLiteral("difficulty")).toString(), QStringLiteral("easy"));

    sendFrame(QJsonObject{{QStringLiteral("t"), QStringLiteral("room-created")},
                          {QStringLiteral("room"), QStringLiteral("ABCD")},
                          {QStringLiteral("difficulty"), QStringLiteral("easy")}});
    QTRY_COMPARE_WITH_TIMEOUT(roomCreated.count(), 1, 5000);
    QCOMPARE(peer.roomCode(), QStringLiteral("ABCD"));

    sendFrame(QJsonObject{{QStringLiteral("t"), QStringLiteral("peer-ready")}});
    QTRY_COMPARE_WITH_TIMEOUT(ready.count(), 1, 5000);
    QVERIFY(peer.isOpponentReady());

    peer.setReady();
    const QJsonObject readyFrame = readFrame(5000);
    QCOMPARE(readyFrame.value(QStringLiteral("t")).toString(), QStringLiteral("ready"));

    Puzzle puzzle;
    puzzle.id = QStringLiteral("test_01");
    puzzle.title = QStringLiteral("测试题");
    puzzle.difficulty = Difficulty::Easy;
    puzzle.size = 4;
    puzzle.rows = {QStringLiteral("####"), QStringLiteral("#..#"),
                   QStringLiteral("#..#"), QStringLiteral("####")};
    puzzle.valid = true;
    const QJsonObject puzzleObject =
        QJsonDocument::fromJson(MapDocument::fromPuzzle(puzzle).encode()).object();
    sendFrame(QJsonObject{{QStringLiteral("t"), QStringLiteral("start")},
                          {QStringLiteral("puzzleId"), QStringLiteral("test_01")},
                          {QStringLiteral("countdownMs"), 3000},
                          {QStringLiteral("puzzle"), puzzleObject}});
    QTRY_COMPARE_WITH_TIMEOUT(startSpy.count(), 1, 5000);
    QVERIFY(peer.puzzle().valid);
    QCOMPARE(peer.puzzle().size, 8);
    QCOMPARE(peer.puzzle().title, QStringLiteral("随机关卡"));
    QVERIFY(NonogramSolver::hasUniqueSolution(peer.puzzle().size, peer.puzzle().rows));

    sendFrame(QJsonObject{{QStringLiteral("t"), QStringLiteral("result")},
                          {QStringLiteral("winner"), QStringLiteral("guest")},
                          {QStringLiteral("hostMs"), 1200},
                          {QStringLiteral("guestMs"), 900},
                          {QStringLiteral("you"), QStringLiteral("guest")}});
    QTRY_COMPARE_WITH_TIMEOUT(resultSpy.count(), 1, 5000);
    QCOMPARE(resultSpy.first().at(0).toString(), QStringLiteral("guest"));
    QCOMPARE(resultSpy.first().at(1).toLongLong(), 1200LL);
    QCOMPARE(resultSpy.at(0).at(2).toLongLong(), 900LL);

    socket->disconnectFromHost();
}

void NonogramTests::testRaceFlowTransitions()
{
    using Flow = RaceFlow;
    const auto phase = [](const Flow &f) { return static_cast<int>(f.phase()); };
    const auto outcome = [](const Flow &f) { return static_cast<int>(f.outcome()); };
    const auto reason = [](const Flow &f) { return static_cast<int>(f.reason()); };

    // Room lifecycle: host waits, opponent joining moves to ready.
    Flow room;
    room.beginRoom(Flow::Role::Host);
    QCOMPARE(phase(room), static_cast<int>(Flow::Phase::WaitingOpponent));
    room.opponentJoined();
    QCOMPARE(phase(room), static_cast<int>(Flow::Phase::Ready));
    room.countdownStarted();
    QCOMPARE(phase(room), static_cast<int>(Flow::Phase::Countdown));
    room.raceStarted();
    QCOMPARE(phase(room), static_cast<int>(Flow::Phase::Racing));

    // Opponent stops the clock first: immediate loss, and nothing later may
    // rewrite that result (the "late result changed the screen" bug).
    room.remoteFinished(1000);
    QVERIFY(room.isSettled());
    QCOMPARE(outcome(room), static_cast<int>(Flow::Outcome::Lose));
    QCOMPARE(reason(room), static_cast<int>(Flow::EndReason::OpponentFirst));
    room.localFinished(500);
    room.settleFromServer(Flow::Outcome::Win, Flow::EndReason::Finished, 500, 1000);
    QCOMPARE(outcome(room), static_cast<int>(Flow::Outcome::Lose));

    // Both finish: shorter time wins.
    Flow win;
    win.beginRoom(Flow::Role::Guest);
    win.countdownStarted();
    win.raceStarted();
    win.localFinished(900);
    win.remoteFinished(1200);
    QCOMPARE(outcome(win), static_cast<int>(Flow::Outcome::Win));
    QCOMPARE(reason(win), static_cast<int>(Flow::EndReason::Finished));

    Flow lose;
    lose.beginRoom(Flow::Role::Guest);
    lose.countdownStarted();
    lose.raceStarted();
    lose.localFinished(1500);
    lose.remoteFinished(1200);
    QCOMPARE(outcome(lose), static_cast<int>(Flow::Outcome::Lose));

    Flow draw;
    draw.beginRoom(Flow::Role::Guest);
    draw.countdownStarted();
    draw.raceStarted();
    draw.localFinished(1000);
    draw.remoteFinished(1000);
    QCOMPARE(outcome(draw), static_cast<int>(Flow::Outcome::Draw));

    // Surrender both ways.
    Flow gaveUp;
    gaveUp.beginRoom(Flow::Role::Host);
    gaveUp.countdownStarted();
    gaveUp.raceStarted();
    gaveUp.localSurrender();
    QCOMPARE(outcome(gaveUp), static_cast<int>(Flow::Outcome::Lose));
    QCOMPARE(reason(gaveUp), static_cast<int>(Flow::EndReason::Surrendered));

    Flow opponentGaveUp;
    opponentGaveUp.beginRoom(Flow::Role::Host);
    opponentGaveUp.countdownStarted();
    opponentGaveUp.raceStarted();
    opponentGaveUp.remoteSurrender();
    QCOMPARE(outcome(opponentGaveUp), static_cast<int>(Flow::Outcome::Win));
    QCOMPARE(reason(opponentGaveUp), static_cast<int>(Flow::EndReason::OpponentSurrendered));

    // Opponent leaves mid-race = forfeit win; leaving before the race just
    // empties the room.
    Flow abandoned;
    abandoned.beginRoom(Flow::Role::Host);
    abandoned.countdownStarted();
    abandoned.raceStarted();
    abandoned.opponentLeft();
    QCOMPARE(outcome(abandoned), static_cast<int>(Flow::Outcome::Win));
    QCOMPARE(reason(abandoned), static_cast<int>(Flow::EndReason::OpponentLeft));

    Flow emptied;
    emptied.beginRoom(Flow::Role::Host);
    emptied.opponentJoined();
    emptied.opponentLeft();
    QVERIFY(!emptied.isSettled());
    QCOMPARE(phase(emptied), static_cast<int>(Flow::Phase::WaitingOpponent));

    // A server frame only aligns a race that has not settled locally yet.
    Flow aligned;
    aligned.beginRoom(Flow::Role::Guest);
    aligned.countdownStarted();
    aligned.raceStarted();
    aligned.settleFromServer(Flow::Outcome::Lose, Flow::EndReason::LeftByMe, -1, 4000);
    QVERIFY(aligned.isSettled());
    QCOMPARE(outcome(aligned), static_cast<int>(Flow::Outcome::Lose));
    QCOMPARE(aligned.remoteMs(), qint64(4000));
}

QTEST_MAIN(NonogramTests)
#include "tst_nonogram.moc"
