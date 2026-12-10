#pragma once

#include "Core/FanEngine/FanEngine.h"
#include "UI/FanCurve/FanCurveChartWidget.h"

#include <QComboBox>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QPushButton>
#include <QSpinBox>
#include <QTableWidget>
#include <QWidget>

namespace mbfcc::ui {

class FanCurveWidget : public QWidget {
    Q_OBJECT
public:
    explicit FanCurveWidget(core::FanEngine* engine, QWidget* parent = nullptr);

public slots:
    void refresh();

private slots:
    void onLoadConservativeClicked();
    void onAddPointClicked();
    void onRemovePointClicked();
    void onApplyCurveClicked();
    void onTableChanged();

private:
    core::FanCurveConfig buildCurveFromUi() const;
    void populateTable(const core::FanCurveConfig& curve);
    void updateChartPreview();

    core::FanEngine* m_engine = nullptr;
    QLabel* m_capabilityNote = nullptr;
    QComboBox* m_fanCombo = nullptr;
    QComboBox* m_sensorCombo = nullptr;
    QDoubleSpinBox* m_hysteresisSpin = nullptr;
    QSpinBox* m_rampSpin = nullptr;
    QTableWidget* m_pointsTable = nullptr;
    FanCurveChartWidget* m_chart = nullptr;
    QPushButton* m_conservativeBtn = nullptr;
    QPushButton* m_addPointBtn = nullptr;
    QPushButton* m_removePointBtn = nullptr;
    QPushButton* m_applyBtn = nullptr;
    QLabel* m_feedbackLabel = nullptr;
    bool m_updatingTable = false;
};

} // namespace mbfcc::ui
