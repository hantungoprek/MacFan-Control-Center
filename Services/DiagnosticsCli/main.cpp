#include "Hardware/Common/BackendFactory.h"

#include <QCommandLineParser>
#include <QCoreApplication>
#include <QTextStream>

int main(int argc, char* argv[])
{
    QCoreApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("mbfcc_diag"));
    QCoreApplication::setApplicationVersion(QStringLiteral("0.1.0"));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Read-only hardware diagnostic utility for MacBook Fan Control Center"));
    parser.addHelpOption();
    parser.addVersionOption();

    QCommandLineOption mockOpt(QStringLiteral("mock"), QStringLiteral("Use simulated MacBookPro14,3 hardware backend"));
    QCommandLineOption setFanOpt(QStringLiteral("set-fan"), QStringLiteral("Test manual fan control: --set-fan <index>:<rpm>"), QStringLiteral("spec"));
    QCommandLineOption restoreOpt(QStringLiteral("restore-auto"), QStringLiteral("Restore all fans to System Automatic control"));
    parser.addOption(mockOpt);
    parser.addOption(setFanOpt);
    parser.addOption(restoreOpt);
    parser.process(app);

    const bool useMock = parser.isSet(mockOpt);
    auto backend = mbfcc::hardware::BackendFactory::createBackend(useMock);

    QTextStream out(stdout);
    QString err;
    const bool ok = backend->initialize(&err);
    const auto caps = backend->capabilities();

    out << "=== MacBook Fan Control Center Diagnostics ===" << Qt::endl;
    out << "Backend           : " << caps.backendName << Qt::endl;
    out << "Platform          : " << caps.platformName << Qt::endl;
    out << "Device Model      : " << caps.deviceModel << Qt::endl;
    out << "Initialized       : " << (ok ? "YES" : "NO") << Qt::endl;
    if (!err.isEmpty()) {
        out << "Init Note         : " << err << Qt::endl;
    }
    out << "Sensor Read       : " << (caps.supportsSensorRead ? "Supported" : "Unsupported") << Qt::endl;
    out << "Fan RPM Read      : " << (caps.supportsFanRpmRead ? "Supported" : "Unsupported") << Qt::endl;
    out << "Manual Control    : " << (caps.supportsManualControl ? "Supported" : "Disabled / Read-Only") << Qt::endl;
    out << "Fan Curve         : " << (caps.supportsFanCurve ? "Supported" : "Disabled / Read-Only") << Qt::endl;
    out << "Validation Status : " << caps.validationStatus << Qt::endl;

    QVector<mbfcc::core::SensorReading> sensors;
    QString sensorErr;
    if (backend->readSensors(sensors, &sensorErr) && !sensors.isEmpty()) {
        out << Qt::endl << "--- Sensors ---" << Qt::endl;
        if (!sensorErr.isEmpty()) {
            out << "  (Read Note: " << sensorErr << ")" << Qt::endl;
        }
        for (const auto& s : sensors) {
            out << QStringLiteral("  [%1] %2 : %3 C (%4)")
                       .arg(s.id, s.name)
                       .arg(s.temperatureC, 0, 'f', 1)
                       .arg(s.valid ? QStringLiteral("OK") : QStringLiteral("UNAVAILABLE"))
                << Qt::endl;
        }
    }

    QVector<mbfcc::core::FanInfo> fans;
    if (backend->readFans(fans) && !fans.isEmpty()) {
        out << Qt::endl << "--- Fans ---" << Qt::endl;
        for (const auto& f : fans) {
            out << QStringLiteral("  [%1] %2 : %3 RPM (Min %4 / Max %5 / Target %6)")
                       .arg(f.id, f.name)
                       .arg(f.currentRpm)
                       .arg(f.minRpm)
                       .arg(f.maxRpm)
                       .arg(f.targetRpm)
                << Qt::endl;
        }
    }

    if (parser.isSet(setFanOpt)) {
        const QStringList parts = parser.value(setFanOpt).split(QLatin1Char(':'));
        if (parts.size() == 2) {
            bool idxOk = false, rpmOk = false;
            const int fanIdx = parts[0].toInt(&idxOk);
            const int rpm = parts[1].toInt(&rpmOk);
            QString ctrlErr;
            if (idxOk && rpmOk && backend->setFanTargetRpm(fanIdx, rpm, &ctrlErr)) {
                out << Qt::endl << "Set fan " << fanIdx << " target to " << rpm << " RPM: OK" << Qt::endl;
            } else {
                out << Qt::endl << "Set fan FAILED: " << ctrlErr << Qt::endl;
            }
        }
    } else if (parser.isSet(restoreOpt)) {
        QString ctrlErr;
        if (backend->restoreSystemAuto(-1, &ctrlErr)) {
            out << Qt::endl << "Restore System Auto: OK" << Qt::endl;
        } else {
            out << Qt::endl << "Restore System Auto FAILED: " << ctrlErr << Qt::endl;
        }
    }

    backend->shutdown();
    return ok ? 0 : 1;
}
