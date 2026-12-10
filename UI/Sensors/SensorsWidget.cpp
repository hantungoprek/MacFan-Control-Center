#include "UI/Sensors/SensorsWidget.h"

#include <QHeaderView>
#include <QVBoxLayout>

namespace mbfcc::ui {

namespace {

QString categoryToString(core::SensorCategory cat)
{
    switch (cat) {
    case core::SensorCategory::Cpu: return QStringLiteral("CPU");
    case core::SensorCategory::Gpu: return QStringLiteral("GPU");
    case core::SensorCategory::Memory: return QStringLiteral("Memory");
    case core::SensorCategory::Storage: return QStringLiteral("Storage");
    case core::SensorCategory::Battery: return QStringLiteral("Battery");
    case core::SensorCategory::Ambient: return QStringLiteral("Ambient");
    case core::SensorCategory::Other: return QStringLiteral("Other");
    }
    return QStringLiteral("Other");
}

} // namespace

SensorsWidget::SensorsWidget(core::FanEngine* engine, QWidget* parent)
    : QWidget(parent)
    , m_engine(engine)
{
    auto* root = new QVBoxLayout(this);
    root->setSpacing(10);

    root->addWidget(new QLabel(QStringLiteral("<h2>Temperature Sensors</h2>"), this));

    m_summaryLabel = new QLabel(this);
    root->addWidget(m_summaryLabel);

    m_table = new QTableWidget(0, 6, this);
    m_table->setHorizontalHeaderLabels({
        QStringLiteral("ID"),
        QStringLiteral("Hardware Key"),
        QStringLiteral("Name"),
        QStringLiteral("Category"),
        QStringLiteral("Temperature"),
        QStringLiteral("Status")
    });
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->verticalHeader()->setVisible(false);
    root->addWidget(m_table, 1);

    if (m_engine) {
        connect(m_engine, &core::FanEngine::stateUpdated, this, &SensorsWidget::refresh);
    }
    refresh();
}

void SensorsWidget::refresh()
{
    if (!m_engine) return;

    const auto* model = m_engine->sensorModel();
    const auto& readings = model->readings();
    m_summaryLabel->setText(
        QStringLiteral("Detected Sensors: %1 | Valid: %2 | Peak Temperature: %3 °C")
            .arg(readings.size())
            .arg(model->validSensorCount())
            .arg(model->maxValidTemperatureC(), 0, 'f', 1));

    m_table->setRowCount(readings.size());
    for (int i = 0; i < readings.size(); ++i) {
        const auto& s = readings.at(i);
        m_table->setItem(i, 0, new QTableWidgetItem(s.id));
        m_table->setItem(i, 1, new QTableWidgetItem(s.hardwareKey));
        m_table->setItem(i, 2, new QTableWidgetItem(s.name));
        m_table->setItem(i, 3, new QTableWidgetItem(categoryToString(s.category)));
        m_table->setItem(i, 4, new QTableWidgetItem(
            s.valid ? QStringLiteral("%1 °C").arg(s.temperatureC, 0, 'f', 1) : QStringLiteral("N/A")));
        QString st = QStringLiteral("OK");
        if (s.status == core::SensorStatus::OutOfRange) st = QStringLiteral("Out of Range");
        else if (s.status == core::SensorStatus::Stale) st = QStringLiteral("Stale");
        else if (s.status == core::SensorStatus::Unavailable) st = QStringLiteral("Unavailable");
        m_table->setItem(i, 5, new QTableWidgetItem(st));
    }
}

} // namespace mbfcc::ui
