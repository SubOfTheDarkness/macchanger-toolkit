#include "ping_log_model.h"

PingLogModel::PingLogModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

int PingLogModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_entries.size();
}

QVariant PingLogModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_entries.size()) {
        return {};
    }

    const Entry &entry = m_entries.at(index.row());
    if (role == Qt::DisplayRole) {
        return entry.text;
    }
    if (role == Qt::ForegroundRole) {
        return entry.color;
    }

    return {};
}

void PingLogModel::appendEntry(const QString &text, const QColor &color)
{
    const int row = m_entries.size();
    beginInsertRows(QModelIndex(), row, row);
    m_entries.append({text, color});
    endInsertRows();
}

void PingLogModel::updateLastEntry(const QString &text)
{
    if (m_entries.isEmpty()) {
        return;
    }

    m_entries.last().text = text;
    const QModelIndex last = index(m_entries.size() - 1, 0);
    emit dataChanged(last, last, {Qt::DisplayRole});
}

void PingLogModel::resetStatistics()
{
    m_statPackets = 0;
    m_statSumRtt = 0.0;
    m_statMinRtt = -1.0;
    m_statMaxRtt = 0.0;
    m_lastRtt = 0.0;
}

void PingLogModel::sessionStarted(const QString &host)
{
    resetStatistics();
    appendEntry(
        QString("▶️ [SYSTEM] Monitoring session started: %1").arg(host),
        QColor("#00C3FF"));
    m_lastType = LastEntryType::None;
    m_lastErrorText.clear();
    m_errorSpamCount = 0;
}

void PingLogModel::sessionStopped()
{
    resetStatistics();
    appendEntry(
        QStringLiteral("⏸️ [SYSTEM] Monitoring paused by user."),
        QColor("#888888"));
    m_lastType = LastEntryType::None;
    m_lastErrorText.clear();
    m_errorSpamCount = 0;
}

void PingLogModel::recordSuccess(double rtt)
{
    if (m_lastType == LastEntryType::SystemError ||
        m_lastType == LastEntryType::TimerAlert) {
        appendEntry(QStringLiteral("✅ Connection restored"), QColor("#28a745"));
        m_lastType = LastEntryType::ConnectionRestored;
        resetStatistics();
    }

    ++m_statPackets;
    m_statSumRtt += rtt;
    m_lastRtt = rtt;

    if (m_statMinRtt < 0.0 || rtt < m_statMinRtt) {
        m_statMinRtt = rtt;
    }
    if (rtt > m_statMaxRtt) {
        m_statMaxRtt = rtt;
    }

    const double average = m_statSumRtt / m_statPackets;
    const QString text =
        QString("📊 %1 packets, Last: %2 ms, Avg: %3 ms, Max: %4 ms, Min: %5 ms")
            .arg(m_statPackets)
            .arg(m_lastRtt, 0, 'f', 1)
            .arg(average, 0, 'f', 1)
            .arg(m_statMaxRtt, 0, 'f', 1)
            .arg(m_statMinRtt, 0, 'f', 1);

    if (m_lastType == LastEntryType::Statistics) {
        updateLastEntry(text);
    } else {
        appendEntry(text, QColor("#ffffff"));
        m_lastType = LastEntryType::Statistics;
    }
}

void PingLogModel::recordLoss(const QString &errorType)
{
    const QString shortError =
        QString("Request %1").arg(errorType.toLower());

    if (m_lastType == LastEntryType::SystemError &&
        m_lastErrorText == shortError) {
        ++m_errorSpamCount;
        updateLastEntry(
            QString("❌ %1 (x%2)").arg(shortError).arg(m_errorSpamCount));
        return;
    }

    m_errorSpamCount = 1;
    m_lastErrorText = shortError;
    appendEntry(
        QString("❌ %1 (x1)").arg(shortError),
        QColor("#ff4f4f"));
    m_lastType = LastEntryType::SystemError;
}

void PingLogModel::recordInternalTimeout()
{
    appendEntry(
        QStringLiteral("⚠️ Connection Loss - Timer 5s"),
        QColor("#ff9f43"));
    m_lastType = LastEntryType::TimerAlert;
}
