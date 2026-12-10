#include "UI/FanCurve/FanCurveWidget.h"
#include "Core/FanCurve/FanCurveEngine.h"

#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QVBoxLayout>

namespace mbfcc::ui {

FanCurveWidget::FanCurveWidget(core::FanEngine* engine, QWidget* parent)
    : QWidget(parent)
    , m_engine(engine)
{
    auto* root = new QVBoxLayout(this);
    root->setSpacing(10);

    root->addWidget(new QLabel(QStringLiteral("<h2>Automatic Fan Curve</h2>"), this));

    m_capabilityNote = new QLabel(this);
    m_capabilityNote->setWordWrap(true);
    m_capabilityNote->setStyleSheet(QStringLiteral(
        "QLabel { background: #1e293b; color: #e2e8f0; border: 1px solid #334155; border-radius: 6px; padding: 10px; }"));
    root->addWidget(m_capabilityNote);

    auto* topSplit = new QHBoxLayout();

    auto* cfgGroup = new QGroupBox(QStringLiteral("Curve Parameters"), this);
    auto* form = new QFormLayout(cfgGroup);

    m_fanCombo = new QComboBox(this);
    m_sensorCombo = new QComboBox(this);
    m_hysteresisSpin = new QDoubleSpinBox(this);
    m_hysteresisSpin->setRange(0.0, 15.0);
    m_hysteresisSpin->setValue(3.0);
    m_hysteresisSpin->setSuffix(QStringLiteral(" °C"));

    m_rampSpin = new QSpinBox(this);
    m_rampSpin->setRange(50, 1500);
    m_rampSpin->setSingleStep(50);
    m_rampSpin->setValue(250);
    m_rampSpin->setSuffix(QStringLiteral(" RPM/tick"));

    form->addRow(QStringLiteral("Target Fan:"), m_fanCombo);
    form->addRow(QStringLiteral("Source Sensor:"), m_sensorCombo);
    form->addRow(QStringLiteral("Hysteresis:"), m_hysteresisSpin);
    form->addRow(QStringLiteral("Ramp Limit:"), m_rampSpin);

    m_pointsTable = new QTableWidget(0, 2, this);
    m_pointsTable->setHorizontalHeaderLabels({QStringLiteral("Temp (°C)"), QStringLiteral("Target RPM")});
    m_pointsTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_pointsTable->verticalHeader()->setVisible(false);
    form->addRow(QStringLiteral("Points:"), m_pointsTable);

    auto* ptBtns = new QHBoxLayout();
    m_addPointBtn = new QPushButton(QStringLiteral("+ Point"), this);
    m_removePointBtn = new QPushButton(QStringLiteral("- Point"), this);
    m_conservativeBtn = new QPushButton(QStringLiteral("Conservative Default"), this);
    ptBtns->addWidget(m_addPointBtn);
    ptBtns->addWidget(m_removePointBtn);
    ptBtns->addWidget(m_conservativeBtn);
    form->addRow(QString(), ptBtns);

    topSplit->addWidget(cfgGroup, 1);

    auto* chartGroup = new QGroupBox(QStringLiteral("Curve Preview"), this);
    auto* chartLayout = new QVBoxLayout(chartGroup);
    m_chart = new FanCurveChartWidget(this);
    chartLayout->addWidget(m_chart);
    topSplit->addWidget(chartGroup, 2);

    root->addLayout(topSplit, 1);

    auto* bottomRow = new QHBoxLayout();
    m_applyBtn = new QPushButton(QStringLiteral("Apply Automatic Fan Curve"), this);
    m_feedbackLabel = new QLabel(this);
    bottomRow->addWidget(m_applyBtn);
    bottomRow->addWidget(m_feedbackLabel, 1);
    root->addLayout(bottomRow);

    connect(m_conservativeBtn, &QPushButton::clicked, this, &FanCurveWidget::onLoadConservativeClicked);
    connect(m_addPointBtn, &QPushButton::clicked, this, &FanCurveWidget::onAddPointClicked);
    connect(m_removePointBtn, &QPushButton::clicked, this, &FanCurveWidget::onRemovePointClicked);
    connect(m_applyBtn, &QPushButton::clicked, this, &FanCurveWidget::onApplyCurveClicked);
    connect(m_pointsTable, &QTableWidget::itemChanged, this, &FanCurveWidget::onTableChanged);

    if (m_engine) {
        connect(m_engine, &core::FanEngine::stateUpdated, this, &FanCurveWidget::refresh);
    }

    refresh();
    onLoadConservativeClicked();
}

void FanCurveWidget::refresh()
{
    if (!m_engine) {
        return;
    }

    const auto caps = m_engine->capabilities();
    const bool curveEnabled = caps.supportsManualControl && caps.supportsFanCurve;
    m_capabilityNote->setText(curveEnabled
        ? QStringLiteral("Automatic fan curve uses hysteresis and ramp limiting. Critical override remains active above 95°C.")
        : QStringLiteral("Automatic fan curve is LOCKED: %1").arg(caps.validationStatus));

    const QString prevFan = m_fanCombo->currentData().toString();
    m_fanCombo->blockSignals(true);
    m_fanCombo->clear();
    const auto& fans = m_engine->fanModel()->fans();
    int fanIdx = 0;
    for (int i = 0; i < fans.size(); ++i) {
        m_fanCombo->addItem(fans.at(i).name, fans.at(i).id);
        if (fans.at(i).id == prevFan) fanIdx = i;
    }
    if (!fans.isEmpty()) m_fanCombo->setCurrentIndex(fanIdx);
    m_fanCombo->blockSignals(false);

    const QString prevSensor = m_sensorCombo->currentData().toString();
    m_sensorCombo->blockSignals(true);
    m_sensorCombo->clear();
    const auto& sensors = m_engine->sensorModel()->readings();
    int sensorIdx = 0;
    for (int i = 0; i < sensors.size(); ++i) {
        if (sensors.at(i).valid) {
            m_sensorCombo->addItem(QStringLiteral("%1 (%2)").arg(sensors.at(i).name, sensors.at(i).id), sensors.at(i).id);
            if (sensors.at(i).id == prevSensor) sensorIdx = m_sensorCombo->count() - 1;
        }
    }
    if (m_sensorCombo->count() > 0) m_sensorCombo->setCurrentIndex(sensorIdx);
    m_sensorCombo->blockSignals(false);

    m_applyBtn->setEnabled(curveEnabled && !fans.isEmpty() && m_sensorCombo->count() > 0);
    updateChartPreview();
}

void FanCurveWidget::onLoadConservativeClicked()
{
    const QString fanId = m_fanCombo->currentData().toString();
    const QString sensorId = m_sensorCombo->currentData().toString();
    int minRpm = 2160;
    int maxRpm = 5920;
    if (m_engine) {
        if (const auto f = m_engine->fanModel()->findById(fanId)) {
            minRpm = f->minRpm;
            maxRpm = f->maxRpm;
        }
    }
    const auto cfg = core::FanCurveEngine::conservativeDefault(
        fanId.isEmpty() ? QStringLiteral("fan0") : fanId,
        sensorId.isEmpty() ? QStringLiteral("TC0P") : sensorId,
        minRpm,
        maxRpm);
    m_hysteresisSpin->setValue(cfg.hysteresisC);
    m_rampSpin->setValue(cfg.maxRampStepRpm);
    populateTable(cfg);
    updateChartPreview();
}

void FanCurveWidget::populateTable(const core::FanCurveConfig& curve)
{
    m_updatingTable = true;
    m_pointsTable->setRowCount(curve.points.size());
    for (int i = 0; i < curve.points.size(); ++i) {
        m_pointsTable->setItem(i, 0, new QTableWidgetItem(QString::number(curve.points.at(i).temperatureC, 'f', 1)));
        m_pointsTable->setItem(i, 1, new QTableWidgetItem(QString::number(curve.points.at(i).targetRpm)));
    }
    m_updatingTable = false;
}

void FanCurveWidget::onAddPointClicked()
{
    m_updatingTable = true;
    const int row = m_pointsTable->rowCount();
    m_pointsTable->insertRow(row);
    m_pointsTable->setItem(row, 0, new QTableWidgetItem(QStringLiteral("70.0")));
    m_pointsTable->setItem(row, 1, new QTableWidgetItem(QStringLiteral("3500")));
    m_updatingTable = false;
    updateChartPreview();
}

void FanCurveWidget::onRemovePointClicked()
{
    const int row = m_pointsTable->currentRow();
    if (row >= 0 && m_pointsTable->rowCount() > 2) {
        m_pointsTable->removeRow(row);
        updateChartPreview();
    }
}

void FanCurveWidget::onTableChanged()
{
    if (!m_updatingTable) {
        updateChartPreview();
    }
}

core::FanCurveConfig FanCurveWidget::buildCurveFromUi() const
{
    core::FanCurveConfig cfg;
    cfg.fanId = m_fanCombo->currentData().toString();
    cfg.sensorId = m_sensorCombo->currentData().toString();
    cfg.hysteresisC = m_hysteresisSpin->value();
    cfg.maxRampStepRpm = m_rampSpin->value();

    for (int i = 0; i < m_pointsTable->rowCount(); ++i) {
        const auto* tItem = m_pointsTable->item(i, 0);
        const auto* rItem = m_pointsTable->item(i, 1);
        if (!tItem || !rItem) continue;
        bool tOk = false;
        bool rOk = false;
        const double t = tItem->text().toDouble(&tOk);
        const int r = rItem->text().toInt(&rOk);
        if (tOk && rOk) {
            cfg.points.append({t, r});
        }
    }
    return cfg;
}

void FanCurveWidget::updateChartPreview()
{
    const auto cfg = buildCurveFromUi();
    int minRpm = 2000;
    int maxRpm = 6000;
    if (m_engine) {
        if (const auto f = m_engine->fanModel()->findById(cfg.fanId)) {
            minRpm = f->minRpm;
            maxRpm = f->maxRpm;
        }
        if (const auto s = m_engine->sensorModel()->findById(cfg.sensorId)) {
            m_chart->setCurrentTemperature(s->temperatureC, s->valid);
        } else {
            m_chart->setCurrentTemperature(0.0, false);
        }
    }
    m_chart->setCurve(cfg, minRpm, maxRpm);
}

void FanCurveWidget::onApplyCurveClicked()
{
    if (!m_engine) return;
    const auto cfg = buildCurveFromUi();
    QString err;
    if (m_engine->setAutoCurve(cfg, &err)) {
        m_feedbackLabel->setText(QStringLiteral("Automatic fan curve activated."));
    } else {
        m_feedbackLabel->setText(QStringLiteral("Blocked: %1").arg(err));
    }
}

} // namespace mbfcc::ui
