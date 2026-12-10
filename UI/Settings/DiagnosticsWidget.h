#pragma once

#include "Core/Diagnostics/DiagnosticLogger.h"
#include "Core/FanEngine/FanEngine.h"

#include <QPlainTextEdit>
#include <QTableWidget>
#include <QWidget>

namespace mbfcc::ui {

class DiagnosticsWidget : public QWidget {
    Q_OBJECT
public:
    explicit DiagnosticsWidget(core::FanEngine* engine, core::DiagnosticLogger* logger, QWidget* parent = nullptr);

public slots:
    void refreshCapabilities();
    void appendLogEntry(const mbfcc::core::DiagnosticEntry& entry);

private slots:
    void onClearLogsClicked();

private:
    core::FanEngine* m_engine = nullptr;
    core::DiagnosticLogger* m_logger = nullptr;
    QTableWidget* m_capsTable = nullptr;
    QPlainTextEdit* m_logView = nullptr;
};

} // namespace mbfcc::ui
