#include "Core/FanCurve/FanCurveEngine.h"

#include <QtMath>
#include <algorithm>

namespace mbfcc::core {

int FanCurveEngine::evaluate(const FanCurveConfig& curve, double currentTempC)
{
    if (curve.points.isEmpty()) {
        return 0;
    }

    QVector<FanCurvePoint> sorted = curve.points;
    std::sort(sorted.begin(), sorted.end(), [](const FanCurvePoint& a, const FanCurvePoint& b) {
        return a.temperatureC < b.temperatureC;
    });

    const double hysteresis = qMax(0.0, curve.hysteresisC);
    double effectiveTemp = currentTempC;

    if (m_effectiveTempByFan.contains(curve.fanId)) {
        const double prevEffective = m_effectiveTempByFan.value(curve.fanId);
        if (currentTempC >= prevEffective) {
            effectiveTemp = currentTempC;
        } else if ((prevEffective - currentTempC) >= hysteresis) {
            effectiveTemp = currentTempC;
        } else {
            effectiveTemp = prevEffective;
        }
    }

    m_effectiveTempByFan.insert(curve.fanId, effectiveTemp);
    return interpolate(sorted, effectiveTemp);
}

int FanCurveEngine::interpolate(const QVector<FanCurvePoint>& sortedPoints, double tempC)
{
    if (sortedPoints.isEmpty()) {
        return 0;
    }
    if (tempC <= sortedPoints.first().temperatureC) {
        return sortedPoints.first().targetRpm;
    }
    if (tempC >= sortedPoints.last().temperatureC) {
        return sortedPoints.last().targetRpm;
    }

    for (int i = 0; i < sortedPoints.size() - 1; ++i) {
        const auto& p0 = sortedPoints.at(i);
        const auto& p1 = sortedPoints.at(i + 1);
        if (tempC >= p0.temperatureC && tempC <= p1.temperatureC) {
            const double span = p1.temperatureC - p0.temperatureC;
            if (span <= 0.0001) {
                return p1.targetRpm;
            }
            const double ratio = (tempC - p0.temperatureC) / span;
            return qRound(p0.targetRpm + ratio * (p1.targetRpm - p0.targetRpm));
        }
    }

    return sortedPoints.last().targetRpm;
}

bool FanCurveEngine::validateCurve(const FanCurveConfig& curve, int minRpm, int maxRpm, QString* errorOut)
{
    if (curve.fanId.isEmpty() || curve.sensorId.isEmpty()) {
        if (errorOut) *errorOut = QStringLiteral("Fan ID and Sensor ID must not be empty.");
        return false;
    }
    if (curve.points.size() < 2) {
        if (errorOut) *errorOut = QStringLiteral("Fan curve requires at least 2 control points.");
        return false;
    }
    if (curve.hysteresisC < 0.0 || curve.hysteresisC > 15.0) {
        if (errorOut) *errorOut = QStringLiteral("Hysteresis must be between 0°C and 15°C.");
        return false;
    }

    QVector<FanCurvePoint> sorted = curve.points;
    std::sort(sorted.begin(), sorted.end(), [](const FanCurvePoint& a, const FanCurvePoint& b) {
        return a.temperatureC < b.temperatureC;
    });

    for (int i = 0; i < sorted.size(); ++i) {
        const auto& pt = sorted.at(i);
        if (pt.temperatureC < 0.0 || pt.temperatureC > 115.0) {
            if (errorOut) *errorOut = QStringLiteral("Curve point temperature out of range (0-115°C).");
            return false;
        }
        if (maxRpm > 0 && (pt.targetRpm < minRpm || pt.targetRpm > maxRpm)) {
            if (errorOut) {
                *errorOut = QStringLiteral("Curve point RPM (%1) outside validated bounds [%2, %3].")
                                .arg(pt.targetRpm)
                                .arg(minRpm)
                                .arg(maxRpm);
            }
            return false;
        }
        if (i > 0 && qFuzzyCompare(sorted.at(i - 1).temperatureC, pt.temperatureC)) {
            if (errorOut) *errorOut = QStringLiteral("Duplicate temperature points are not allowed.");
            return false;
        }
    }

    return true;
}

FanCurveConfig FanCurveEngine::conservativeDefault(const QString& fanId, const QString& sensorId, int minRpm, int maxRpm)
{
    const int safeMin = minRpm > 0 ? minRpm : 2000;
    const int safeMax = maxRpm > safeMin ? maxRpm : 6000;
    const int span = safeMax - safeMin;

    FanCurveConfig cfg;
    cfg.fanId = fanId;
    cfg.sensorId = sensorId;
    cfg.hysteresisC = 3.0;
    cfg.maxRampStepRpm = 250;
    cfg.points = {
        {45.0, safeMin},
        {60.0, safeMin + qRound(span * 0.30)},
        {75.0, safeMin + qRound(span * 0.65)},
        {88.0, safeMax},
    };
    return cfg;
}

void FanCurveEngine::resetHysteresis(const QString& fanId)
{
    if (fanId.isEmpty()) {
        m_effectiveTempByFan.clear();
    } else {
        m_effectiveTempByFan.remove(fanId);
    }
}

} // namespace mbfcc::core
