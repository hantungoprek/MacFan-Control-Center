#include "Core/Profiles/ProfileManager.h"
#include "Core/FanCurve/FanCurveEngine.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>

namespace mbfcc::core {

namespace {

QString modeToJson(FanControlMode mode)
{
    switch (mode) {
    case FanControlMode::SystemAuto: return QStringLiteral("system_auto");
    case FanControlMode::ManualRpm: return QStringLiteral("manual_rpm");
    case FanControlMode::AutoCurve: return QStringLiteral("auto_curve");
    case FanControlMode::CriticalOverride: return QStringLiteral("critical_override");
    case FanControlMode::ReadOnly: return QStringLiteral("read_only");
    }
    return QStringLiteral("system_auto");
}

FanControlMode modeFromJson(const QString& str)
{
    if (str == QStringLiteral("manual_rpm")) return FanControlMode::ManualRpm;
    if (str == QStringLiteral("auto_curve")) return FanControlMode::AutoCurve;
    if (str == QStringLiteral("read_only")) return FanControlMode::ReadOnly;
    return FanControlMode::SystemAuto;
}

} // namespace

ProfileManager::ProfileManager(const QString& storagePath, QObject* parent)
    : QObject(parent)
{
    if (storagePath.isEmpty()) {
        const QString appData = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
        m_storagePath = QDir(appData).filePath(QStringLiteral("profiles.json"));
    } else {
        m_storagePath = storagePath;
    }
    m_profiles = defaultBuiltInProfiles();
}

void ProfileManager::setStoragePath(const QString& path)
{
    m_storagePath = path;
}

bool ProfileManager::load()
{
    QFile file(m_storagePath);
    if (!file.exists()) {
        m_profiles = defaultBuiltInProfiles();
        emit profilesChanged();
        return true;
    }
    if (!file.open(QIODevice::ReadOnly)) {
        return false;
    }

    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    if (!doc.isObject()) {
        return false;
    }

    const QJsonArray arr = doc.object().value(QStringLiteral("profiles")).toArray();
    QVector<FanProfile> loaded;
    for (const QJsonValue& val : arr) {
        const QJsonObject obj = val.toObject();
        FanProfile p;
        p.id = obj.value(QStringLiteral("id")).toString();
        p.name = obj.value(QStringLiteral("name")).toString();
        p.description = obj.value(QStringLiteral("description")).toString();
        p.defaultMode = modeFromJson(obj.value(QStringLiteral("defaultMode")).toString());
        p.builtIn = obj.value(QStringLiteral("builtIn")).toBool(false);

        const QJsonObject manualObj = obj.value(QStringLiteral("manualTargets")).toObject();
        for (auto it = manualObj.begin(); it != manualObj.end(); ++it) {
            p.manualTargetsByFan.insert(it.key(), it.value().toInt());
        }

        const QJsonArray curvesArr = obj.value(QStringLiteral("curves")).toArray();
        for (const QJsonValue& cVal : curvesArr) {
            const QJsonObject cObj = cVal.toObject();
            FanCurveConfig cfg;
            cfg.fanId = cObj.value(QStringLiteral("fanId")).toString();
            cfg.sensorId = cObj.value(QStringLiteral("sensorId")).toString();
            cfg.hysteresisC = cObj.value(QStringLiteral("hysteresisC")).toDouble(3.0);
            cfg.maxRampStepRpm = cObj.value(QStringLiteral("maxRampStepRpm")).toInt(250);

            const QJsonArray ptsArr = cObj.value(QStringLiteral("points")).toArray();
            for (const QJsonValue& ptVal : ptsArr) {
                const QJsonObject ptObj = ptVal.toObject();
                FanCurvePoint pt;
                pt.temperatureC = ptObj.value(QStringLiteral("tempC")).toDouble();
                pt.targetRpm = ptObj.value(QStringLiteral("rpm")).toInt();
                cfg.points.append(pt);
            }
            p.curves.append(cfg);
        }

        if (!p.id.isEmpty() && !p.name.isEmpty()) {
            loaded.append(p);
        }
    }

    if (loaded.isEmpty()) {
        loaded = defaultBuiltInProfiles();
    }
    m_profiles = loaded;
    emit profilesChanged();
    return true;
}

bool ProfileManager::save() const
{
    QFileInfo info(m_storagePath);
    QDir().mkpath(info.absolutePath());

    QJsonArray arr;
    for (const auto& p : m_profiles) {
        QJsonObject obj;
        obj.insert(QStringLiteral("id"), p.id);
        obj.insert(QStringLiteral("name"), p.name);
        obj.insert(QStringLiteral("description"), p.description);
        obj.insert(QStringLiteral("defaultMode"), modeToJson(p.defaultMode));
        obj.insert(QStringLiteral("builtIn"), p.builtIn);

        QJsonObject manualObj;
        for (auto it = p.manualTargetsByFan.cbegin(); it != p.manualTargetsByFan.cend(); ++it) {
            manualObj.insert(it.key(), it.value());
        }
        obj.insert(QStringLiteral("manualTargets"), manualObj);

        QJsonArray curvesArr;
        for (const auto& c : p.curves) {
            QJsonObject cObj;
            cObj.insert(QStringLiteral("fanId"), c.fanId);
            cObj.insert(QStringLiteral("sensorId"), c.sensorId);
            cObj.insert(QStringLiteral("hysteresisC"), c.hysteresisC);
            cObj.insert(QStringLiteral("maxRampStepRpm"), c.maxRampStepRpm);

            QJsonArray ptsArr;
            for (const auto& pt : c.points) {
                QJsonObject ptObj;
                ptObj.insert(QStringLiteral("tempC"), pt.temperatureC);
                ptObj.insert(QStringLiteral("rpm"), pt.targetRpm);
                ptsArr.append(ptObj);
            }
            cObj.insert(QStringLiteral("points"), ptsArr);
            curvesArr.append(cObj);
        }
        obj.insert(QStringLiteral("curves"), curvesArr);
        arr.append(obj);
    }

    QJsonObject root;
    root.insert(QStringLiteral("version"), 1);
    root.insert(QStringLiteral("profiles"), arr);

    QFile file(m_storagePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return false;
    }
    file.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    return true;
}

std::optional<FanProfile> ProfileManager::findById(const QString& id) const
{
    for (const auto& p : m_profiles) {
        if (p.id == id) {
            return p;
        }
    }
    return std::nullopt;
}

void ProfileManager::upsertProfile(const FanProfile& profile)
{
    for (int i = 0; i < m_profiles.size(); ++i) {
        if (m_profiles[i].id == profile.id) {
            m_profiles[i] = profile;
            emit profilesChanged();
            return;
        }
    }
    m_profiles.append(profile);
    emit profilesChanged();
}

bool ProfileManager::removeProfile(const QString& id)
{
    for (int i = 0; i < m_profiles.size(); ++i) {
        if (m_profiles[i].id == id && !m_profiles[i].builtIn) {
            m_profiles.removeAt(i);
            emit profilesChanged();
            return true;
        }
    }
    return false;
}

bool ProfileManager::validateForHardware(
    const FanProfile& profile,
    const QVector<FanInfo>& fans,
    const QVector<SensorReading>& sensors,
    QString* errorOut)
{
    if (profile.defaultMode == FanControlMode::SystemAuto || profile.defaultMode == FanControlMode::ReadOnly) {
        return true;
    }

    auto findFan = [&fans](const QString& fanId) -> std::optional<FanInfo> {
        for (const auto& f : fans) {
            if (f.id == fanId) return f;
        }
        return std::nullopt;
    };

    auto hasSensor = [&sensors](const QString& sensorId) -> bool {
        for (const auto& s : sensors) {
            if (s.id == sensorId && s.valid) return true;
        }
        return false;
    };

    for (auto it = profile.manualTargetsByFan.cbegin(); it != profile.manualTargetsByFan.cend(); ++it) {
        const auto fanOpt = findFan(it.key());
        if (!fanOpt.has_value()) {
            if (errorOut) *errorOut = QStringLiteral("Profile references unknown fan: %1").arg(it.key());
            return false;
        }
        if (it.value() < fanOpt->minRpm || it.value() > fanOpt->maxRpm) {
            if (errorOut) {
                *errorOut = QStringLiteral("Manual RPM %1 for %2 is outside [%3, %4].")
                                .arg(it.value())
                                .arg(fanOpt->name)
                                .arg(fanOpt->minRpm)
                                .arg(fanOpt->maxRpm);
            }
            return false;
        }
    }

    for (const auto& curve : profile.curves) {
        const auto fanOpt = findFan(curve.fanId);
        if (!fanOpt.has_value()) {
            if (errorOut) *errorOut = QStringLiteral("Curve references unknown fan: %1").arg(curve.fanId);
            return false;
        }
        if (!hasSensor(curve.sensorId)) {
            if (errorOut) *errorOut = QStringLiteral("Curve references unavailable sensor: %1").arg(curve.sensorId);
            return false;
        }
        if (!FanCurveEngine::validateCurve(curve, fanOpt->minRpm, fanOpt->maxRpm, errorOut)) {
            return false;
        }
    }

    return true;
}

QVector<FanProfile> ProfileManager::defaultBuiltInProfiles()
{
    FanProfile autoProfile;
    autoProfile.id = QStringLiteral("system_auto");
    autoProfile.name = QStringLiteral("System Automatic");
    autoProfile.description = QStringLiteral("Restores Apple SMC / system firmware automatic fan management.");
    autoProfile.defaultMode = FanControlMode::SystemAuto;
    autoProfile.builtIn = true;

    FanProfile conservativeCurve;
    conservativeCurve.id = QStringLiteral("conservative_cool");
    conservativeCurve.name = QStringLiteral("Conservative Cooling");
    conservativeCurve.description = QStringLiteral("Balanced curve tied to CPU Proximity with 3°C hysteresis.");
    conservativeCurve.defaultMode = FanControlMode::AutoCurve;
    conservativeCurve.builtIn = true;
    conservativeCurve.curves = {
        FanCurveEngine::conservativeDefault(QStringLiteral("fan0"), QStringLiteral("TC0P"), 2160, 5920),
        FanCurveEngine::conservativeDefault(QStringLiteral("fan1"), QStringLiteral("TC0P"), 2000, 5480),
    };

    return {autoProfile, conservativeCurve};
}

} // namespace mbfcc::core
