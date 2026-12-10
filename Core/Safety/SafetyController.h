#pragma once

#include "Core/FanEngine/FanTypes.h"
#include "Core/Sensors/SensorTypes.h"

#include <QDateTime>
#include <QString>

namespace mbfcc::core {

struct SafetyConfig {
    double minValidTempC = -20.0;
    double maxValidTempC = 130.0;
    double criticalOverrideTempC = 95.0;
    double criticalClearTempC = 88.0;
    int maxSensorStaleMs = 5000;
    int defaultRampStepRpm = 250;
    int maxConsecutiveBackendFailures = 3;
};

struct SafetyDecision {
    int safeTargetRpm = 0;
    bool criticalOverrideActive = false;
    bool clamped = false;
    bool rampLimited = false;
    bool writeAllowed = false;
    QString reason;
};

/**
 * @brief Enforces hardware safety invariants: sensor validation, RPM bounds,
 * ramp limiting, critical thermal override, and watchdog failure recovery.
 */
class SafetyController {
public:
    explicit SafetyController(const SafetyConfig& config = SafetyConfig{});

    const SafetyConfig& config() const { return m_config; }
    void setConfig(const SafetyConfig& config) { m_config = config; }

    /**
     * @brief Validates a sensor reading against physical bounds and staleness.
     */
    SensorReading validateSensor(const SensorReading& reading, const QDateTime& now = QDateTime::currentDateTime()) const;

    /**
     * @brief Evaluates critical override state from max valid temperature.
     */
    bool evaluateCriticalOverride(double maxValidTempC);
    bool isCriticalOverrideActive() const { return m_criticalOverrideActive; }

    /**
     * @brief Clamps and ramp-limits a desired RPM target for a specific fan.
     */
    SafetyDecision computeSafeTarget(
        const FanInfo& fan,
        int desiredRpm,
        int currentAppliedRpm,
        int maxRampStepRpm,
        bool backendSupportsManual) const;

    /**
     * @brief Tracks consecutive backend communication failures for watchdog recovery.
     * @return true if watchdog threshold has been breached and safe restore is required.
     */
    bool recordBackendResult(bool success);
    int consecutiveFailures() const { return m_consecutiveFailures; }
    bool isWatchdogTripped() const { return m_watchdogTripped; }
    void resetWatchdog();

private:
    SafetyConfig m_config;
    bool m_criticalOverrideActive = false;
    int m_consecutiveFailures = 0;
    bool m_watchdogTripped = false;
};

} // namespace mbfcc::core
