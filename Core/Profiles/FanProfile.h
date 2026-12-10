#pragma once

#include "Core/FanCurve/FanCurveTypes.h"
#include "Core/FanEngine/FanTypes.h"

#include <QHash>
#include <QString>
#include <QVector>

namespace mbfcc::core {

struct FanProfile {
    QString id;
    QString name;
    QString description;
    FanControlMode defaultMode = FanControlMode::SystemAuto;
    QHash<QString, int> manualTargetsByFan;
    QVector<FanCurveConfig> curves;
    bool builtIn = false;
};

} // namespace mbfcc::core
