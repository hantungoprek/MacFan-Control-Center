#include "Core/Safety/SafetyController.h"

#include <QtGlobal>
#include <cmath>

namespace mbfcc::core {

SafetyController::SafetyController(const SafetyConfig& config)
    : m_config(config)
{
}

SensorReading SafetyController::validateSensor(const SensorReading& reading, const QDateTime& now) const
{
    SensorReading out = reading;

    if (!reading.valid) {
        out.valid = false;
        if (out.status == SensorStatus::Ok) {
            out.status = SensorStatus::Unavailable;
        }
        return out;
    }

    if (!std::isfinite(reading.temperatureC) ||
        reading.temperatureC < m_config.minValidTempC ||
        reading.temperatureC > m_config.maxValidTempC) {
        out.valid = false;
        out.status = SensorStatus::OutOfRange;
        return out;
    }

    if (reading.lastUpdated.isValid()) {
        const qint64 ageMs = reading.lastUpdated.msecsTo(now);
        if (ageMs > m_config.maxSensorStaleMs) {
            out.valid = false;
            out.status = SensorStatus::Stale;
            return out;
        }
    }

    out.valid = true;
    out.status = SensorStatus::Ok;
    return out;
}

bool SafetyController::evaluateCriticalOverride(double maxValidTempC)
{
    if (!std::isfinite(maxValidTempC) || maxValidTempC <= 0.0) {
        return m_criticalOverrideActive;
    }

    if (!m_criticalOverrideActive && maxValidTempC >= m_config.criticalOverrideTempC) {
        m_criticalOverrideActive = true;
    } else if (m_criticalOverrideActive && maxValidTempC <= m_config.criticalClearTempC) {
        m_criticalOverrideActive = false;
    }

    return m_criticalOverrideActive;
}

SafetyDecision SafetyController::computeSafeTarget(
    const FanInfo& fan,
    int desiredRpm,
    int currentAppliedRpm,
    int maxRampStepRpm,
    bool backendSupportsManual) const
{
    SafetyDecision decision;
    decision.criticalOverrideActive = m_criticalOverrideActive;

    if (!backendSupportsManual || !fan.manualSupported || m_watchdogTripped) {
        decision.writeAllowed = false;
        decision.safeTargetRpm = fan.currentRpm;
        decision.reason = m_watchdogTripped
            ? QStringLiteral("Watchdog tripped: writes blocked until recovery.")
            : QStringLiteral("Backend or fan does not support validated manual control.");
        return decision;
    }

    if (fan.minRpm <= 0 || fan.maxRpm <= fan.minRpm) {
        decision.writeAllowed = false;
        decision.safeTargetRpm = fan.currentRpm;
        decision.reason = QStringLiteral("Invalid fan RPM bounds reported by hardware.");
        return decision;
    }

    decision.writeAllowed = true;

    if (m_criticalOverrideActive) {
        decision.safeTargetRpm = fan.maxRpm;
        decision.reason = QStringLiteral("Critical thermal override active: forcing maximum RPM.");
        return decision;
    }

    int clampedRpm = qBound(fan.minRpm, desiredRpm, fan.maxRpm);
    if (clampedRpm != desiredRpm) {
        decision.clamped = true;
    }

    const int baselineRpm = (currentAppliedRpm > 0) ? currentAppliedRpm : fan.currentRpm;
    const int stepLimit = (maxRampStepRpm > 0) ? maxRampStepRpm : m_config.defaultRampStepRpm;

    if (baselineRpm > 0 && stepLimit > 0) {
        const int delta = clampedRpm - baselineRpm;
        if (qAbs(delta) > stepLimit) {
            clampedRpm = baselineRpm + (delta > 0 ? stepLimit : -stepLimit);
            clampedRpm = qBound(fan.minRpm, clampedRpm, fan.maxRpm);
            decision.rampLimited = true;
        }
    }

    decision.safeTargetRpm = clampedRpm;
    return decision;
}

bool SafetyController::recordBackendResult(bool success)
{
    if (success) {
        m_consecutiveFailures = 0;
        return false;
    }

    ++m_consecutiveFailures;
    if (m_consecutiveFailures >= m_config.maxConsecutiveBackendFailures) {
        m_watchdogTripped = true;
    }
    return m_watchdogTripped;
}

void SafetyController::resetWatchdog()
{
    m_consecutiveFailures = 0;
    m_watchdogTripped = false;
}

} // namespace mbfcc::core
