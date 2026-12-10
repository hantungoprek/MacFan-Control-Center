#pragma once

#include <QString>
#include <QVector>

namespace mbfcc::core {

struct FanCurvePoint {
    double temperatureC = 40.0;
    int targetRpm = 2000;
};

struct FanCurveConfig {
    QString fanId;
    QString sensorId;
    double hysteresisC = 3.0;
    int maxRampStepRpm = 250;
    QVector<FanCurvePoint> points;
};

} // namespace mbfcc::core
