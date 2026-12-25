#include "Hardware/Windows/BootCamp/WindowsBootCampBackend.h"

#include <QDateTime>
#include <cstdio>

namespace mbfcc::hardware {

bool WindowsBootCampBackend::initialize(QString* errorOut)
{
    Q_UNUSED(errorOut);
    m_systemInfo = BootCampProbe::probeSystem();
    m_bridgeOpenError.clear();
    m_fanCountError.clear();
    m_diagProbeSummary.clear();
    if (m_systemInfo.isAppleHardware && m_bridge.open(&m_bridgeOpenError)) {
        m_bridgeInfo = m_bridge.getBridgeInfo(nullptr);
        m_diagProbeSummary = m_bridge.runDiagProbe();
        m_fanCount = m_bridge.readUInt8("FNum", &m_fanCountError).value_or(0);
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
    const bool isValidatedModel = (m_systemInfo.systemProductName == QStringLiteral("MacBookPro14,3"));
    const bool hasWriteDriver = m_bridge.isOpen() && m_bridge.hasWriteAccess() &&
                                m_bridgeInfo.has_value() && m_bridgeInfo->protocolVersion >= 12;
    const bool manualOk = isValidatedModel && hasWriteDriver && m_fanCount > 0;

    caps.isSimulated = false;
    caps.supportsSensorRead = m_bridge.isOpen();
    caps.supportsFanRpmRead = m_bridge.isOpen() && m_fanCount > 0;
    caps.supportsManualControl = manualOk;
    caps.supportsFanCurve = manualOk;
    caps.supportsRestoreDefault = manualOk;

    if (!m_systemInfo.isAppleHardware) {
        caps.validationStatus = QStringLiteral(
            "Non-Apple hardware detected (%1). Monitoring and fan control are disabled by safety policy.")
            .arg(caps.deviceModel);
    } else if (m_bridge.isOpen()) {
        caps.validationStatus = QStringLiteral(
            "MbfccSmcBridge active (Proto v%1, I/O 0x%2, Fans=%3, Control=%4%5).")
            .arg(m_bridgeInfo.has_value() ? m_bridgeInfo->protocolVersion : 0)
            .arg(m_bridgeInfo.has_value() ? m_bridgeInfo->smcIoBase : 0x300, 4, 16, QLatin1Char('0'))
            .arg(m_fanCount)
            .arg(manualOk ? QStringLiteral("Manual/Auto enabled (Admin)") : QStringLiteral("Read-Only (run as Admin for control)"))
            .arg(m_fanCountError.isEmpty() ? QString() : QStringLiteral(" [%1]").arg(m_fanCountError));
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
        {"TC0F", "CPU Core PECI (F)", core::SensorCategory::Cpu},
        {"TC1C", "CPU Core 1", core::SensorCategory::Cpu},
        {"TC2C", "CPU Core 2", core::SensorCategory::Cpu},
        {"TC3C", "CPU Core 3", core::SensorCategory::Cpu},
        {"TC4C", "CPU Core 4", core::SensorCategory::Cpu},
        {"TG0P", "GPU Proximity", core::SensorCategory::Gpu},
        {"TG0D", "GPU Die", core::SensorCategory::Gpu},
        {"TB0T", "Battery TS_MAX", core::SensorCategory::Battery},
        {"Ts0P", "Palm Rest", core::SensorCategory::Ambient},
        {"TPCD", "PCH Die", core::SensorCategory::Other},
    };

    const QDateTime now = QDateTime::currentDateTime();
    for (const auto& def : kKeys) {
        core::SensorReading r;
        r.id = QString::fromLatin1(def.key);
        r.hardwareKey = r.id;
        r.name = QString::fromLatin1(def.name);
        r.category = def.cat;
        r.lastUpdated = now;

        QString keyErr;
        const auto temp = m_bridge.readTemperatureC(def.key, &keyErr);
        if (temp.has_value()) {
            r.temperatureC = *temp;
            r.valid = true;
            r.status = core::SensorStatus::Ok;
        } else {
            r.valid = false;
            r.status = core::SensorStatus::Unavailable;
            if (errorOut && errorOut->isEmpty() && !keyErr.isEmpty()) {
                *errorOut = keyErr;
            }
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

    const uint16_t forceMask = m_bridge.readUInt16BE("FS! ", nullptr).value_or(0);
    const bool manualCap = capabilities().supportsManualControl;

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
        fan.name = (i == 0) ? QStringLiteral("Left Fan") : (i == 1 ? QStringLiteral("Right Fan") : QStringLiteral("Fan %1").arg(i));
        fan.minRpm = m_bridge.readFanRpm(mnKey).value_or(0);
        fan.maxRpm = m_bridge.readFanRpm(mxKey).value_or(0);
        fan.targetRpm = m_bridge.readFanRpm(tgKey).value_or(0);
        const auto ac = m_bridge.readFanRpm(acKey);
        fan.rpmReadable = ac.has_value();
        fan.currentRpm = ac.value_or(0);
        fan.manualSupported = manualCap && (i <= 1);
        fan.mode = ((forceMask & (1u << i)) != 0) ? core::FanControlMode::ManualRpm : (manualCap ? core::FanControlMode::SystemAuto : core::FanControlMode::ReadOnly);
        outFans.append(fan);
    }
    return true;
}

bool WindowsBootCampBackend::setFanTargetRpm(int fanIndex, int targetRpm, QString* errorOut)
{
    if (!capabilities().supportsManualControl) {
        if (errorOut) {
            *errorOut = QStringLiteral("Manual fan control requires MacBookPro14,3, MbfccSmcBridge Proto v12+, and Administrator privileges.");
        }
        return false;
    }
    return m_bridge.setFanTargetRpm(fanIndex, targetRpm, errorOut);
}

bool WindowsBootCampBackend::restoreSystemAuto(int fanIndex, QString* errorOut)
{
    if (!capabilities().supportsRestoreDefault) {
        if (errorOut) {
            *errorOut = QStringLiteral("Restore auto requires MbfccSmcBridge Proto v12+ and Administrator privileges.");
        }
        return false;
    }
    return m_bridge.restoreSystemAuto(fanIndex, errorOut);
}

} // namespace mbfcc::hardware
