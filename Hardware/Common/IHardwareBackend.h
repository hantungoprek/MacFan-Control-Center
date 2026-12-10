#pragma once

#include "Core/FanEngine/FanTypes.h"
#include "Core/Sensors/SensorTypes.h"
#include "Hardware/Common/BackendCapabilities.h"

#include <QString>
#include <QVector>

namespace mbfcc::hardware {

/**
 * @brief Abstract hardware backend interface separating OS-specific SMC/BootCamp
 * access from Core logic and Qt UI.
 */
class IHardwareBackend {
public:
    virtual ~IHardwareBackend() = default;

    virtual bool initialize(QString* errorOut = nullptr) = 0;
    virtual void shutdown() = 0;

    virtual BackendCapabilities capabilities() const = 0;
    virtual bool readSensors(QVector<core::SensorReading>& outSensors, QString* errorOut = nullptr) = 0;
    virtual bool readFans(QVector<core::FanInfo>& outFans, QString* errorOut = nullptr) = 0;

    /**
     * @brief Commands a target RPM for a fan. Must return false if manual control
     * is not validated/supported on this backend.
     */
    virtual bool setFanTargetRpm(int fanIndex, int targetRpm, QString* errorOut = nullptr) = 0;

    /**
     * @brief Restores a fan (or all fans if fanIndex < 0) to system automatic control.
     */
    virtual bool restoreSystemAuto(int fanIndex = -1, QString* errorOut = nullptr) = 0;
};

} // namespace mbfcc::hardware
