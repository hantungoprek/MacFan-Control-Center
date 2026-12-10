#pragma once

#include "Core/FanEngine/FanEngine.h"
#include "Core/Profiles/ProfileManager.h"

#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QWidget>

namespace mbfcc::ui {

class ProfilesWidget : public QWidget {
    Q_OBJECT
public:
    explicit ProfilesWidget(core::FanEngine* engine, core::ProfileManager* profileManager, QWidget* parent = nullptr);

public slots:
    void refresh();

private slots:
    void onSelectionChanged();
    void onApplyClicked();
    void onDeleteClicked();

private:
    core::FanEngine* m_engine = nullptr;
    core::ProfileManager* m_profileManager = nullptr;
    QListWidget* m_list = nullptr;
    QLabel* m_detailsLabel = nullptr;
    QPushButton* m_applyBtn = nullptr;
    QPushButton* m_deleteBtn = nullptr;
    QLabel* m_feedbackLabel = nullptr;
};

} // namespace mbfcc::ui
