#pragma once

#include "Core/Sensors/SensorTypes.h"

#include <QObject>
#include <QVector>
#include <optional>

namespace mbfcc::core {

/**
 * @brief Holds the current snapshot of hardware temperature sensors.
 */
class SensorModel : public QObject {
    Q_OBJECT
public:
    explicit SensorModel(QObject* parent = nullptr);

    void updateReadings(const QVector<SensorReading>& readings);
    const QVector<SensorReading>& readings() const { return m_readings; }
    std::optional<SensorReading> findById(const QString& id) const;
    double maxValidTemperatureC() const;
    int validSensorCount() const;

signals:
    void sensorsUpdated();

private:
    QVector<SensorReading> m_readings;
};

} // namespace mbfcc::core
