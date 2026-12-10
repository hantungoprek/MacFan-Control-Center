#pragma once

#include "Core/FanEngine/FanTypes.h"
#include "Core/Profiles/FanProfile.h"
#include "Core/Sensors/SensorTypes.h"

#include <QObject>
#include <QString>
#include <QVector>
#include <optional>

namespace mbfcc::core {

/**
 * @brief Manages local JSON persistence and hardware-compatibility validation of fan profiles.
 */
class ProfileManager : public QObject {
    Q_OBJECT
public:
    explicit ProfileManager(const QString& storagePath = QString(), QObject* parent = nullptr);

    void setStoragePath(const QString& path);
    QString storagePath() const { return m_storagePath; }

    bool load();
    bool save() const;

    const QVector<FanProfile>& profiles() const { return m_profiles; }
    std::optional<FanProfile> findById(const QString& id) const;

    void upsertProfile(const FanProfile& profile);
    bool removeProfile(const QString& id);

    /**
     * @brief Validates a profile against currently detected sensors and fans before applying.
     */
    static bool validateForHardware(
        const FanProfile& profile,
        const QVector<FanInfo>& fans,
        const QVector<SensorReading>& sensors,
        QString* errorOut = nullptr);

    static QVector<FanProfile> defaultBuiltInProfiles();

signals:
    void profilesChanged();

private:
    QString m_storagePath;
    QVector<FanProfile> m_profiles;
};

} // namespace mbfcc::core
