#pragma once

#include "Core/FanEngine/FanTypes.h"

#include <QObject>
#include <QVector>
#include <optional>

namespace mbfcc::core {

class FanModel : public QObject {
    Q_OBJECT
public:
    explicit FanModel(QObject* parent = nullptr);

    void updateFans(const QVector<FanInfo>& fans);
    const QVector<FanInfo>& fans() const { return m_fans; }
    std::optional<FanInfo> findByIndex(int index) const;
    std::optional<FanInfo> findById(const QString& id) const;

signals:
    void fansUpdated();

private:
    QVector<FanInfo> m_fans;
};

} // namespace mbfcc::core
