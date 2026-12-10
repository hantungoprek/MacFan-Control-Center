#include "Hardware/Windows/BootCamp/WindowsBootCampBackend.h"

#include <QDateTime>
#include <cstdio>

namespace mbfcc::hardware {

bool WindowsBootCampBackend::initialize(QString* errorOut)
{
    Q_UNUSED(errorOut);
    m_systemInfo = BootCampProbe::probeSystem();
    m_bridgeOpenError.clear();
    if (m_systemInfo.isAppleHardware && m_bridge.open(&m_bridgeOpenError)) {
        m_bridgeInfo = m_bridge.getBridgeInfo(nullptr);
        m_fanCount = m_bridge.readUInt8("FNum").value_or(0);
    }
    m_initialized = true;
    return true;
}

void WindowsBootCampBackend::shutdown()
{
    m_bridge.close();
    m_bridgeInfo.reset();
    m_fanCount = 0;
    m_initialized = false;
}

BackendCapabilities WindowsBootCampBackend::capabilities() const
{
    BackendCapabilities caps;
    caps.backendName = QStringLiteral("WindowsBootCampBackend");
    caps.platformName = QStringLiteral("Windows Boot Camp");
    caps.deviceModel = m_systemInfo.systemProductName.isEmpty()
        ? QStringLiteral("Unknown Windows System")
        : QStringLiteral("%1 (%2)").arg(m_systemInfo.systemProductName, m_systemInfo.systemManufacturer);
    caps.isSimulated = false;
    caps.supportsSensorRead = m_bridge.isOpen();
    caps.supportsFanRpmRead = m_bridge.isOpen() && m_fanCount > 0;
    caps.supportsManualControl = false;
    caps.supportsFanCurve = false;
    caps.supportsRestoreDefault = false;

    if (!m_systemInfo.isAppleHardware) {
        caps.validationStatus = QStringLiteral(
            "Non-Apple hardware detected (%1). Monitoring and fan control are disabled by safety policy.")
            .arg(caps.deviceModel);
    } else if (m_bridge.isOpen()) {
        caps.validationStatus = QStringLiteral(
            "MbfccSmcBridge read-only KMDF driver active (I/O 0x%1). Sensor & RPM monitoring enabled; manual control disabled.")
            .arg(m_bridgeInfo.has_value() ? m_bridgeInfo->smcIoBase : 0x300, 4, 16, QLatin1Char('0'));
    } else if (m_systemInfo.acpiSmcDevicePresent) {
        caps.validationStatus = QStringLiteral(
            "Apple Boot Camp hardware detected with ACPI\\APP0001 (%1, Driver %2). %3")
            .arg(m_systemInfo.acpiSmcDeviceDesc.isEmpty() ? QStringLiteral("Apple SMC device") : m_systemInfo.acpiSmcDeviceDesc,
                 m_systemInfo.acpiSmcDriverVersion.isEmpty() ? QStringLiteral("Unknown") : m_systemInfo.acpiSmcDriverVersion,
                 m_bridgeOpenError.isEmpty() ? QStringLiteral("No validated user-mode SMC bridge is active.") : m_bridgeOpenError);
    } else {
        caps.validationStatus = QStringLiteral(
            "Apple Boot Camp hardware detected, but ACPI\\APP0001 SMC device was not found. Read-Only mode.");
    }
    return caps;
}

bool WindowsBootCampBackend::readSensors(QVector<core::SensorReading>& outSensors, QString* errorOut)
{
    Q_UNUSED(errorOut);
    outSensors.clear();
    if (!m_bridge.isOpen()) {
        return true;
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

        const auto temp = m_bridge.readTemperatureC(def.key);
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

bool WindowsBootCampBackend::readFans(QVector<core::FanInfo>& outFans, QString* errorOut)
{
    Q_UNUSED(errorOut);
    outFans.clear();
    if (!m_bridge.isOpen()) {
        return true;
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
        fan.minRpm = m_bridge.readFanRpm(mnKey).value_or(0);
        fan.maxRpm = m_bridge.readFanRpm(mxKey).value_or(0);
        fan.targetRpm = m_bridge.readFanRpm(tgKey).value_or(0);
        const auto ac = m_bridge.readFanRpm(acKey);
        fan.rpmReadable = ac.has_value();
        fan.currentRpm = ac.value_or(0);
        fan.manualSupported = false;
        fan.mode = core::FanControlMode::ReadOnly;
        outFans.append(fan);
    }
    return true;
}

bool WindowsBootCampBackend::setFanTargetRpm(int fanIndex, int targetRpm, QString* errorOut)
{
    Q_UNUSED(fanIndex);
    Q_UNUSED(targetRpm);
    if (errorOut) {
        *errorOut = QStringLiteral("Manual fan control is disabled on Windows Boot Camp until hardware-validated.");
    }
    return false;
}

bool WindowsBootCampBackend::restoreSystemAuto(int fanIndex, QString* errorOut)
{
    Q_UNUSED(fanIndex);
    Q_UNUSED(errorOut);
    return false;
}

} // namespace mbfcc::hardware
