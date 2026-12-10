#pragma once

#include <QString>

namespace mbfcc::core {

enum class FanControlMode {
    SystemAuto,
    ManualRpm,
    AutoCurve,
    CriticalOverride,
    ReadOnly
};

struct FanInfo {
    int index = 0;
    QString id;        // e.g. "fan0"
    QString name;      // e.g. "Left Fan"
    int currentRpm = 0;
    int targetRpm = 0;
    int minRpm = 0;
    int maxRpm = 0;
    bool rpmReadable = false;
    bool manualSupported = false;
    FanControlMode mode = FanControlMode::ReadOnly;
};

inline QString fanControlModeToString(FanControlMode mode)
{
    switch (mode) {
    case FanControlMode::SystemAuto:
        return QStringLiteral("System Auto");
    case FanControlMode::ManualRpm:
        return QStringLiteral("Manual RPM");
    case FanControlMode::AutoCurve:
        return QStringLiteral("Auto Fan Curve");
    case FanControlMode::CriticalOverride:
        return QStringLiteral("Critical Override");
    case FanControlMode::ReadOnly:
        return QStringLiteral("Read-Only");
    }
    return QStringLiteral("Unknown");
}

} // namespace mbfcc::core
