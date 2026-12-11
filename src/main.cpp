#include "MainWindow.h"
#include "Settings.h"
#include "Theme.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QStyleFactory>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
    QApplication::setApplicationName(QStringLiteral("music-idea-tagger"));
    QApplication::setApplicationDisplayName(QStringLiteral("Music Idea Tagger"));
    QApplication::setApplicationVersion(QStringLiteral("0.1.0"));
    QApplication::setDesktopFileName(QStringLiteral("music-idea-tagger"));
    Theme::apply(Theme::Mode(appSettings().value(QStringLiteral("ui/theme"), int(Theme::System)).toInt()));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Browse, audition and categorise your musical recordings."));
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addPositionalArgument(QStringLiteral("folder"), QStringLiteral("Folder of recordings to open."));
    parser.process(app);

    const QStringList args = parser.positionalArguments();
    MainWindow w(args.isEmpty() ? QString() : args.first());
    w.show();
    return app.exec();
}
