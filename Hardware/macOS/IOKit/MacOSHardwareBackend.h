#pragma once

#include "Hardware/Common/IHardwareBackend.h"
#include "Hardware/macOS/AppleSMC/AppleSMCClient.h"

namespace mbfcc::hardware {

/**
 * @brief macOS AppleSMC read-only backend (Milestone 1 & 4).
 * Manual control remains disabled until hardware-validated on target MacBooks.
 */
class MacOSHardwareBackend : public IHardwareBackend {
public:
    bool initialize(QString* errorOut = nullptr) override;
    void shutdown() override;

    BackendCapabilities capabilities() const override;
    bool readSensors(QVector<core::SensorReading>& outSensors, QString* errorOut = nullptr) override;
    bool readFans(QVector<core::FanInfo>& outFans, QString* errorOut = nullptr) override;
    bool setFanTargetRpm(int fanIndex, int targetRpm, QString* errorOut = nullptr) override;
    bool restoreSystemAuto(int fanIndex = -1, QString* errorOut = nullptr) override;

private:
    AppleSMCClient m_smc;
    int m_fanCount = 0;
};

} // namespace mbfcc::hardware
