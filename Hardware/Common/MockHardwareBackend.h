#pragma once

#include "Hardware/Common/IHardwareBackend.h"

#include <QVector>

namespace mbfcc::hardware {

/**
 * @brief Simulated MacBook Pro 15-inch 2017 (MacBookPro14,3) hardware backend.
 * Used for Milestone 3 Core & UI development and automated testing without touching real hardware.
 */
class MockHardwareBackend : public IHardwareBackend {
public:
    MockHardwareBackend();

    bool initialize(QString* errorOut = nullptr) override;
    void shutdown() override;

    BackendCapabilities capabilities() const override;
    bool readSensors(QVector<core::SensorReading>& outSensors, QString* errorOut = nullptr) override;
    bool readFans(QVector<core::FanInfo>& outFans, QString* errorOut = nullptr) override;
    bool setFanTargetRpm(int fanIndex, int targetRpm, QString* errorOut = nullptr) override;
    bool restoreSystemAuto(int fanIndex = -1, QString* errorOut = nullptr) override;

    // Test & simulation helpers
    void setSimulatedTemperature(const QString& sensorId, double tempC);
    void setSimulateReadFailure(bool fail) { m_simulateReadFailure = fail; }
    void setManualControlSupported(bool supported) { m_manualControlSupported = supported; }
    int lastCommandedTargetRpm(int fanIndex) const;

private:
    bool m_initialized = false;
    bool m_simulateReadFailure = false;
    bool m_manualControlSupported = true;
    int m_tickCounter = 0;

    QVector<core::SensorReading> m_sensors;
    QVector<core::FanInfo> m_fans;
    QVector<bool> m_fanManualOverride;
};

} // namespace mbfcc::hardware
