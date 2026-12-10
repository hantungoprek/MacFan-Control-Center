#pragma once

#include "Core/FanCurve/FanCurveTypes.h"

#include <QWidget>

namespace mbfcc::ui {

/**
 * @brief Custom QPainter chart displaying temperature-vs-RPM fan curve and current temperature marker.
 */
class FanCurveChartWidget : public QWidget {
    Q_OBJECT
public:
    explicit FanCurveChartWidget(QWidget* parent = nullptr);

    void setCurve(const core::FanCurveConfig& curve, int minRpm, int maxRpm);
    void setCurrentTemperature(double tempC, bool valid);

    QSize minimumSizeHint() const override { return QSize(360, 220); }

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    core::FanCurveConfig m_curve;
    int m_minRpm = 2000;
    int m_maxRpm = 6000;
    double m_currentTempC = 0.0;
    bool m_hasCurrentTemp = false;
};

} // namespace mbfcc::ui
