#pragma once

#include "Core/Diagnostics/DiagnosticLogger.h"
#include "Core/FanCurve/FanCurveEngine.h"
#include "Core/FanEngine/FanModel.h"
#include "Core/Profiles/ProfileManager.h"
#include "Core/Safety/SafetyController.h"
#include "Core/Sensors/SensorModel.h"
#include "Hardware/Common/IHardwareBackend.h"

#include <QHash>
#include <QObject>
#include <QTimer>
#include <memory>

namespace mbfcc::core {

/**
 * @brief Central orchestrator that polls hardware sensors/fans, enforces safety invariants,
 * evaluates active fan curves, and dispatches validated control commands.
 */
class FanEngine : public QObject {
    Q_OBJECT
public:
    explicit FanEngine(
        std::unique_ptr<hardware::IHardwareBackend> backend,
        DiagnosticLogger* logger,
        ProfileManager* profileManager,
        QObject* parent = nullptr);
    ~FanEngine() override;

    bool start(int pollIntervalMs = 1500);
    void stop();
    bool isRunning() const;

    /**
     * @brief Executes one poll-validate-control cycle synchronously (also useful for tests).
     */
    void tick();

    hardware::BackendCapabilities capabilities() const;
    SensorModel* sensorModel() { return &m_sensorModel; }
    FanModel* fanModel() { return &m_fanModel; }
    SafetyController* safetyController() { return &m_safety; }
    hardware::IHardwareBackend* backend() { return m_backend.get(); }

    FanControlMode activeMode() const { return m_activeMode; }
    QString lastWarning() const { return m_lastWarning; }

    bool setManualFanRpm(const QString& fanId, int targetRpm, QString* errorOut = nullptr);
    bool setAutoCurve(const FanCurveConfig& curve, QString* errorOut = nullptr);
    bool applyProfile(const QString& profileId, QString* errorOut = nullptr);
    bool restoreSystemAuto(QString* errorOut = nullptr);

signals:
    void stateUpdated();
    void warningRaised(const QString& message);
    void criticalOverrideChanged(bool active);

private:
    void setWarning(const QString& message);
    void applyControlCycle();

    std::unique_ptr<hardware::IHardwareBackend> m_backend;
    DiagnosticLogger* m_logger = nullptr;
    ProfileManager* m_profileManager = nullptr;

    SensorModel m_sensorModel;
    FanModel m_fanModel;
    FanCurveEngine m_curveEngine;
    SafetyController m_safety;

    QTimer m_pollTimer;
    FanControlMode m_activeMode = FanControlMode::ReadOnly;
    QHash<QString, int> m_manualTargetsByFan;
    QHash<QString, int> m_lastAppliedRpmByFan;
    QHash<QString, FanCurveConfig> m_activeCurvesByFan;
    QString m_lastWarning;
    bool m_initialized = false;
};

} // namespace mbfcc::core
