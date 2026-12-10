#include "Hardware/macOS/IOKit/MacOSHardwareBackend.h"

#include <QDateTime>
#include <cstdio>

namespace mbfcc::hardware {

bool MacOSHardwareBackend::initialize(QString* errorOut)
{
    if (!m_smc.open(errorOut)) {
        return false;
    }
    m_fanCount = m_smc.readUInt8("FNum").value_or(0);
    return true;
}

void MacOSHardwareBackend::shutdown()
{
    m_smc.close();
}

BackendCapabilities MacOSHardwareBackend::capabilities() const
{
    BackendCapabilities caps;
    caps.backendName = QStringLiteral("MacOSHardwareBackend (AppleSMC)");
    caps.platformName = QStringLiteral("macOS (Intel)");
    caps.deviceModel = QStringLiteral("Intel MacBook (AppleSMC)");
    caps.isSimulated = false;
    caps.supportsSensorRead = m_smc.isOpen();
    caps.supportsFanRpmRead = m_smc.isOpen() && m_fanCount > 0;
    caps.supportsManualControl = false;
    caps.supportsFanCurve = false;
    caps.supportsRestoreDefault = false;
    caps.validationStatus = QStringLiteral("Milestone 1 Read-Only AppleSMC backend. Write control disabled pending hardware validation.");
    return caps;
}

bool MacOSHardwareBackend::readSensors(QVector<core::SensorReading>& outSensors, QString* errorOut)
{
    Q_UNUSED(errorOut);
    outSensors.clear();
    if (!m_smc.isOpen()) {
        return false;
    }

    struct KeyDef {
        const char* key;
        const char* name;
        core::SensorCategory cat;
    };
    static constexpr KeyDef kKeys[] = {
        {"TC0P", "CPU Proximity", core::SensorCategory::Cpu},
        {"TC0E", "CPU Core PECI", core::SensorCategory::Cpu},
        {"TG0P", "GPU Proximity", core::SensorCategory::Gpu},
        {"Tm0P", "Memory Proximity", core::SensorCategory::Memory},
        {"TB0T", "Battery TS_MAX", core::SensorCategory::Battery},
        {"Ts0P", "Palm Rest", core::SensorCategory::Ambient},
    };

    const QDateTime now = QDateTime::currentDateTime();
    for (const auto& def : kKeys) {
        core::SensorReading r;
        r.id = QString::fromLatin1(def.key);
        r.hardwareKey = r.id;
        r.name = QString::fromLatin1(def.name);
        r.category = def.cat;
        r.lastUpdated = now;

        const auto temp = m_smc.readTemperatureC(def.key);
        if (temp.has_value()) {
            r.temperatureC = *temp;
            r.valid = true;
            r.status = core::SensorStatus::Ok;
        } else {
            r.valid = false;
            r.status = core::SensorStatus::Unavailable;
        }
        outSensors.append(r);
    }
    return true;
}

bool MacOSHardwareBackend::readFans(QVector<core::FanInfo>& outFans, QString* errorOut)
{
    Q_UNUSED(errorOut);
    outFans.clear();
    if (!m_smc.isOpen()) {
        return false;
    }

    for (int i = 0; i < m_fanCount && i < 9; ++i) {
        char acKey[5] = {};
        char mnKey[5] = {};
        char mxKey[5] = {};
        char tgKey[5] = {};
        std::snprintf(acKey, sizeof(acKey), "F%dAc", i);
        std::snprintf(mnKey, sizeof(mnKey), "F%dMn", i);
        std::snprintf(mxKey, sizeof(mxKey), "F%dMx", i);
        std::snprintf(tgKey, sizeof(tgKey), "F%dTg", i);

        core::FanInfo fan;
        fan.index = i;
        fan.id = QStringLiteral("fan%1").arg(i);
        fan.name = QStringLiteral("Fan %1").arg(i);
        fan.minRpm = m_smc.readFanRpm(mnKey).value_or(0);
        fan.maxRpm = m_smc.readFanRpm(mxKey).value_or(0);
        fan.targetRpm = m_smc.readFanRpm(tgKey).value_or(0);
        const auto ac = m_smc.readFanRpm(acKey);
        fan.rpmReadable = ac.has_value();
        fan.currentRpm = ac.value_or(0);
        fan.manualSupported = false;
        fan.mode = core::FanControlMode::ReadOnly;
        outFans.append(fan);
    }
    return true;
}

bool MacOSHardwareBackend::setFanTargetRpm(int fanIndex, int targetRpm, QString* errorOut)
{
    Q_UNUSED(fanIndex);
    Q_UNUSED(targetRpm);
    if (errorOut) {
        *errorOut = QStringLiteral("Manual control is disabled on read-only AppleSMC backend.");
    }
    return false;
}

bool MacOSHardwareBackend::restoreSystemAuto(int fanIndex, QString* errorOut)
{
    Q_UNUSED(fanIndex);
    Q_UNUSED(errorOut);
    return false;
}

} // namespace mbfcc::hardware
