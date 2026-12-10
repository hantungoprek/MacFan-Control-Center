#include "UI/MainWindow.h"
#include "UI/Dashboard/DashboardWidget.h"
#include "UI/FanControl/FanControlWidget.h"
#include "UI/FanCurve/FanCurveWidget.h"
#include "UI/Profiles/ProfilesWidget.h"
#include "UI/Sensors/SensorsWidget.h"
#include "UI/Settings/DiagnosticsWidget.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QStatusBar>
#include <QVBoxLayout>

namespace mbfcc::ui {

MainWindow::MainWindow(
    core::FanEngine* engine,
    core::ProfileManager* profileManager,
    core::DiagnosticLogger* logger,
    QWidget* parent)
    : QMainWindow(parent)
    , m_engine(engine)
{
    setWindowTitle(QStringLiteral("MacBook Fan Control Center"));
    resize(1040, 680);

    auto* central = new QWidget(this);
    auto* mainLayout = new QHBoxLayout(central);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(0);

    // Sidebar
    auto* sidebar = new QWidget(central);
    sidebar->setFixedWidth(210);
    sidebar->setStyleSheet(QStringLiteral("background-color: #0f172a; color: #e2e8f0;"));
    auto* sideLayout = new QVBoxLayout(sidebar);
    sideLayout->setContentsMargins(10, 14, 10, 14);

    auto* brandLabel = new QLabel(QStringLiteral("<b>MacBook Fan<br/>Control Center</b>"), sidebar);
    brandLabel->setStyleSheet(QStringLiteral("font-size: 15px; padding: 6px; color: #38bdf8;"));
    sideLayout->addWidget(brandLabel);

    m_navList = new QListWidget(sidebar);
    m_navList->setStyleSheet(QStringLiteral(
        "QListWidget { border: none; background: transparent; font-size: 13px; }"
        "QListWidget::item { padding: 10px 12px; border-radius: 6px; margin-bottom: 2px; }"
        "QListWidget::item:selected { background: #1e293b; color: #38bdf8; font-weight: bold; }"));
    m_navList->addItems({
        QStringLiteral("Dashboard"),
        QStringLiteral("Manual Control"),
        QStringLiteral("Fan Curve"),
        QStringLiteral("Sensors"),
        QStringLiteral("Profiles"),
        QStringLiteral("Diagnostics")
    });
    sideLayout->addWidget(m_navList, 1);

    auto* restoreBtn = new QPushButton(QStringLiteral("Restore System Auto"), sidebar);
    restoreBtn->setStyleSheet(QStringLiteral(
        "QPushButton { background: #1e293b; color: #e2e8f0; border: 1px solid #334155; padding: 8px; border-radius: 6px; }"
        "QPushButton:hover { background: #334155; }"));
    connect(restoreBtn, &QPushButton::clicked, this, [this]() {
        if (m_engine) {
            m_engine->restoreSystemAuto();
        }
    });
    sideLayout->addWidget(restoreBtn);

    m_stack = new QStackedWidget(central);
    m_stack->setContentsMargins(16, 12, 16, 12);
    m_stack->addWidget(new DashboardWidget(engine, m_stack));
    m_stack->addWidget(new FanControlWidget(engine, m_stack));
    m_stack->addWidget(new FanCurveWidget(engine, m_stack));
    m_stack->addWidget(new SensorsWidget(engine, m_stack));
    m_stack->addWidget(new ProfilesWidget(engine, profileManager, m_stack));
    m_stack->addWidget(new DiagnosticsWidget(engine, logger, m_stack));

    connect(m_navList, &QListWidget::currentRowChanged, m_stack, &QStackedWidget::setCurrentIndex);
    m_navList->setCurrentRow(0);

    mainLayout->addWidget(sidebar);
    mainLayout->addWidget(m_stack, 1);
    setCentralWidget(central);

    if (m_engine) {
        const auto caps = m_engine->capabilities();
        statusBar()->showMessage(
            QStringLiteral("Backend: %1 | %2")
                .arg(caps.backendName, caps.isSimulated ? QStringLiteral("SIMULATION MODE") : QStringLiteral("HARDWARE MODE")));
    }
}

} // namespace mbfcc::ui
