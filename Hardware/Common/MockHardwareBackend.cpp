#include "Hardware/Common/MockHardwareBackend.h"

#include <QDateTime>
#include <QtMath>

namespace mbfcc::hardware {

MockHardwareBackend::MockHardwareBackend()
{
    const QDateTime now = QDateTime::currentDateTime();
    m_sensors = {
        {QStringLiteral("TC0P"), QStringLiteral("CPU Proximity"), QStringLiteral("TC0P"), core::SensorCategory::Cpu, 52.4, true, core::SensorStatus::Ok, now},
        {QStringLiteral("TC0E"), QStringLiteral("CPU Core PECI"), QStringLiteral("TC0E"), core::SensorCategory::Cpu, 56.1, true, core::SensorStatus::Ok, now},
        {QStringLiteral("TG0P"), QStringLiteral("GPU Proximity (Radeon Pro 560)"), QStringLiteral("TG0P"), core::SensorCategory::Gpu, 49.0, true, core::SensorStatus::Ok, now},
        {QStringLiteral("Tm0P"), QStringLiteral("Memory Proximity"), QStringLiteral("Tm0P"), core::SensorCategory::Memory, 42.3, true, core::SensorStatus::Ok, now},
        {QStringLiteral("TB0T"), QStringLiteral("Battery TS_MAX"), QStringLiteral("TB0T"), core::SensorCategory::Battery, 33.8, true, core::SensorStatus::Ok, now},
        {QStringLiteral("Ts0P"), QStringLiteral("Palm Rest"), QStringLiteral("Ts0P"), core::SensorCategory::Ambient, 31.2, true, core::SensorStatus::Ok, now},
    };

    m_fans = {
        {0, QStringLiteral("fan0"), QStringLiteral("Left Fan"), 2160, 2160, 2160, 5920, true, true, core::FanControlMode::SystemAuto},
        {1, QStringLiteral("fan1"), QStringLiteral("Right Fan"), 2000, 2000, 2000, 5480, true, true, core::FanControlMode::SystemAuto},
    };
    m_fanManualOverride = {false, false};
}

bool MockHardwareBackend::initialize(QString* errorOut)
{
    Q_UNUSED(errorOut);
    m_initialized = true;
    return true;
}

void MockHardwareBackend::shutdown()
{
    m_initialized = false;
}

BackendCapabilities MockHardwareBackend::capabilities() const
{
    BackendCapabilities caps;
    caps.backendName = QStringLiteral("MockHardwareBackend");
    caps.platformName = QStringLiteral("Simulation (MacBookPro14,3)");
    caps.deviceModel = QStringLiteral("MacBookPro14,3 (Simulated)");
    caps.isSimulated = true;
    caps.supportsSensorRead = true;
    caps.supportsFanRpmRead = true;
    caps.supportsManualControl = m_manualControlSupported;
    caps.supportsFanCurve = m_manualControlSupported;
    caps.supportsRestoreDefault = true;
    caps.validationStatus = QStringLiteral("Simulated hardware profile for Core/UI development and testing.");
    return caps;
}

bool MockHardwareBackend::readSensors(QVector<core::SensorReading>& outSensors, QString* errorOut)
{
    if (!m_initialized || m_simulateReadFailure) {
        if (errorOut) *errorOut = QStringLiteral("Simulated sensor read failure.");
        return false;
    }

    ++m_tickCounter;
    const QDateTime now = QDateTime::currentDateTime();

    // Gentle thermal drift unless overridden by tests
    for (int i = 0; i < m_sensors.size(); ++i) {
        m_sensors[i].lastUpdated = now;
        const double wave = 0.6 * qSin((m_tickCounter + i) * 0.35);
        m_sensors[i].temperatureC = qBound(25.0, m_sensors[i].temperatureC + wave * 0.15, 105.0);
    }

    outSensors = m_sensors;
    return true;
}

bool MockHardwareBackend::readFans(QVector<core::FanInfo>& outFans, QString* errorOut)
{
    if (!m_initialized || m_simulateReadFailure) {
        if (errorOut) *errorOut = QStringLiteral("Simulated fan read failure.");
        return false;
    }

    const double cpuTemp = m_sensors.isEmpty() ? 50.0 : m_sensors.first().temperatureC;

    for (int i = 0; i < m_fans.size(); ++i) {
        auto& fan = m_fans[i];
        fan.manualSupported = m_manualControlSupported;

        if (!m_fanManualOverride[i]) {
            // Simulate firmware auto fan curve
            const double ratio = qBound(0.0, (cpuTemp - 45.0) / 45.0, 1.0);
            fan.targetRpm = fan.minRpm + qRound(ratio * (fan.maxRpm - fan.minRpm));
        }

        // Converge current RPM toward target RPM
        const int diff = fan.targetRpm - fan.currentRpm;
        if (qAbs(diff) <= 120) {
            fan.currentRpm = fan.targetRpm;
        } else {
            fan.currentRpm += (diff > 0 ? 120 : -120);
        }
    }

    outFans = m_fans;
    return true;
}

bool MockHardwareBackend::setFanTargetRpm(int fanIndex, int targetRpm, QString* errorOut)
{
    if (!m_initialized) {
        if (errorOut) *errorOut = QStringLiteral("Backend not initialized.");
        return false;
    }
    if (!m_manualControlSupported) {
        if (errorOut) *errorOut = QStringLiteral("Manual control disabled on mock backend.");
        return false;
    }
    if (fanIndex < 0 || fanIndex >= m_fans.size()) {
        if (errorOut) *errorOut = QStringLiteral("Invalid fan index: %1").arg(fanIndex);
        return false;
    }

    auto& fan = m_fans[fanIndex];
    fan.targetRpm = qBound(fan.minRpm, targetRpm, fan.maxRpm);
    m_fanManualOverride[fanIndex] = true;
    return true;
}

bool MockHardwareBackend::restoreSystemAuto(int fanIndex, QString* errorOut)
{
    Q_UNUSED(errorOut);
    if (fanIndex < 0) {
        for (int i = 0; i < m_fanManualOverride.size(); ++i) {
            m_fanManualOverride[i] = false;
        }
    } else if (fanIndex < m_fanManualOverride.size()) {
        m_fanManualOverride[fanIndex] = false;
    }
    return true;
}

void MockHardwareBackend::setSimulatedTemperature(const QString& sensorId, double tempC)
{
    for (auto& s : m_sensors) {
        if (s.id == sensorId) {
            s.temperatureC = tempC;
            s.lastUpdated = QDateTime::currentDateTime();
            break;
        }
    }
}

int MockHardwareBackend::lastCommandedTargetRpm(int fanIndex) const
{
    if (fanIndex < 0 || fanIndex >= m_fans.size()) {
        return 0;
    }
    return m_fans[fanIndex].targetRpm;
}

} // namespace mbfcc::hardware
