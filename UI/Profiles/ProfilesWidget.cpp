#include "UI/Profiles/ProfilesWidget.h"

#include <QHBoxLayout>
#include <QVBoxLayout>

namespace mbfcc::ui {

ProfilesWidget::ProfilesWidget(core::FanEngine* engine, core::ProfileManager* profileManager, QWidget* parent)
    : QWidget(parent)
    , m_engine(engine)
    , m_profileManager(profileManager)
{
    auto* root = new QVBoxLayout(this);
    root->setSpacing(10);

    root->addWidget(new QLabel(QStringLiteral("<h2>Fan Profiles</h2>"), this));

    m_list = new QListWidget(this);
    root->addWidget(m_list, 1);

    m_detailsLabel = new QLabel(this);
    m_detailsLabel->setWordWrap(true);
    m_detailsLabel->setStyleSheet(QStringLiteral(
        "QLabel { background: #1e293b; color: #e2e8f0; border: 1px solid #334155; border-radius: 6px; padding: 10px; }"));
    root->addWidget(m_detailsLabel);

    auto* btnRow = new QHBoxLayout();
    m_applyBtn = new QPushButton(QStringLiteral("Apply Selected Profile"), this);
    m_deleteBtn = new QPushButton(QStringLiteral("Delete Custom Profile"), this);
    btnRow->addWidget(m_applyBtn);
    btnRow->addWidget(m_deleteBtn);
    btnRow->addStretch();
    root->addLayout(btnRow);

    m_feedbackLabel = new QLabel(this);
    m_feedbackLabel->setWordWrap(true);
    root->addWidget(m_feedbackLabel);

    connect(m_list, &QListWidget::currentRowChanged, this, &ProfilesWidget::onSelectionChanged);
    connect(m_applyBtn, &QPushButton::clicked, this, &ProfilesWidget::onApplyClicked);
    connect(m_deleteBtn, &QPushButton::clicked, this, &ProfilesWidget::onDeleteClicked);

    if (m_profileManager) {
        connect(m_profileManager, &core::ProfileManager::profilesChanged, this, &ProfilesWidget::refresh);
    }
    refresh();
}

void ProfilesWidget::refresh()
{
    if (!m_profileManager) return;

    m_list->clear();
    for (const auto& p : m_profileManager->profiles()) {
        auto* item = new QListWidgetItem(
            QStringLiteral("%1 (%2)").arg(p.name, core::fanControlModeToString(p.defaultMode)), m_list);
        item->setData(Qt::UserRole, p.id);
    }
    if (m_list->count() > 0) {
        m_list->setCurrentRow(0);
    }
    onSelectionChanged();
}

void ProfilesWidget::onSelectionChanged()
{
    if (!m_profileManager || !m_list->currentItem()) {
        m_detailsLabel->setText(QStringLiteral("Select a profile to view details."));
        m_applyBtn->setEnabled(false);
        m_deleteBtn->setEnabled(false);
        return;
    }

    const QString id = m_list->currentItem()->data(Qt::UserRole).toString();
    const auto opt = m_profileManager->findById(id);
    if (!opt.has_value()) return;

    m_detailsLabel->setText(QStringLiteral("<b>%1</b><br/>Mode: %2<br/>%3")
        .arg(opt->name.toHtmlEscaped(),
             core::fanControlModeToString(opt->defaultMode).toHtmlEscaped(),
             opt->description.toHtmlEscaped()));
    m_applyBtn->setEnabled(true);
    m_deleteBtn->setEnabled(!opt->builtIn);
}

void ProfilesWidget::onApplyClicked()
{
    if (!m_engine || !m_list->currentItem()) return;
    const QString id = m_list->currentItem()->data(Qt::UserRole).toString();
    QString err;
    if (m_engine->applyProfile(id, &err)) {
        m_feedbackLabel->setText(QStringLiteral("Profile applied successfully."));
    } else {
        m_feedbackLabel->setText(QStringLiteral("Profile rejected: %1").arg(err));
    }
}

void ProfilesWidget::onDeleteClicked()
{
    if (!m_profileManager || !m_list->currentItem()) return;
    const QString id = m_list->currentItem()->data(Qt::UserRole).toString();
    if (m_profileManager->removeProfile(id)) {
        m_profileManager->save();
        m_feedbackLabel->setText(QStringLiteral("Custom profile deleted."));
    }
}

} // namespace mbfcc::ui
