#pragma once

#include <QDateTime>
#include <QMutex>
#include <QObject>
#include <QString>
#include <QVector>

namespace mbfcc::core {

enum class LogLevel {
    Debug,
    Info,
    Warning,
    Error,
    Critical
};

struct DiagnosticEntry {
    QDateTime timestamp;
    LogLevel level = LogLevel::Info;
    QString category;
    QString message;
};

/**
 * @brief Thread-safe in-memory ring-buffer logger for diagnostics UI and CLI.
 */
class DiagnosticLogger : public QObject {
    Q_OBJECT
public:
    explicit DiagnosticLogger(int maxEntries = 500, QObject* parent = nullptr);

    void log(LogLevel level, const QString& category, const QString& message);
    void info(const QString& category, const QString& message);
    void warning(const QString& category, const QString& message);
    void error(const QString& category, const QString& message);
    void critical(const QString& category, const QString& message);

    QVector<DiagnosticEntry> entries() const;
    void clear();

    static QString levelToString(LogLevel level);

signals:
    void entryAdded(const mbfcc::core::DiagnosticEntry& entry);
    void cleared();

private:
    mutable QMutex m_mutex;
    int m_maxEntries = 500;
    QVector<DiagnosticEntry> m_entries;
};

} // namespace mbfcc::core

Q_DECLARE_METATYPE(mbfcc::core::DiagnosticEntry)
