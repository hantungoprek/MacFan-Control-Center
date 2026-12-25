#include "Core/Diagnostics/DiagnosticLogger.h"
#include "Core/FanEngine/FanEngine.h"
#include "Core/Profiles/ProfileManager.h"
#include "Hardware/Common/BackendFactory.h"
#include "UI/MainWindow.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QPalette>
#include <QProcess>
#include <QStyleFactory>

#ifdef Q_OS_MACOS
#include <unistd.h>

namespace {

QString shellQuote(const QString& arg)
{
    QString quoted = arg;
    quoted.replace(QLatin1Char('\''), QStringLiteral("'\\''"));
    return QLatin1Char('\'') + quoted + QLatin1Char('\'');
}

QString appleScriptEscape(const QString& text)
{
    QString escaped = text;
    escaped.replace(QLatin1Char('\\'), QStringLiteral("\\\\"));
    escaped.replace(QLatin1Char('"'), QStringLiteral("\\\""));
    return escaped;
}

bool relaunchWithAdminPrivileges(const QString& executablePath)
{
    // Launch detached in the background so osascript returns immediately once auth succeeds.
    // Pass --no-elevate to guarantee the relaunched process can never loop.
    const QString shellCmd = QStringLiteral("%1 --no-elevate >/dev/null 2>&1 &")
                                 .arg(shellQuote(executablePath));
    const QString script = QStringLiteral(
        "do shell script \"%1\" with administrator privileges with prompt "
        "\"MacBook Fan Control Center requires administrator privileges to control MacBook fans.\"")
        .arg(appleScriptEscape(shellCmd));

    QProcess proc;
    proc.start(QStringLiteral("/usr/bin/osascript"), {QStringLiteral("-e"), script});
    if (!proc.waitForFinished(-1)) {
        return false;
    }
    return proc.exitStatus() == QProcess::NormalExit && proc.exitCode() == 0;
}

} // namespace
#endif

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("MacBookFanControlCenter"));
    QApplication::setOrganizationName(QStringLiteral("MacBookFanControlCenter"));
    QApplication::setApplicationVersion(QStringLiteral("0.1.0"));

    QApplication::setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
    QPalette darkPalette;
    darkPalette.setColor(QPalette::Window, QColor(15, 23, 42));
    darkPalette.setColor(QPalette::WindowText, QColor(226, 232, 240));
    darkPalette.setColor(QPalette::Base, QColor(30, 41, 59));
    darkPalette.setColor(QPalette::AlternateBase, QColor(15, 23, 42));
    darkPalette.setColor(QPalette::Text, QColor(226, 232, 240));
    darkPalette.setColor(QPalette::Button, QColor(30, 41, 59));
    darkPalette.setColor(QPalette::ButtonText, QColor(226, 232, 240));
    darkPalette.setColor(QPalette::Highlight, QColor(14, 165, 233));
    darkPalette.setColor(QPalette::HighlightedText, Qt::white);
    app.setPalette(darkPalette);

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("MacBook Fan Control Center"));
    parser.addHelpOption();
    parser.addVersionOption();
    QCommandLineOption mockOpt(QStringLiteral("mock"), QStringLiteral("Run with simulated MacBookPro14,3 hardware backend"));
    QCommandLineOption noElevateOpt(QStringLiteral("no-elevate"), QStringLiteral("Skip automatic administrator privilege prompt on macOS"));
    parser.addOption(mockOpt);
    parser.addOption(noElevateOpt);
    parser.process(app);

#ifdef Q_OS_MACOS
    if (!parser.isSet(mockOpt) && !parser.isSet(noElevateOpt) && geteuid() != 0) {
        if (relaunchWithAdminPrivileges(QCoreApplication::applicationFilePath())) {
            return 0;
        }
    }
#endif

    mbfcc::core::DiagnosticLogger logger;
    mbfcc::core::ProfileManager profileManager;
    profileManager.load();

    auto backend = mbfcc::hardware::BackendFactory::createBackend(parser.isSet(mockOpt));
    mbfcc::core::FanEngine engine(std::move(backend), &logger, &profileManager);
    engine.start(1500);

    mbfcc::ui::MainWindow window(&engine, &profileManager, &logger);
    window.show();

    const int rc = app.exec();
    engine.stop();
    return rc;
}
