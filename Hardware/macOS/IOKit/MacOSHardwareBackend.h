#pragma once

#include "Hardware/Common/IHardwareBackend.h"
#include "Hardware/macOS/AppleSMC/AppleSMCClient.h"

#include <QVector>

namespace mbfcc::hardware {

/**
 * @brief macOS AppleSMC backend for Intel MacBooks.
 * Supports sensor/fan monitoring as any user, and safe manual/curve fan control
 * via allowlisted SMC keys (FS! , F<n>Tg) when run with root privileges.
 */
class MacOSHardwareBackend : public IHardwareBackend {
public:
    ~MacOSHardwareBackend() override;

    bool initialize(QString* errorOut = nullptr) override;
    void shutdown() override;

    BackendCapabilities capabilities() const override;
    bool readSensors(QVector<core::SensorReading>& outSensors, QString* errorOut = nullptr) override;
    bool readFans(QVector<core::FanInfo>& outFans, QString* errorOut = nullptr) override;
    bool setFanTargetRpm(int fanIndex, int targetRpm, QString* errorOut = nullptr) override;
    bool restoreSystemAuto(int fanIndex = -1, QString* errorOut = nullptr) override;

private:
    struct FanBounds {
        int minRpm = 0;
        int maxRpm = 0;
    };

    static QString detectHardwareModel();

    AppleSMCClient m_smc;
    QString m_hardwareModel;
    QVector<FanBounds> m_fanBounds;
    int m_fanCount = 0;
    bool m_isElevated = false;
    bool m_hasForceKey = false;
    bool m_weModifiedForceMask = false;
};

} // namespace mbfcc::hardware
