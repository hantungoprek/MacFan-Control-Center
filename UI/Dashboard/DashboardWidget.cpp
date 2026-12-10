#include "UI/Dashboard/DashboardWidget.h"

#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QVBoxLayout>

namespace mbfcc::ui {

DashboardWidget::DashboardWidget(core::FanEngine* engine, QWidget* parent)
    : QWidget(parent)
    , m_engine(engine)
{
    auto* root = new QVBoxLayout(this);
    root->setSpacing(12);

    auto* title = new QLabel(QStringLiteral("<h2>Dashboard</h2>"), this);
    root->addWidget(title);

    m_backendBanner = new QLabel(this);
    m_backendBanner->setWordWrap(true);
    m_backendBanner->setStyleSheet(QStringLiteral(
        "QLabel { background: #1e293b; color: #e2e8f0; border: 1px solid #334155; border-radius: 6px; padding: 10px; }"));
    root->addWidget(m_backendBanner);

    m_warningBanner = new QLabel(this);
    m_warningBanner->setWordWrap(true);
    m_warningBanner->setVisible(false);
    m_warningBanner->setStyleSheet(QStringLiteral(
        "QLabel { background: #7f1d1d; color: #fecaca; border: 1px solid #dc2626; border-radius: 6px; padding: 10px; font-weight: bold; }"));
    root->addWidget(m_warningBanner);

    auto* statusRow = new QHBoxLayout();
    m_modeLabel = new QLabel(this);
    m_modeLabel->setStyleSheet(QStringLiteral("font-size: 14px; font-weight: 600;"));
    statusRow->addWidget(m_modeLabel);
    statusRow->addStretch();
    root->addLayout(statusRow);

    auto* fansGroup = new QGroupBox(QStringLiteral("Fans"), this);
    auto* fansLayout = new QVBoxLayout(fansGroup);
    m_fansTable = new QTableWidget(0, 5, this);
    m_fansTable->setHorizontalHeaderLabels({
        QStringLiteral("Fan"),
        QStringLiteral("Actual RPM"),
        QStringLiteral("Target RPM"),
        QStringLiteral("Range (Min - Max)"),
        QStringLiteral("Control Mode")
    });
    m_fansTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_fansTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_fansTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_fansTable->verticalHeader()->setVisible(false);
    fansLayout->addWidget(m_fansTable);
    root->addWidget(fansGroup);

    auto* sensorsGroup = new QGroupBox(QStringLiteral("Key Temperature Sensors"), this);
    auto* sensorsLayout = new QVBoxLayout(sensorsGroup);
    m_sensorsTable = new QTableWidget(0, 4, this);
    m_sensorsTable->setHorizontalHeaderLabels({
        QStringLiteral("Key"),
        QStringLiteral("Sensor"),
        QStringLiteral("Temperature"),
        QStringLiteral("Status")
    });
    m_sensorsTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_sensorsTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_sensorsTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_sensorsTable->verticalHeader()->setVisible(false);
    sensorsLayout->addWidget(m_sensorsTable);
    root->addWidget(sensorsGroup);

    if (m_engine) {
        connect(m_engine, &core::FanEngine::stateUpdated, this, &DashboardWidget::refresh);
    }
    refresh();
}

void DashboardWidget::refresh()
{
    if (!m_engine) {
        return;
    }

    const auto caps = m_engine->capabilities();
    m_backendBanner->setText(
        QStringLiteral("<b>Backend:</b> %1 &nbsp;|&nbsp; <b>Platform:</b> %2 &nbsp;|&nbsp; <b>Device:</b> %3<br/>%4")
            .arg(caps.backendName.toHtmlEscaped(),
                 caps.platformName.toHtmlEscaped(),
                 caps.deviceModel.toHtmlEscaped(),
                 caps.validationStatus.toHtmlEscaped()));

    m_modeLabel->setText(
        QStringLiteral("Active Control Mode: %1").arg(core::fanControlModeToString(m_engine->activeMode())));

    const bool critical = m_engine->safetyController()->isCriticalOverrideActive();
    const QString warning = m_engine->lastWarning();
    if (critical) {
        m_warningBanner->setText(QStringLiteral("CRITICAL THERMAL OVERRIDE ACTIVE: Fans forced to maximum validated RPM."));
        m_warningBanner->setVisible(true);
    } else if (!warning.isEmpty()) {
        m_warningBanner->setText(QStringLiteral("Warning: %1").arg(warning));
        m_warningBanner->setVisible(true);
    } else if (!caps.supportsSensorRead && !caps.supportsFanRpmRead) {
        m_warningBanner->setText(QStringLiteral("No hardware sensors or fan RPM channels are readable on this backend."));
        m_warningBanner->setVisible(true);
    } else {
        m_warningBanner->setVisible(false);
    }

    const auto& fans = m_engine->fanModel()->fans();
    m_fansTable->setRowCount(fans.size());
    for (int i = 0; i < fans.size(); ++i) {
        const auto& f = fans.at(i);
        m_fansTable->setItem(i, 0, new QTableWidgetItem(f.name));
        m_fansTable->setItem(i, 1, new QTableWidgetItem(f.rpmReadable ? QString::number(f.currentRpm) : QStringLiteral("N/A")));
        m_fansTable->setItem(i, 2, new QTableWidgetItem(f.rpmReadable ? QString::number(f.targetRpm) : QStringLiteral("N/A")));
        m_fansTable->setItem(i, 3, new QTableWidgetItem(QStringLiteral("%1 - %2 RPM").arg(f.minRpm).arg(f.maxRpm)));
        m_fansTable->setItem(i, 4, new QTableWidgetItem(core::fanControlModeToString(f.mode)));
    }

    const auto& sensors = m_engine->sensorModel()->readings();
    m_sensorsTable->setRowCount(sensors.size());
    for (int i = 0; i < sensors.size(); ++i) {
        const auto& s = sensors.at(i);
        m_sensorsTable->setItem(i, 0, new QTableWidgetItem(s.id));
        m_sensorsTable->setItem(i, 1, new QTableWidgetItem(s.name));
        m_sensorsTable->setItem(i, 2, new QTableWidgetItem(
            s.valid ? QStringLiteral("%1 °C").arg(s.temperatureC, 0, 'f', 1) : QStringLiteral("N/A")));
        QString statusText = QStringLiteral("OK");
        if (s.status == core::SensorStatus::OutOfRange) statusText = QStringLiteral("Out of Range");
        else if (s.status == core::SensorStatus::Stale) statusText = QStringLiteral("Stale");
        else if (s.status == core::SensorStatus::Unavailable) statusText = QStringLiteral("Unavailable");
        m_sensorsTable->setItem(i, 3, new QTableWidgetItem(statusText));
    }
}

} // namespace mbfcc::ui
