#pragma once

#include <QDateTime>
#include <QString>

namespace mbfcc::core {

enum class SensorCategory {
    Cpu,
    Gpu,
    Memory,
    Storage,
    Battery,
    Ambient,
    Other
};

enum class SensorStatus {
    Ok,
    Unavailable,
    OutOfRange,
    Stale
};

struct SensorReading {
    QString id;          // e.g. "TC0P" or "cpu_pkg"
    QString name;        // Human-readable name, e.g. "CPU Proximity"
    QString hardwareKey; // Raw SMC key or OS path, e.g. "TC0P"
    SensorCategory category = SensorCategory::Other;
    double temperatureC = 0.0;
    bool valid = false;
    SensorStatus status = SensorStatus::Unavailable;
    QDateTime lastUpdated;
};

} // namespace mbfcc::core
