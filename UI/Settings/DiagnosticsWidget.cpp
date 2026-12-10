#include "UI/Settings/DiagnosticsWidget.h"

#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

namespace mbfcc::ui {

DiagnosticsWidget::DiagnosticsWidget(core::FanEngine* engine, core::DiagnosticLogger* logger, QWidget* parent)
    : QWidget(parent)
    , m_engine(engine)
    , m_logger(logger)
{
    auto* root = new QVBoxLayout(this);
    root->setSpacing(10);

    root->addWidget(new QLabel(QStringLiteral("<h2>Diagnostics &amp; Hardware Capabilities</h2>"), this));

    auto* capsGroup = new QGroupBox(QStringLiteral("Backend Capability Matrix"), this);
    auto* capsLayout = new QVBoxLayout(capsGroup);
    m_capsTable = new QTableWidget(0, 2, this);
    m_capsTable->setHorizontalHeaderLabels({QStringLiteral("Capability"), QStringLiteral("Status")});
    m_capsTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_capsTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_capsTable->verticalHeader()->setVisible(false);
    capsLayout->addWidget(m_capsTable);
    root->addWidget(capsGroup);

    auto* logGroup = new QGroupBox(QStringLiteral("Diagnostic Log"), this);
    auto* logLayout = new QVBoxLayout(logGroup);
    m_logView = new QPlainTextEdit(this);
    m_logView->setReadOnly(true);
    logLayout->addWidget(m_logView, 1);

    auto* logBtns = new QHBoxLayout();
    auto* clearBtn = new QPushButton(QStringLiteral("Clear Log"), this);
    logBtns->addStretch();
    logBtns->addWidget(clearBtn);
    logLayout->addLayout(logBtns);
    root->addWidget(logGroup, 1);

    connect(clearBtn, &QPushButton::clicked, this, &DiagnosticsWidget::onClearLogsClicked);

    if (m_logger) {
        for (const auto& entry : m_logger->entries()) {
            appendLogEntry(entry);
        }
        connect(m_logger, &core::DiagnosticLogger::entryAdded, this, &DiagnosticsWidget::appendLogEntry);
    }

    refreshCapabilities();
}

void DiagnosticsWidget::refreshCapabilities()
{
    if (!m_engine) return;
    const auto caps = m_engine->capabilities();

    const QVector<QPair<QString, QString>> rows = {
        {QStringLiteral("Backend"), caps.backendName},
        {QStringLiteral("Platform"), caps.platformName},
        {QStringLiteral("Device Model"), caps.deviceModel},
        {QStringLiteral("Simulated"), caps.isSimulated ? QStringLiteral("Yes (--mock)") : QStringLiteral("No (Hardware)")},
        {QStringLiteral("Sensor Monitoring"), caps.supportsSensorRead ? QStringLiteral("Supported") : QStringLiteral("Unsupported")},
        {QStringLiteral("Fan RPM Read"), caps.supportsFanRpmRead ? QStringLiteral("Supported") : QStringLiteral("Unsupported")},
        {QStringLiteral("Manual Fan Control"), caps.supportsManualControl ? QStringLiteral("Supported") : QStringLiteral("Disabled (Read-Only)")},
        {QStringLiteral("Automatic Fan Curve"), caps.supportsFanCurve ? QStringLiteral("Supported") : QStringLiteral("Disabled (Read-Only)")},
        {QStringLiteral("Restore System Auto"), caps.supportsRestoreDefault ? QStringLiteral("Supported") : QStringLiteral("Unsupported")},
        {QStringLiteral("Validation Status"), caps.validationStatus},
    };

    m_capsTable->setRowCount(rows.size());
    for (int i = 0; i < rows.size(); ++i) {
        m_capsTable->setItem(i, 0, new QTableWidgetItem(rows.at(i).first));
        m_capsTable->setItem(i, 1, new QTableWidgetItem(rows.at(i).second));
    }
}

void DiagnosticsWidget::appendLogEntry(const mbfcc::core::DiagnosticEntry& entry)
{
    const QString line = QStringLiteral("[%1] [%2] [%3] %4")
        .arg(entry.timestamp.toString(QStringLiteral("HH:mm:ss")),
             core::DiagnosticLogger::levelToString(entry.level),
             entry.category,
             entry.message);
    m_logView->appendPlainText(line);
}

void DiagnosticsWidget::onClearLogsClicked()
{
    if (m_logger) {
        m_logger->clear();
    }
    m_logView->clear();
}

} // namespace mbfcc::ui
