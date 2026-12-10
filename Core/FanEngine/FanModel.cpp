#include "Core/FanEngine/FanModel.h"

namespace mbfcc::core {

FanModel::FanModel(QObject* parent)
    : QObject(parent)
{
}

void FanModel::updateFans(const QVector<FanInfo>& fans)
{
    m_fans = fans;
    emit fansUpdated();
}

std::optional<FanInfo> FanModel::findByIndex(int index) const
{
    for (const auto& f : m_fans) {
        if (f.index == index) {
            return f;
        }
    }
    return std::nullopt;
}

std::optional<FanInfo> FanModel::findById(const QString& id) const
{
    for (const auto& f : m_fans) {
        if (f.id == id) {
            return f;
        }
    }
    return std::nullopt;
}

} // namespace mbfcc::core
