#include "UI/FanControl/FanControlWidget.h"

#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QVBoxLayout>

namespace mbfcc::ui {

FanControlWidget::FanControlWidget(core::FanEngine* engine, QWidget* parent)
    : QWidget(parent)
    , m_engine(engine)
{
    auto* root = new QVBoxLayout(this);
    root->setSpacing(12);

    root->addWidget(new QLabel(QStringLiteral("<h2>Manual Fan Control</h2>"), this));

    m_capabilityNote = new QLabel(this);
    m_capabilityNote->setWordWrap(true);
    m_capabilityNote->setStyleSheet(QStringLiteral(
        "QLabel { background: #1e293b; color: #e2e8f0; border: 1px solid #334155; border-radius: 6px; padding: 10px; }"));
    root->addWidget(m_capabilityNote);

    auto* controlGroup = new QGroupBox(QStringLiteral("Target RPM Control"), this);
    auto* form = new QFormLayout(controlGroup);

    m_fanCombo = new QComboBox(this);
    form->addRow(QStringLiteral("Select Fan:"), m_fanCombo);

    m_actualRpmLabel = new QLabel(QStringLiteral("N/A"), this);
    form->addRow(QStringLiteral("Actual RPM:"), m_actualRpmLabel);

    m_boundsLabel = new QLabel(QStringLiteral("N/A"), this);
    form->addRow(QStringLiteral("Validated Bounds:"), m_boundsLabel);

    auto* sliderRow = new QHBoxLayout();
    m_rpmSlider = new QSlider(Qt::Horizontal, this);
    m_rpmSpin = new QSpinBox(this);
    m_rpmSpin->setSingleStep(100);
    sliderRow->addWidget(m_rpmSlider, 1);
    sliderRow->addWidget(m_rpmSpin);
    form->addRow(QStringLiteral("Target RPM:"), sliderRow);

    auto* btnRow = new QHBoxLayout();
    m_applyButton = new QPushButton(QStringLiteral("Apply Manual RPM"), this);
    m_restoreButton = new QPushButton(QStringLiteral("Restore System Auto"), this);
    btnRow->addWidget(m_applyButton);
    btnRow->addWidget(m_restoreButton);
    btnRow->addStretch();
    form->addRow(QString(), btnRow);

    m_feedbackLabel = new QLabel(this);
    m_feedbackLabel->setWordWrap(true);
    form->addRow(QString(), m_feedbackLabel);

    root->addWidget(controlGroup);
    root->addStretch();

    connect(m_fanCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &FanControlWidget::onFanSelectionChanged);
    connect(m_rpmSlider, &QSlider::valueChanged, m_rpmSpin, &QSpinBox::setValue);
    connect(m_rpmSpin, QOverload<int>::of(&QSpinBox::valueChanged), m_rpmSlider, &QSlider::setValue);
    connect(m_applyButton, &QPushButton::clicked, this, &FanControlWidget::onApplyManualClicked);
    connect(m_restoreButton, &QPushButton::clicked, this, &FanControlWidget::onRestoreAutoClicked);

    if (m_engine) {
        connect(m_engine, &core::FanEngine::stateUpdated, this, &FanControlWidget::refresh);
    }
    refresh();
}

void FanControlWidget::refresh()
{
    if (!m_engine) {
        return;
    }

    const auto caps = m_engine->capabilities();
    const bool manualEnabled = caps.supportsManualControl;

    m_capabilityNote->setText(manualEnabled
        ? QStringLiteral("Manual RPM control is available within hardware-validated bounds. Critical thermal override remains active.")
        : QStringLiteral("Manual RPM control is LOCKED: %1").arg(caps.validationStatus));

    const QString prevFanId = m_fanCombo->currentData().toString();
    const auto& fans = m_engine->fanModel()->fans();

    m_fanCombo->blockSignals(true);
    m_fanCombo->clear();
    int restoreIdx = 0;
    for (int i = 0; i < fans.size(); ++i) {
        m_fanCombo->addItem(fans.at(i).name, fans.at(i).id);
        if (fans.at(i).id == prevFanId) {
            restoreIdx = i;
        }
    }
    if (!fans.isEmpty()) {
        m_fanCombo->setCurrentIndex(restoreIdx);
    }
    m_fanCombo->blockSignals(false);

    onFanSelectionChanged(m_fanCombo->currentIndex());

    const bool hasFans = !fans.isEmpty();
    m_rpmSlider->setEnabled(manualEnabled && hasFans);
    m_rpmSpin->setEnabled(manualEnabled && hasFans);
    m_applyButton->setEnabled(manualEnabled && hasFans);
    m_restoreButton->setEnabled(caps.supportsRestoreDefault);
}

void FanControlWidget::onFanSelectionChanged(int index)
{
    if (!m_engine || index < 0) {
        m_actualRpmLabel->setText(QStringLiteral("N/A"));
        m_boundsLabel->setText(QStringLiteral("N/A"));
        return;
    }

    const QString fanId = m_fanCombo->currentData().toString();
    const auto fanOpt = m_engine->fanModel()->findById(fanId);
    if (!fanOpt.has_value()) {
        return;
    }

    m_actualRpmLabel->setText(fanOpt->rpmReadable ? QStringLiteral("%1 RPM").arg(fanOpt->currentRpm) : QStringLiteral("N/A"));
    m_boundsLabel->setText(QStringLiteral("%1 - %2 RPM").arg(fanOpt->minRpm).arg(fanOpt->maxRpm));

    if (fanOpt->maxRpm > fanOpt->minRpm) {
        const bool wasSameRange = (m_rpmSpin->minimum() == fanOpt->minRpm && m_rpmSpin->maximum() == fanOpt->maxRpm);
        m_rpmSlider->blockSignals(true);
        m_rpmSpin->blockSignals(true);
        m_rpmSlider->setRange(fanOpt->minRpm, fanOpt->maxRpm);
        m_rpmSpin->setRange(fanOpt->minRpm, fanOpt->maxRpm);
        if (!wasSameRange) {
            const int initial = qBound(fanOpt->minRpm, fanOpt->targetRpm > 0 ? fanOpt->targetRpm : fanOpt->minRpm, fanOpt->maxRpm);
            m_rpmSlider->setValue(initial);
            m_rpmSpin->setValue(initial);
        }
        m_rpmSlider->blockSignals(false);
        m_rpmSpin->blockSignals(false);
    }
}

void FanControlWidget::onApplyManualClicked()
{
    if (!m_engine) {
        return;
    }
    const QString fanId = m_fanCombo->currentData().toString();
    QString err;
    if (m_engine->setManualFanRpm(fanId, m_rpmSpin->value(), &err)) {
        m_feedbackLabel->setText(QStringLiteral("Applied manual target: %1 RPM (with safety ramp limiting).").arg(m_rpmSpin->value()));
    } else {
        m_feedbackLabel->setText(QStringLiteral("Blocked: %1").arg(err));
    }
}

void FanControlWidget::onRestoreAutoClicked()
{
    if (!m_engine) {
        return;
    }
    QString err;
    if (m_engine->restoreSystemAuto(&err)) {
        m_feedbackLabel->setText(QStringLiteral("Restored all fans to System Automatic control."));
    } else {
        m_feedbackLabel->setText(QStringLiteral("Restore failed: %1").arg(err));
    }
}

} // namespace mbfcc::ui
