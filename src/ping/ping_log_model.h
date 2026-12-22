#pragma once

#include <QAbstractListModel>
#include <QColor>
#include <QString>
#include <QVector>

class PingLogModel final : public QAbstractListModel {
    Q_OBJECT

public:
    explicit PingLogModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;

public slots:
    void sessionStarted(const QString &host);
    void sessionStopped();
    void recordSuccess(double rtt);
    void recordLoss(const QString &errorType);
    void recordInternalTimeout();

private:
    enum class LastEntryType {
        None,
        Statistics,
        SystemError,
        TimerAlert,
        ConnectionRestored
    };

    struct Entry {
        QString text;
        QColor color;
    };

    QVector<Entry> m_entries;
    LastEntryType m_lastType = LastEntryType::None;
    QString m_lastErrorText;

    int m_statPackets = 0;
    double m_statSumRtt = 0.0;
    double m_statMinRtt = -1.0;
    double m_statMaxRtt = 0.0;
    double m_lastRtt = 0.0;
    int m_errorSpamCount = 0;

    void appendEntry(const QString &text, const QColor &color);
    void updateLastEntry(const QString &text);
    void resetStatistics();
};
