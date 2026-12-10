#pragma once

#include "Core/FanEngine/FanEngine.h"

#include <QComboBox>
#include <QLabel>
#include <QPushButton>
#include <QSlider>
#include <QSpinBox>
#include <QWidget>

namespace mbfcc::ui {

class FanControlWidget : public QWidget {
    Q_OBJECT
public:
    explicit FanControlWidget(core::FanEngine* engine, QWidget* parent = nullptr);

public slots:
    void refresh();

private slots:
    void onFanSelectionChanged(int index);
    void onApplyManualClicked();
    void onRestoreAutoClicked();

private:
    core::FanEngine* m_engine = nullptr;
    QLabel* m_capabilityNote = nullptr;
    QComboBox* m_fanCombo = nullptr;
    QLabel* m_actualRpmLabel = nullptr;
    QLabel* m_boundsLabel = nullptr;
    QSlider* m_rpmSlider = nullptr;
    QSpinBox* m_rpmSpin = nullptr;
    QPushButton* m_applyButton = nullptr;
    QPushButton* m_restoreButton = nullptr;
    QLabel* m_feedbackLabel = nullptr;
};

} // namespace mbfcc::ui
