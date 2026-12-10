#pragma once

#include "Core/FanCurve/FanCurveTypes.h"

#include <QHash>
#include <QString>

namespace mbfcc::core {

/**
 * @brief Evaluates temperature-to-RPM fan curves with interpolation and hysteresis.
 */
class FanCurveEngine {
public:
    FanCurveEngine() = default;

    /**
     * @brief Evaluates target RPM for a curve given current temperature.
     * Applies hysteresis so small downward temperature fluctuations do not
     * cause rapid RPM oscillation.
     */
    int evaluate(const FanCurveConfig& curve, double currentTempC);

    /**
     * @brief Pure interpolation without hysteresis state (for chart preview).
     */
    static int interpolate(const QVector<FanCurvePoint>& sortedPoints, double tempC);

    /**
     * @brief Validates curve structure and RPM bounds.
     */
    static bool validateCurve(const FanCurveConfig& curve, int minRpm, int maxRpm, QString* errorOut = nullptr);

    /**
     * @brief Builds a conservative default fan curve for a given fan/sensor.
     */
    static FanCurveConfig conservativeDefault(const QString& fanId, const QString& sensorId, int minRpm, int maxRpm);

    void resetHysteresis(const QString& fanId = QString());

private:
    QHash<QString, double> m_effectiveTempByFan;
};

} // namespace mbfcc::core
