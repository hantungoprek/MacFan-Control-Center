#include "Core/Diagnostics/DiagnosticLogger.h"
#include "Core/FanEngine/FanEngine.h"
#include "Core/Profiles/ProfileManager.h"
#include "Hardware/Common/BackendFactory.h"
#include "UI/MainWindow.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QPalette>
#include <QStyleFactory>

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
    parser.addOption(mockOpt);
    parser.process(app);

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
