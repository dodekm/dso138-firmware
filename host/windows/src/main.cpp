#include "window.hpp"
#include "studio_style.hpp"

#include <QApplication>
#include <QCommandLineParser>
#include <QFont>
#include <QStyleFactory>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("DSO138 Studio"));
    QApplication::setApplicationVersion(QStringLiteral(DSO138_STUDIO_VERSION));
    QApplication::setOrganizationName(QStringLiteral("DSO138 Firmware Project"));
    QApplication::setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
    QApplication::setFont(QFont(QStringLiteral("Segoe UI"), 10));
    QApplication::setWindowIcon(dso::studio::icon(dso::studio::Symbol::Scope));

    QCommandLineParser parser;
    parser.setApplicationDescription(
        QStringLiteral("Control, view, measure and export DSO138 oscilloscope captures."));
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addPositionalArgument(QStringLiteral("capture"),
                                 QStringLiteral("Optional .dso138 capture file"));
    parser.process(app);

    dso::MainWindow window;
    window.show();
    const auto arguments = parser.positionalArguments();
    if (!arguments.isEmpty())
    {
        window.openCaptureFile(arguments.front());
    }
    return app.exec();
}
