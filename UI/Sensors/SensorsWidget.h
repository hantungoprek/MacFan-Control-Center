#pragma once

#include "Core/FanEngine/FanEngine.h"

#include <QLabel>
#include <QTableWidget>
#include <QWidget>

namespace mbfcc::ui {

class SensorsWidget : public QWidget {
    Q_OBJECT
public:
    explicit SensorsWidget(core::FanEngine* engine, QWidget* parent = nullptr);

public slots:
    void refresh();

private:
    core::FanEngine* m_engine = nullptr;
    QLabel* m_summaryLabel = nullptr;
    QTableWidget* m_table = nullptr;
};

} // namespace mbfcc::ui
