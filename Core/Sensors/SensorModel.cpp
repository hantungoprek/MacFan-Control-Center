#include "Core/Sensors/SensorModel.h"

#include <algorithm>

namespace mbfcc::core {

SensorModel::SensorModel(QObject* parent)
    : QObject(parent)
{
}

void SensorModel::updateReadings(const QVector<SensorReading>& readings)
{
    m_readings = readings;
    emit sensorsUpdated();
}

std::optional<SensorReading> SensorModel::findById(const QString& id) const
{
    for (const auto& s : m_readings) {
        if (s.id == id) {
            return s;
        }
    }
    return std::nullopt;
}

double SensorModel::maxValidTemperatureC() const
{
    double maxTemp = 0.0;
    bool found = false;
    for (const auto& s : m_readings) {
        if (s.valid && s.status == SensorStatus::Ok) {
            if (!found || s.temperatureC > maxTemp) {
                maxTemp = s.temperatureC;
                found = true;
            }
        }
    }
    return found ? maxTemp : 0.0;
}

int SensorModel::validSensorCount() const
{
    return static_cast<int>(std::count_if(m_readings.cbegin(), m_readings.cend(), [](const SensorReading& s) {
        return s.valid && s.status == SensorStatus::Ok;
    }));
}

} // namespace mbfcc::core
