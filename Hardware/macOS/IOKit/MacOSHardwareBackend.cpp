#include "Hardware/macOS/IOKit/MacOSHardwareBackend.h"

#include <QDateTime>
#include <algorithm>
#include <cstdio>

#ifdef __APPLE__
#include <sys/sysctl.h>
#include <unistd.h>
#endif

namespace mbfcc::hardware {

MacOSHardwareBackend::~MacOSHardwareBackend()
{
    shutdown();
}

QString MacOSHardwareBackend::detectHardwareModel()
{
#ifdef __APPLE__
    size_t len = 0;
    if (sysctlbyname("hw.model", nullptr, &len, nullptr, 0) == 0 && len > 0) {
        QByteArray buf(static_cast<int>(len), '\0');
        if (sysctlbyname("hw.model", buf.data(), &len, nullptr, 0) == 0) {
            return QString::fromLatin1(buf.constData()).trimmed();
        }
    }
#endif
    return QStringLiteral("Intel MacBook (AppleSMC)");
}

bool MacOSHardwareBackend::initialize(QString* errorOut)
{
    m_hardwareModel = detectHardwareModel();
#ifdef __APPLE__
    m_isElevated = (geteuid() == 0);
#else
    m_isElevated = false;
#endif
    m_weModifiedForceMask = false;
    m_fanBounds.clear();

    if (!m_smc.open(errorOut)) {
        m_fanCount = 0;
        m_hasForceKey = false;
        return false;
    }

    m_fanCount = m_smc.readUInt8("FNum").value_or(0);
    m_hasForceKey = m_smc.readUInt16BE("FS! ").has_value();

    m_fanBounds.reserve(m_fanCount);
    for (int i = 0; i < m_fanCount && i < 9; ++i) {
        char mnKey[5] = {};
        char mxKey[5] = {};
        std::snprintf(mnKey, sizeof(mnKey), "F%dMn", i);
        std::snprintf(mxKey, sizeof(mxKey), "F%dMx", i);
        FanBounds bounds;
        bounds.minRpm = m_smc.readFanRpm(mnKey).value_or(0);
        bounds.maxRpm = m_smc.readFanRpm(mxKey).value_or(0);
        m_fanBounds.append(bounds);
    }

    return true;
}

void MacOSHardwareBackend::shutdown()
{
    if (m_smc.isOpen() && m_weModifiedForceMask) {
        restoreSystemAuto(-1, nullptr);
    }
    m_smc.close();
    m_fanBounds.clear();
    m_fanCount = 0;
    m_hasForceKey = false;
    m_weModifiedForceMask = false;
}

BackendCapabilities MacOSHardwareBackend::capabilities() const
{
    const bool manualOk = m_smc.isOpen() && m_fanCount > 0 && m_hasForceKey && m_isElevated;

    BackendCapabilities caps;
    caps.backendName = QStringLiteral("MacOSHardwareBackend (AppleSMC)");
    caps.platformName = QStringLiteral("macOS (Intel)");
    caps.deviceModel = m_hardwareModel.isEmpty()
        ? QStringLiteral("Intel MacBook (AppleSMC)")
        : m_hardwareModel;
    caps.isSimulated = false;
    caps.supportsSensorRead = m_smc.isOpen();
    caps.supportsFanRpmRead = m_smc.isOpen() && m_fanCount > 0;
    caps.supportsManualControl = manualOk;
    caps.supportsFanCurve = manualOk;
    caps.supportsRestoreDefault = manualOk;

    if (!m_smc.isOpen()) {
        caps.validationStatus = QStringLiteral("AppleSMC service could not be opened.");
    } else if (!m_hasForceKey) {
        caps.validationStatus = QStringLiteral(
            "AppleSMC active (Read-Only: 'FS! ' force-control key not present on %1).")
            .arg(caps.deviceModel);
    } else if (manualOk) {
        caps.validationStatus = QStringLiteral(
            "AppleSMC active on %1 (Fans=%2, Control=Manual/Auto enabled as root).")
            .arg(caps.deviceModel)
            .arg(m_fanCount);
    } else {
        caps.validationStatus = QStringLiteral(
            "AppleSMC active on %1 (Fans=%2, Read-Only: run with root/sudo privileges for fan control).")
            .arg(caps.deviceModel)
            .arg(m_fanCount);
    }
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
        {"TC0F", "CPU Core PECI (F)", core::SensorCategory::Cpu},
        {"TC1C", "CPU Core 1", core::SensorCategory::Cpu},
        {"TC2C", "CPU Core 2", core::SensorCategory::Cpu},
        {"TC3C", "CPU Core 3", core::SensorCategory::Cpu},
        {"TC4C", "CPU Core 4", core::SensorCategory::Cpu},
        {"TG0P", "GPU Proximity", core::SensorCategory::Gpu},
        {"TG0D", "GPU Die", core::SensorCategory::Gpu},
        {"Tm0P", "Memory Proximity", core::SensorCategory::Memory},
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

    const uint16_t forceMask = m_hasForceKey ? m_smc.readUInt16BE("FS! ").value_or(0) : 0;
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
        if (m_fanCount == 2) {
            fan.name = (i == 0) ? QStringLiteral("Left Fan") : QStringLiteral("Right Fan");
        } else {
            fan.name = QStringLiteral("Fan %1").arg(i);
        }
        fan.minRpm = m_smc.readFanRpm(mnKey).value_or(0);
        fan.maxRpm = m_smc.readFanRpm(mxKey).value_or(0);
        fan.targetRpm = m_smc.readFanRpm(tgKey).value_or(0);
        const auto ac = m_smc.readFanRpm(acKey);
        fan.rpmReadable = ac.has_value();
        fan.currentRpm = ac.value_or(0);
        fan.manualSupported = manualCap;

        if ((forceMask & (1u << i)) != 0) {
            fan.mode = core::FanControlMode::ManualRpm;
        } else if (manualCap) {
            fan.mode = core::FanControlMode::SystemAuto;
        } else {
            fan.mode = core::FanControlMode::ReadOnly;
        }
        outFans.append(fan);
    }
    return true;
}

bool MacOSHardwareBackend::setFanTargetRpm(int fanIndex, int targetRpm, QString* errorOut)
{
    if (!capabilities().supportsManualControl) {
        if (errorOut) {
            *errorOut = QStringLiteral("Manual fan control requires AppleSMC 'FS! ' support and root privileges (sudo).");
        }
        return false;
    }

    if (fanIndex < 0 || fanIndex >= m_fanCount || fanIndex >= m_fanBounds.size()) {
        if (errorOut) {
            *errorOut = QStringLiteral("Invalid fan index: %1").arg(fanIndex);
        }
        return false;
    }

    const FanBounds bounds = m_fanBounds.at(fanIndex);
    if (bounds.minRpm <= 0 || bounds.maxRpm <= bounds.minRpm) {
        if (errorOut) {
            *errorOut = QStringLiteral("Invalid RPM bounds for fan %1 (min=%2, max=%3).")
                            .arg(fanIndex)
                            .arg(bounds.minRpm)
                            .arg(bounds.maxRpm);
        }
        return false;
    }

    const int clampedRpm = std::clamp(targetRpm, bounds.minRpm, bounds.maxRpm);

    const auto currentMaskOpt = m_smc.readUInt16BE("FS! ", errorOut);
    if (!currentMaskOpt.has_value()) {
        return false;
    }

    const uint16_t bit = static_cast<uint16_t>(1u << fanIndex);
    const uint16_t desiredMask = static_cast<uint16_t>(*currentMaskOpt | bit);
    if (desiredMask != *currentMaskOpt) {
        if (!m_smc.writeUInt16BE("FS! ", desiredMask, errorOut)) {
            return false;
        }
        m_weModifiedForceMask = true;
    }

    char tgKey[5] = {};
    std::snprintf(tgKey, sizeof(tgKey), "F%dTg", fanIndex);
    if (!m_smc.writeFanRpm(tgKey, clampedRpm, errorOut)) {
        return false;
    }

    return true;
}

bool MacOSHardwareBackend::restoreSystemAuto(int fanIndex, QString* errorOut)
{
    if (!m_smc.isOpen() || !m_hasForceKey || !m_isElevated) {
        if (errorOut) {
            *errorOut = QStringLiteral("Restoring automatic fan control requires AppleSMC access and root privileges (sudo).");
        }
        return false;
    }

    if (fanIndex < 0) {
        if (!m_smc.writeUInt16BE("FS! ", 0x0000, errorOut)) {
            return false;
        }
        m_weModifiedForceMask = false;
        return true;
    }

    if (fanIndex >= m_fanCount) {
        if (errorOut) {
            *errorOut = QStringLiteral("Invalid fan index: %1").arg(fanIndex);
        }
        return false;
    }

    const auto currentMaskOpt = m_smc.readUInt16BE("FS! ", errorOut);
    if (!currentMaskOpt.has_value()) {
        return false;
    }

    const uint16_t desiredMask = static_cast<uint16_t>(*currentMaskOpt & ~(1u << fanIndex));
    if (!m_smc.writeUInt16BE("FS! ", desiredMask, errorOut)) {
        return false;
    }
    if (desiredMask == 0x0000) {
        m_weModifiedForceMask = false;
    }
    return true;
}

} // namespace mbfcc::hardware
