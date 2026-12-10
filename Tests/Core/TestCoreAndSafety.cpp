#include "Core/FanCurve/FanCurveEngine.h"
#include "Core/Profiles/ProfileManager.h"
#include "Core/Safety/SafetyController.h"
#ifdef _WIN32
#include "Hardware/Windows/BootCamp/WindowsSmcBridgeClient.h"
#endif

#include <QTemporaryDir>
#include <QtTest>
#include <limits>

using namespace mbfcc::core;

class TestCoreAndSafety : public QObject {
    Q_OBJECT

private slots:
    void testSensorValidation()
    {
        SafetyController safety;
        const QDateTime now = QDateTime::currentDateTime();

        SensorReading ok{QStringLiteral("TC0P"), QStringLiteral("CPU"), QStringLiteral("TC0P"),
                         SensorCategory::Cpu, 62.5, true, SensorStatus::Ok, now};
        QVERIFY(safety.validateSensor(ok, now).valid);

        SensorReading outOfRange = ok;
        outOfRange.temperatureC = 180.0;
        const auto resRange = safety.validateSensor(outOfRange, now);
        QVERIFY(!resRange.valid);
        QCOMPARE(resRange.status, SensorStatus::OutOfRange);

        SensorReading nanSensor = ok;
        nanSensor.temperatureC = std::numeric_limits<double>::quiet_NaN();
        QVERIFY(!safety.validateSensor(nanSensor, now).valid);

        SensorReading stale = ok;
        stale.lastUpdated = now.addSecs(-15);
        const auto resStale = safety.validateSensor(stale, now);
        QVERIFY(!resStale.valid);
        QCOMPARE(resStale.status, SensorStatus::Stale);
    }

    void testSafetyClampingRampAndCriticalOverride()
    {
        SafetyController safety;
        FanInfo fan{0, QStringLiteral("fan0"), QStringLiteral("Left Fan"), 2500, 2500, 2160, 5920, true, true, FanControlMode::ManualRpm};

        // Clamping + ramp limiting
        const auto dec = safety.computeSafeTarget(fan, 10000, 2500, 250, true);
        QVERIFY(dec.writeAllowed);
        QVERIFY(dec.clamped);
        QVERIFY(dec.rampLimited);
        QCOMPARE(dec.safeTargetRpm, 2750);

        // Read-only backend blocks writes
        const auto blocked = safety.computeSafeTarget(fan, 4000, 2500, 250, false);
        QVERIFY(!blocked.writeAllowed);

        // Critical override forces maxRpm
        QVERIFY(safety.evaluateCriticalOverride(96.0));
        const auto crit = safety.computeSafeTarget(fan, 3000, 2500, 250, true);
        QVERIFY(crit.writeAllowed);
        QVERIFY(crit.criticalOverrideActive);
        QCOMPARE(crit.safeTargetRpm, 5920);
    }

    void testFanCurveInterpolationAndHysteresis()
    {
        FanCurveEngine engine;
        FanCurveConfig curve = FanCurveEngine::conservativeDefault(QStringLiteral("fan0"), QStringLiteral("TC0P"), 2000, 6000);
        curve.hysteresisC = 3.0;

        QString err;
        QVERIFY(FanCurveEngine::validateCurve(curve, 2000, 6000, &err));

        const int rpmAt60 = engine.evaluate(curve, 60.0);
        // Small drop of 1.5°C (< 3.0°C hysteresis) should hold previous RPM
        const int rpmAt58_5 = engine.evaluate(curve, 58.5);
        QCOMPARE(rpmAt58_5, rpmAt60);

        // Larger drop of 4.0°C (>= 3.0°C hysteresis) should step down
        const int rpmAt56 = engine.evaluate(curve, 56.0);
        QVERIFY(rpmAt56 < rpmAt60);
    }

    void testProfilePersistenceAndValidation()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("profiles.json"));

        ProfileManager pm(path);
        FanProfile custom;
        custom.id = QStringLiteral("quiet_manual");
        custom.name = QStringLiteral("Quiet Manual");
        custom.defaultMode = FanControlMode::ManualRpm;
        custom.manualTargetsByFan.insert(QStringLiteral("fan0"), 2400);
        pm.upsertProfile(custom);
        QVERIFY(pm.save());

        ProfileManager reloaded(path);
        QVERIFY(reloaded.load());
        const auto found = reloaded.findById(QStringLiteral("quiet_manual"));
        QVERIFY(found.has_value());
        QCOMPARE(found->manualTargetsByFan.value(QStringLiteral("fan0")), 2400);

        QVector<FanInfo> fans = {
            {0, QStringLiteral("fan0"), QStringLiteral("Left Fan"), 2160, 2160, 2160, 5920, true, true, FanControlMode::SystemAuto}
        };
        QVector<SensorReading> sensors = {
            {QStringLiteral("TC0P"), QStringLiteral("CPU"), QStringLiteral("TC0P"), SensorCategory::Cpu, 50.0, true, SensorStatus::Ok, QDateTime::currentDateTime()}
        };
        QString err;
        QVERIFY(ProfileManager::validateForHardware(*found, fans, sensors, &err));

        // Out-of-bounds profile must fail validation
        custom.manualTargetsByFan.insert(QStringLiteral("fan0"), 9000);
        QVERIFY(!ProfileManager::validateForHardware(custom, fans, sensors, &err));
    }

#ifdef _WIN32
    void testSmcBridgeDecoding()
    {
        mbfcc::hardware::BridgeSmcValue tempVal;
        tempVal.dataType = QStringLiteral("sp78");
        tempVal.dataSize = 2;
        tempVal.bytes[0] = 0x38; // 56.5 C = 56 * 256 + 128 = 0x3880
        tempVal.bytes[1] = 0x80;
        const auto decodedTemp = mbfcc::hardware::WindowsSmcBridgeClient::decodeTemperatureSp78(tempVal);
        QVERIFY(decodedTemp.has_value());
        QVERIFY(qAbs(*decodedTemp - 56.5) < 0.01);

        mbfcc::hardware::BridgeSmcValue rpmVal;
        rpmVal.dataType = QStringLiteral("fpe2");
        rpmVal.dataSize = 2;
        // 2160 RPM << 2 = 8640 = 0x21C0
        rpmVal.bytes[0] = 0x21;
        rpmVal.bytes[1] = 0xC0;
        const auto decodedRpm = mbfcc::hardware::WindowsSmcBridgeClient::decodeFanRpm(rpmVal);
        QVERIFY(decodedRpm.has_value());
        QCOMPARE(*decodedRpm, 2160);
    }
#endif
};

QTEST_MAIN(TestCoreAndSafety)
#include "TestCoreAndSafety.moc"
