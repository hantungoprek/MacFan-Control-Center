#pragma once

#include "Core/Diagnostics/DiagnosticLogger.h"
#include "Core/FanEngine/FanEngine.h"
#include "Core/Profiles/ProfileManager.h"

#include <QListWidget>
#include <QMainWindow>
#include <QStackedWidget>

namespace mbfcc::ui {

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(
        core::FanEngine* engine,
        core::ProfileManager* profileManager,
        core::DiagnosticLogger* logger,
        QWidget* parent = nullptr);

private:
    core::FanEngine* m_engine = nullptr;
    QListWidget* m_navList = nullptr;
    QStackedWidget* m_stack = nullptr;
};

} // namespace mbfcc::ui
