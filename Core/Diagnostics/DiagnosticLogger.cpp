#include "Core/Diagnostics/DiagnosticLogger.h"

#include <QMutexLocker>

namespace mbfcc::core {

DiagnosticLogger::DiagnosticLogger(int maxEntries, QObject* parent)
    : QObject(parent)
    , m_maxEntries(qMax(10, maxEntries))
{
    qRegisterMetaType<DiagnosticEntry>("mbfcc::core::DiagnosticEntry");
}

void DiagnosticLogger::log(LogLevel level, const QString& category, const QString& message)
{
    DiagnosticEntry entry;
    entry.timestamp = QDateTime::currentDateTime();
    entry.level = level;
    entry.category = category;
    entry.message = message;

    {
        QMutexLocker locker(&m_mutex);
        if (m_entries.size() >= m_maxEntries) {
            m_entries.removeFirst();
        }
        m_entries.append(entry);
    }

    emit entryAdded(entry);
}

void DiagnosticLogger::info(const QString& category, const QString& message)
{
    log(LogLevel::Info, category, message);
}

void DiagnosticLogger::warning(const QString& category, const QString& message)
{
    log(LogLevel::Warning, category, message);
}

void DiagnosticLogger::error(const QString& category, const QString& message)
{
    log(LogLevel::Error, category, message);
}

void DiagnosticLogger::critical(const QString& category, const QString& message)
{
    log(LogLevel::Critical, category, message);
}

QVector<DiagnosticEntry> DiagnosticLogger::entries() const
{
    QMutexLocker locker(&m_mutex);
    return m_entries;
}

void DiagnosticLogger::clear()
{
    {
        QMutexLocker locker(&m_mutex);
        m_entries.clear();
    }
    emit cleared();
}

QString DiagnosticLogger::levelToString(LogLevel level)
{
    switch (level) {
    case LogLevel::Debug:
        return QStringLiteral("DEBUG");
    case LogLevel::Info:
        return QStringLiteral("INFO");
    case LogLevel::Warning:
        return QStringLiteral("WARN");
    case LogLevel::Error:
        return QStringLiteral("ERROR");
    case LogLevel::Critical:
        return QStringLiteral("CRIT");
    }
    return QStringLiteral("INFO");
}

} // namespace mbfcc::core
