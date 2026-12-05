// Exports the built-in NonetGrid puzzle library as .ngmap files for the
// online server (data/puzzles/*.ngmap).
//
// Build target: nonetgrid_puzzles (see CMakeLists.txt)
//   .\out\build-dsh\nonetgrid_puzzles.exe out\puzzles
// then upload:
//   scp out\puzzles\*.ngmap ubuntu@<host>:~/nonetgrid-server/data/puzzles/
// and reload the service:
//   sudo kill -HUP $(systemctl show -p MainPID --value nonetgrid)

#include "core/model/MapDocument.h"
#include "core/model/PuzzleLibrary.h"

#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QStringList>

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    const QStringList args = app.arguments();
    const QString outDir = args.size() > 1 ? args.at(1) : QStringLiteral("puzzles");

    if (!QDir().mkpath(outDir)) {
        qWarning().noquote() << "cannot create output directory:" << outDir;
        return 1;
    }

    int exported = 0;
    const QList<nonetgrid::Puzzle> &all = nonetgrid::PuzzleLibrary::all();
    for (const nonetgrid::Puzzle &puzzle : all) {
        if (!puzzle.valid) {
            qWarning().noquote() << "skip invalid puzzle" << puzzle.id;
            continue;
        }
        const nonetgrid::MapDocument doc =
            nonetgrid::MapDocument::fromPuzzle(puzzle, puzzle.title);
        const QString filePath = QDir(outDir).filePath(puzzle.id + QStringLiteral(".ngmap"));
        QString error;
        if (!doc.save(filePath, &error)) {
            qWarning().noquote() << "failed to write" << filePath << error;
            continue;
        }
        ++exported;
        qInfo().noquote() << "wrote" << QFileInfo(filePath).fileName()
                          << doc.size << "x" << doc.size
                          << nonetgrid::Puzzle::infoFor(puzzle.difficulty).key;
    }

    qInfo() << "exported" << exported << "of" << all.size() << "puzzles to" << outDir;
    return exported > 0 ? 0 : 1;
}
