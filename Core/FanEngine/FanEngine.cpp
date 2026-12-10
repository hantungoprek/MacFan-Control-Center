#include "Core/FanEngine/FanEngine.h"

#include <QDateTime>

namespace mbfcc::core {

FanEngine::FanEngine(
    std::unique_ptr<hardware::IHardwareBackend> backend,
    DiagnosticLogger* logger,
    ProfileManager* profileManager,
    QObject* parent)
    : QObject(parent)
    , m_backend(std::move(backend))
    , m_logger(logger)
    , m_profileManager(profileManager)
{
    connect(&m_pollTimer, &QTimer::timeout, this, &FanEngine::tick);
}

FanEngine::~FanEngine()
{
    stop();
}

bool FanEngine::start(int pollIntervalMs)
{
    if (!m_backend) {
        setWarning(QStringLiteral("No hardware backend configured."));
        return false;
    }

    QString err;
    m_initialized = m_backend->initialize(&err);
    const auto caps = m_backend->capabilities();

    if (!m_initialized) {
        setWarning(err.isEmpty() ? QStringLiteral("Backend initialization failed.") : err);
        if (m_logger) {
            m_logger->error(QStringLiteral("FanEngine"), m_lastWarning);
        }
        return false;
    }

    m_activeMode = caps.supportsManualControl ? FanControlMode::SystemAuto : FanControlMode::ReadOnly;
    if (m_logger) {
        m_logger->info(
            QStringLiteral("FanEngine"),
            QStringLiteral("Started with backend %1 (%2). Manual control: %3")
                .arg(caps.backendName, caps.platformName, caps.supportsManualControl ? QStringLiteral("enabled") : QStringLiteral("disabled")));
    }

    tick();
    m_pollTimer.start(qMax(500, pollIntervalMs));
    return true;
}

void FanEngine::stop()
{
    if (m_pollTimer.isActive()) {
        m_pollTimer.stop();
    }
    if (m_backend && m_initialized) {
        const auto caps = m_backend->capabilities();
        if (caps.supportsManualControl && caps.supportsRestoreDefault &&
            (m_activeMode == FanControlMode::ManualRpm || m_activeMode == FanControlMode::AutoCurve || m_activeMode == FanControlMode::CriticalOverride)) {
            QString err;
            m_backend->restoreSystemAuto(-1, &err);
        }
        m_backend->shutdown();
        m_initialized = false;
    }
}

bool FanEngine::isRunning() const
{
    return m_pollTimer.isActive();
}

hardware::BackendCapabilities FanEngine::capabilities() const
{
    return m_backend ? m_backend->capabilities() : hardware::BackendCapabilities{};
}

void FanEngine::tick()
{
    if (!m_backend || !m_initialized) {
        return;
    }

    const auto caps = m_backend->capabilities();
    const QDateTime now = QDateTime::currentDateTime();

    QVector<SensorReading> rawSensors;
    QString sensorErr;
    const bool sensorOk = m_backend->readSensors(rawSensors, &sensorErr);

    QVector<SensorReading> validatedSensors;
    validatedSensors.reserve(rawSensors.size());
    for (const auto& s : rawSensors) {
        validatedSensors.append(m_safety.validateSensor(s, now));
    }
    m_sensorModel.updateReadings(validatedSensors);

    QVector<FanInfo> fans;
    QString fanErr;
    const bool fanOk = m_backend->readFans(fans, &fanErr);

    const bool commOk = (!caps.supportsSensorRead || sensorOk) && (!caps.supportsFanRpmRead || fanOk);
    if (m_safety.recordBackendResult(commOk)) {
        setWarning(QStringLiteral("Watchdog tripped after repeated backend read failures. Restoring safe state."));
        if (m_logger) {
            m_logger->critical(QStringLiteral("Safety"), m_lastWarning);
        }
        if (caps.supportsRestoreDefault) {
            m_backend->restoreSystemAuto(-1, nullptr);
        }
        m_activeMode = caps.supportsManualControl ? FanControlMode::SystemAuto : FanControlMode::ReadOnly;
    } else if (!commOk) {
        setWarning(!sensorErr.isEmpty() ? sensorErr : fanErr);
    }

    const bool prevCritical = m_safety.isCriticalOverrideActive();
    const double maxTemp = m_sensorModel.maxValidTemperatureC();
    const bool nowCritical = m_safety.evaluateCriticalOverride(maxTemp);

    if (nowCritical != prevCritical) {
        emit criticalOverrideChanged(nowCritical);
        if (m_logger) {
            if (nowCritical) {
                m_logger->critical(QStringLiteral("Safety"),
                    QStringLiteral("Critical temperature override activated (%1°C).").arg(maxTemp, 0, 'f', 1));
            } else {
                m_logger->info(QStringLiteral("Safety"), QStringLiteral("Critical temperature override cleared."));
            }
        }
    }

    for (auto& fan : fans) {
        if (nowCritical) {
            fan.mode = FanControlMode::CriticalOverride;
        } else if (!caps.supportsManualControl || !fan.manualSupported) {
            fan.mode = FanControlMode::ReadOnly;
        } else {
            fan.mode = m_activeMode;
        }
    }
    m_fanModel.updateFans(fans);

    if (commOk && !m_safety.isWatchdogTripped()) {
        applyControlCycle();
    }

    emit stateUpdated();
}

void FanEngine::applyControlCycle()
{
    const auto caps = capabilities();
    if (!caps.supportsManualControl) {
        return;
    }

    const bool critical = m_safety.isCriticalOverrideActive();
    if (!critical && m_activeMode != FanControlMode::ManualRpm && m_activeMode != FanControlMode::AutoCurve) {
        return;
    }

    for (const auto& fan : m_fanModel.fans()) {
        int desiredRpm = fan.currentRpm;
        int rampStep = m_safety.config().defaultRampStepRpm;

        if (critical) {
            desiredRpm = fan.maxRpm;
        } else if (m_activeMode == FanControlMode::ManualRpm) {
            if (!m_manualTargetsByFan.contains(fan.id)) {
                continue;
            }
            desiredRpm = m_manualTargetsByFan.value(fan.id);
        } else if (m_activeMode == FanControlMode::AutoCurve) {
            if (!m_activeCurvesByFan.contains(fan.id)) {
                continue;
            }
            const auto& curve = m_activeCurvesByFan.value(fan.id);
            const auto sensorOpt = m_sensorModel.findById(curve.sensorId);
            if (!sensorOpt.has_value() || !sensorOpt->valid) {
                setWarning(QStringLiteral("Curve sensor %1 unavailable; holding safe state.").arg(curve.sensorId));
                continue;
            }
            desiredRpm = m_curveEngine.evaluate(curve, sensorOpt->temperatureC);
            rampStep = curve.maxRampStepRpm;
        }

        const int currentApplied = m_lastAppliedRpmByFan.value(fan.id, fan.currentRpm);
        const SafetyDecision decision = m_safety.computeSafeTarget(
            fan, desiredRpm, currentApplied, rampStep, caps.supportsManualControl);

        if (!decision.writeAllowed) {
            if (!decision.reason.isEmpty()) {
                setWarning(decision.reason);
            }
            continue;
        }

        QString writeErr;
        if (m_backend->setFanTargetRpm(fan.index, decision.safeTargetRpm, &writeErr)) {
            m_lastAppliedRpmByFan.insert(fan.id, decision.safeTargetRpm);
        } else {
            setWarning(writeErr.isEmpty() ? QStringLiteral("Failed to write target RPM.") : writeErr);
            if (m_logger) {
                m_logger->error(QStringLiteral("FanEngine"), m_lastWarning);
            }
        }
    }
}

bool FanEngine::setManualFanRpm(const QString& fanId, int targetRpm, QString* errorOut)
{
    const auto caps = capabilities();
    if (!caps.supportsManualControl) {
        const QString msg = QStringLiteral("Manual control is disabled: backend is not validated for writes.");
        if (errorOut) *errorOut = msg;
        setWarning(msg);
        return false;
    }

    const auto fanOpt = m_fanModel.findById(fanId);
    if (!fanOpt.has_value()) {
        const QString msg = QStringLiteral("Fan not found: %1").arg(fanId);
        if (errorOut) *errorOut = msg;
        return false;
    }
    if (!fanOpt->manualSupported) {
        const QString msg = QStringLiteral("Fan %1 does not support manual control.").arg(fanOpt->name);
        if (errorOut) *errorOut = msg;
        return false;
    }
    if (targetRpm < fanOpt->minRpm || targetRpm > fanOpt->maxRpm) {
        const QString msg = QStringLiteral("Target RPM %1 outside validated bounds [%2, %3].")
                                .arg(targetRpm)
                                .arg(fanOpt->minRpm)
                                .arg(fanOpt->maxRpm);
        if (errorOut) *errorOut = msg;
        return false;
    }

    m_safety.resetWatchdog();
    m_activeMode = FanControlMode::ManualRpm;
    m_manualTargetsByFan.insert(fanId, targetRpm);

    if (m_logger) {
        m_logger->info(QStringLiteral("FanControl"),
            QStringLiteral("Manual target set for %1: %2 RPM").arg(fanOpt->name).arg(targetRpm));
    }

    applyControlCycle();
    emit stateUpdated();
    return true;
}

bool FanEngine::setAutoCurve(const FanCurveConfig& curve, QString* errorOut)
{
    const auto caps = capabilities();
    if (!caps.supportsManualControl || !caps.supportsFanCurve) {
        const QString msg = QStringLiteral("Fan curve is disabled: backend does not support validated control.");
        if (errorOut) *errorOut = msg;
        setWarning(msg);
        return false;
    }

    const auto fanOpt = m_fanModel.findById(curve.fanId);
    if (!fanOpt.has_value()) {
        const QString msg = QStringLiteral("Fan not found: %1").arg(curve.fanId);
        if (errorOut) *errorOut = msg;
        return false;
    }

    const auto sensorOpt = m_sensorModel.findById(curve.sensorId);
    if (!sensorOpt.has_value() || !sensorOpt->valid) {
        const QString msg = QStringLiteral("Selected sensor %1 is unavailable or invalid.").arg(curve.sensorId);
        if (errorOut) *errorOut = msg;
        return false;
    }

    if (!FanCurveEngine::validateCurve(curve, fanOpt->minRpm, fanOpt->maxRpm, errorOut)) {
        return false;
    }

    m_safety.resetWatchdog();
    m_curveEngine.resetHysteresis(curve.fanId);
    m_activeMode = FanControlMode::AutoCurve;
    m_activeCurvesByFan.insert(curve.fanId, curve);

    if (m_logger) {
        m_logger->info(QStringLiteral("FanCurve"),
            QStringLiteral("Activated curve for %1 tracking sensor %2.").arg(fanOpt->name, curve.sensorId));
    }

    applyControlCycle();
    emit stateUpdated();
    return true;
}

bool FanEngine::applyProfile(const QString& profileId, QString* errorOut)
{
    if (!m_profileManager) {
        if (errorOut) *errorOut = QStringLiteral("Profile manager unavailable.");
        return false;
    }

    const auto profileOpt = m_profileManager->findById(profileId);
    if (!profileOpt.has_value()) {
        if (errorOut) *errorOut = QStringLiteral("Profile not found: %1").arg(profileId);
        return false;
    }

    if (!ProfileManager::validateForHardware(*profileOpt, m_fanModel.fans(), m_sensorModel.readings(), errorOut)) {
        return false;
    }

    if (profileOpt->defaultMode == FanControlMode::SystemAuto || profileOpt->defaultMode == FanControlMode::ReadOnly) {
        return restoreSystemAuto(errorOut);
    }

    const auto caps = capabilities();
    if (!caps.supportsManualControl) {
        if (errorOut) *errorOut = QStringLiteral("Cannot apply active control profile on a read-only backend.");
        return false;
    }

    if (profileOpt->defaultMode == FanControlMode::ManualRpm) {
        for (auto it = profileOpt->manualTargetsByFan.cbegin(); it != profileOpt->manualTargetsByFan.cend(); ++it) {
            if (!setManualFanRpm(it.key(), it.value(), errorOut)) {
                return false;
            }
        }
        return true;
    }

    if (profileOpt->defaultMode == FanControlMode::AutoCurve) {
        for (const auto& curve : profileOpt->curves) {
            if (!setAutoCurve(curve, errorOut)) {
                return false;
            }
        }
        return true;
    }

    return true;
}

bool FanEngine::restoreSystemAuto(QString* errorOut)
{
    const auto caps = capabilities();
    m_manualTargetsByFan.clear();
    m_activeCurvesByFan.clear();
    m_lastAppliedRpmByFan.clear();
    m_curveEngine.resetHysteresis();
    m_safety.resetWatchdog();

    if (!caps.supportsRestoreDefault) {
        m_activeMode = FanControlMode::ReadOnly;
        emit stateUpdated();
        return true;
    }

    QString err;
    if (!m_backend->restoreSystemAuto(-1, &err)) {
        if (errorOut) *errorOut = err;
        setWarning(err);
        return false;
    }

    m_activeMode = FanControlMode::SystemAuto;
    if (m_logger) {
        m_logger->info(QStringLiteral("FanEngine"), QStringLiteral("Restored fans to system automatic control."));
    }
    emit stateUpdated();
    return true;
}

void FanEngine::setWarning(const QString& message)
{
    m_lastWarning = message;
    emit warningRaised(message);
}

} // namespace mbfcc::core
