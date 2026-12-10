#include "Core/Diagnostics/DiagnosticLogger.h"
#include "Core/FanEngine/FanEngine.h"
#include "Core/Profiles/ProfileManager.h"
#include "Hardware/Common/MockHardwareBackend.h"

#include <QTemporaryDir>
#include <QtTest>

using namespace mbfcc::core;
using namespace mbfcc::hardware;

class TestFanEngineIntegration : public QObject {
    Q_OBJECT

private slots:
    void testReadOnlyBackendBlocksManualControl()
    {
        auto mock = std::make_unique<MockHardwareBackend>();
        mock->setManualControlSupported(false);

        DiagnosticLogger logger;
        QTemporaryDir dir;
        ProfileManager pm(dir.filePath(QStringLiteral("p.json")));

        FanEngine engine(std::move(mock), &logger, &pm);
        QVERIFY(engine.start(5000));
        QCOMPARE(engine.activeMode(), FanControlMode::ReadOnly);

        QString err;
        QVERIFY(!engine.setManualFanRpm(QStringLiteral("fan0"), 3500, &err));
        QVERIFY(!err.isEmpty());
        engine.stop();
    }

    void testCriticalOverrideAndWatchdogRecovery()
    {
        auto mock = std::make_unique<MockHardwareBackend>();
        MockHardwareBackend* rawMock = mock.get();

        DiagnosticLogger logger;
        QTemporaryDir dir;
        ProfileManager pm(dir.filePath(QStringLiteral("p.json")));

        FanEngine engine(std::move(mock), &logger, &pm);
        QVERIFY(engine.start(5000));

        QString err;
        QVERIFY(engine.setManualFanRpm(QStringLiteral("fan0"), 2500, &err));

        // Simulate thermal spike above 95C
        rawMock->setSimulatedTemperature(QStringLiteral("TC0P"), 97.5);
        engine.tick();
        QVERIFY(engine.safetyController()->isCriticalOverrideActive());
        QCOMPARE(rawMock->lastCommandedTargetRpm(0), 5920);

        // Simulate 3 consecutive backend failures -> watchdog trips and restores SystemAuto
        rawMock->setSimulateReadFailure(true);
        engine.tick();
        engine.tick();
        engine.tick();
        QVERIFY(engine.safetyController()->isWatchdogTripped());
        QCOMPARE(engine.activeMode(), FanControlMode::SystemAuto);

        engine.stop();
    }
};

QTEST_MAIN(TestFanEngineIntegration)
#include "TestFanEngineIntegration.moc"
