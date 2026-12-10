#include "UI/FanCurve/FanCurveChartWidget.h"

#include <QPainter>
#include <QPainterPath>
#include <algorithm>

namespace mbfcc::ui {

FanCurveChartWidget::FanCurveChartWidget(QWidget* parent)
    : QWidget(parent)
{
    setBackgroundRole(QPalette::Base);
    setAutoFillBackground(true);
}

void FanCurveChartWidget::setCurve(const core::FanCurveConfig& curve, int minRpm, int maxRpm)
{
    m_curve = curve;
    m_minRpm = minRpm > 0 ? minRpm : 1500;
    m_maxRpm = maxRpm > m_minRpm ? maxRpm : 6500;
    update();
}

void FanCurveChartWidget::setCurrentTemperature(double tempC, bool valid)
{
    m_currentTempC = tempC;
    m_hasCurrentTemp = valid;
    update();
}

void FanCurveChartWidget::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event);
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    const QRectF area(54.0, 18.0, width() - 74.0, height() - 52.0);
    if (area.width() <= 20.0 || area.height() <= 20.0) {
        return;
    }

    p.fillRect(rect(), QColor(15, 23, 42));
    p.fillRect(area, QColor(30, 41, 59));

    constexpr double minTemp = 20.0;
    constexpr double maxTemp = 105.0;

    auto mapX = [&](double t) -> double {
        const double r = qBound(0.0, (t - minTemp) / (maxTemp - minTemp), 1.0);
        return area.left() + r * area.width();
    };
    auto mapY = [&](int rpm) -> double {
        const double r = qBound(0.0, static_cast<double>(rpm - m_minRpm) / (m_maxRpm - m_minRpm), 1.0);
        return area.bottom() - r * area.height();
    };

    // Grid lines
    p.setPen(QPen(QColor(51, 65, 85), 1, Qt::DashLine));
    for (int t = 30; t <= 100; t += 10) {
        const double x = mapX(t);
        p.drawLine(QPointF(x, area.top()), QPointF(x, area.bottom()));
    }
    for (int step = 0; step <= 4; ++step) {
        const int rpm = m_minRpm + (m_maxRpm - m_minRpm) * step / 4;
        const double y = mapY(rpm);
        p.drawLine(QPointF(area.left(), y), QPointF(area.right(), y));
        p.setPen(QColor(148, 163, 184));
        p.drawText(QRectF(2.0, y - 8.0, 48.0, 16.0), Qt::AlignRight | Qt::AlignVCenter, QString::number(rpm));
        p.setPen(QPen(QColor(51, 65, 85), 1, Qt::DashLine));
    }

    // X-axis labels
    p.setPen(QColor(148, 163, 184));
    for (int t = 30; t <= 100; t += 10) {
        const double x = mapX(t);
        p.drawText(QRectF(x - 18.0, area.bottom() + 4.0, 36.0, 18.0), Qt::AlignCenter, QStringLiteral("%1°C").arg(t));
    }

    // Current temperature line
    if (m_hasCurrentTemp) {
        const double cx = mapX(m_currentTempC);
        p.setPen(QPen(QColor(245, 158, 11), 1.5, Qt::DotLine));
        p.drawLine(QPointF(cx, area.top()), QPointF(cx, area.bottom()));
    }

    // Curve polyline
    if (!m_curve.points.isEmpty()) {
        QVector<core::FanCurvePoint> sorted = m_curve.points;
        std::sort(sorted.begin(), sorted.end(), [](const core::FanCurvePoint& a, const core::FanCurvePoint& b) {
            return a.temperatureC < b.temperatureC;
        });

        QPainterPath path;
        path.moveTo(mapX(minTemp), mapY(sorted.first().targetRpm));
        for (const auto& pt : sorted) {
            path.lineTo(mapX(pt.temperatureC), mapY(pt.targetRpm));
        }
        path.lineTo(mapX(maxTemp), mapY(sorted.last().targetRpm));

        p.setPen(QPen(QColor(56, 189, 248), 2.5));
        p.drawPath(path);

        p.setBrush(QColor(14, 165, 233));
        p.setPen(QPen(Qt::white, 1.5));
        for (const auto& pt : sorted) {
            p.drawEllipse(QPointF(mapX(pt.temperatureC), mapY(pt.targetRpm)), 5.0, 5.0);
        }
    }

    // Border
    p.setBrush(Qt::NoBrush);
    p.setPen(QColor(71, 85, 105));
    p.drawRect(area);
}

} // namespace mbfcc::ui
