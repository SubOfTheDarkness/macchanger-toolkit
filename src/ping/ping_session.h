#pragma once

#include <QByteArray>
#include <QFile>
#include <QObject>
#include <QProcess>
#include <QString>
#include <QTimer>

class PingLogModel;

class PingSession final : public QObject {
    Q_OBJECT

public:
    explicit PingSession(const QString &logsDirectory,
                         QObject *parent = nullptr);
    ~PingSession() override;

    QString targetHost() const;
    QString currentLogFileName() const;
    QString absoluteLogFilePath() const;
    bool isRunning() const;
    PingLogModel *loggerModel() const;

    bool start(const QString &target);
    void stop();
    void clearRawLog();

signals:
    void statusChanged(bool isRunning);
    void networkLossDetected(const QString &host, const QString &error);
    void logStarted(const QString &host);
    void logStopped();
    void logSuccessReceived(double rtt);
    void logLossDetected(const QString &errorType);
    void logInternalTimerTriggered();

    void replyReceived(double currentRtt, double averageRtt);
    void packetLossReceived(int lostPackets);
    void processError(const QString &message);

private:
    void readPingOutput();
    void processOutputLine(const QString &line);
    void checkNetworkLossTimeout();
    void writeToLog(const QString &category, const QString &message);

    QProcess m_pingProcess;
    QTimer m_lossTimeoutTimer;
    QByteArray m_stdoutBuffer;
    QByteArray m_stderrBuffer;

    PingLogModel *m_loggerModel = nullptr;

    bool m_userStopped = false;
    bool m_wasConnected = true;
    bool m_isConnectionLost = false;

    int m_sentPackets = 0;
    int m_lostPackets = 0;
    double m_totalRtt = 0.0;

    QString m_lastErrorType = QStringLiteral("Request timeout");
    QString m_currentActiveHost;
    QString m_logsDirectory;
    QFile m_logFile;
};
