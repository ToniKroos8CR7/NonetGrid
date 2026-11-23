#include "app/MainWindow.h"
#include "audio/PianoAudioEngine.h"

#include <QApplication>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("NonetGrid"));
    app.setOrganizationName(QStringLiteral("NonetGrid"));

    QObject::connect(&app, &QCoreApplication::aboutToQuit, [] {
        nonetgrid::PianoAudioEngine::instance().shutdown();
    });

    nonetgrid::MainWindow window;
    window.show();
    return QCoreApplication::exec();
}
