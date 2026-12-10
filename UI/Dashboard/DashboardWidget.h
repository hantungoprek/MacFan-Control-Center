#pragma once

#include "Core/FanEngine/FanEngine.h"

#include <QLabel>
#include <QTableWidget>
#include <QWidget>

namespace mbfcc::ui {

class DashboardWidget : public QWidget {
    Q_OBJECT
public:
    explicit DashboardWidget(core::FanEngine* engine, QWidget* parent = nullptr);

public slots:
    void refresh();

private:
    core::FanEngine* m_engine = nullptr;
    QLabel* m_backendBanner = nullptr;
    QLabel* m_modeLabel = nullptr;
    QLabel* m_warningBanner = nullptr;
    QTableWidget* m_fansTable = nullptr;
    QTableWidget* m_sensorsTable = nullptr;
};

} // namespace mbfcc::ui
