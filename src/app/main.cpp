#include "app/application.h"
#include "app/singleinstance.h"
#include "services/logging/logger.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QIcon>

using namespace Qt::StringLiterals;

namespace {

/// The game runs in XWayland through Proton. A native Wayland client could not
/// find it, stay above it or send it keys, so the application runs beside it.
void preferXWayland()
{
#if defined(Q_OS_LINUX)
    if (!qEnvironmentVariableIsSet("QT_QPA_PLATFORM") && qEnvironmentVariableIsSet("DISPLAY"))
        qputenv("QT_QPA_PLATFORM", "xcb");
#endif
}

} // namespace

int main(int argc, char *argv[])
{
    preferXWayland();

    QApplication app(argc, argv);
    QApplication::setApplicationName(u"exile-companion"_s);
    QApplication::setApplicationDisplayName(u"Exile Companion"_s);
    QApplication::setApplicationVersion(QStringLiteral(EC_VERSION));
    QApplication::setDesktopFileName(u"exile-companion"_s);
    QApplication::setWindowIcon(QIcon(u":/icons/exile-companion.svg"_s));
    QApplication::setQuitOnLastWindowClosed(false);

    QCommandLineParser parser;
    parser.setApplicationDescription(u"Price checking companion for Path of Exile 2"_s);
    parser.addHelpOption();
    parser.addVersionOption();
    const QCommandLineOption hidden(u"hidden"_s, u"Start in the system tray."_s);
    parser.addOption(hidden);
    parser.process(app);

    ec::SingleInstance instance(u"exile-companion"_s);
    if (!instance.acquire())
        return 0;

    const auto paths = ec::Application::Paths::standard();
    ec::logging::install(paths.logFile);
    qInfo().noquote() << "Exile Companion" << QApplication::applicationVersion() << "on Qt" << qVersion()
                      << QApplication::platformName();

    int status = 1;
    {
        ec::Application application(paths, {});
        QObject::connect(&instance, &ec::SingleInstance::activationRequested, &application,
                         &ec::Application::showMainWindow);
        if (application.start(!parser.isSet(hidden)))
            status = QApplication::exec();
        else
            qCritical() << "The interface could not be loaded";
    }
    ec::logging::uninstall();
    return status;
}
