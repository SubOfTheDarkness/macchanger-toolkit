#pragma once

#include <QWidget>
#include <QString>

class CommandTask;
class PingLogModel;
class PingSession;

namespace Ui {
    class ping_tab;
}

class PingTab : public QWidget {
    Q_OBJECT

public:
    explicit PingTab(const QString &logsDirectory, QWidget *parent = nullptr);
    ~PingTab() override;

    QString targetHost() const;
    QString currentLogFileName() const;
    QString absoluteLogFilePath() const;
    bool isPingRunning() const;
    PingLogModel *loggerModel() const;

signals:
    void statusChanged(bool isRunning);
    void networkLossDetected(const QString &host, const QString &error);

    void logStarted(const QString &host);
    void logStopped();
    void logSuccessReceived(double rtt);
    void logLossDetected(const QString &errorType);
    void logInternalTimerTriggered();

private slots:
    void togglePing();
    void onOctetChanged(int val);
    void clearCurrentLog();

private:
    Ui::ping_tab *ui;
    PingSession *m_session = nullptr;
    CommandTask *m_gatewayTask = nullptr;

    void autoDetectSystemGateway(bool overwriteCurrent = false);
    void setCurrentPingDanger(bool isDanger);
    QString formatRttValue(double rttMs);
};
