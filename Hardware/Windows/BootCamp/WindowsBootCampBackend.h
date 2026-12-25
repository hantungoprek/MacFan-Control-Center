#pragma once

#include "Hardware/Common/IHardwareBackend.h"
#include "Hardware/Windows/BootCamp/BootCampProbe.h"
#include "Hardware/Windows/BootCamp/WindowsSmcBridgeClient.h"

namespace mbfcc::hardware {

/**
 * @brief Windows Boot Camp read-only backend.
 * Detects Apple hardware and Boot Camp driver presence, and reads sensors/fans
 * if the read-only MbfccSmcBridge KMDF driver is loaded.
 */
class WindowsBootCampBackend : public IHardwareBackend {
public:
    bool initialize(QString* errorOut = nullptr) override;
    void shutdown() override;

    BackendCapabilities capabilities() const override;
    bool readSensors(QVector<core::SensorReading>& outSensors, QString* errorOut = nullptr) override;
    bool readFans(QVector<core::FanInfo>& outFans, QString* errorOut = nullptr) override;
    bool setFanTargetRpm(int fanIndex, int targetRpm, QString* errorOut = nullptr) override;
    bool restoreSystemAuto(int fanIndex = -1, QString* errorOut = nullptr) override;

    const BootCampSystemInfo& systemInfo() const { return m_systemInfo; }

private:
    bool m_initialized = false;
    BootCampSystemInfo m_systemInfo;
    WindowsSmcBridgeClient m_bridge;
    QString m_bridgeOpenError;
    QString m_fanCountError;
    QString m_diagProbeSummary;
    std::optional<BridgeInfo> m_bridgeInfo;
    int m_fanCount = 0;
};

} // namespace mbfcc::hardware
