#pragma once

#include <QByteArray>
#include <QMetaType>
#include <QObject>
#include <QProcess>
#include <QString>
#include <QStringList>
#include <QTimer>

struct CommandResult {
    int exitCode = -1;
    QProcess::ExitStatus exitStatus = QProcess::NormalExit;
    QProcess::ProcessError processError = QProcess::UnknownError;
    QByteArray standardOutput;
    QByteArray standardError;
    QString errorString;
    bool timedOut = false;
    bool cancelled = false;

    bool success() const;
};

Q_DECLARE_METATYPE(CommandResult)

// Runs one external command without blocking the GUI thread. The task owns its
// QProcess and reports a single terminal result, including timeout/cancellation.
class CommandTask final : public QObject {
    Q_OBJECT

public:
    explicit CommandTask(QString program,
                         QStringList arguments,
                         int timeoutMs = 15000,
                         QObject *parent = nullptr);
    ~CommandTask() override;

    void start();
    void cancel();

signals:
    void finished(const CommandResult &result);

private:
    void handleTimeout();
    void handleKillTimeout();
    void complete();

    QString m_program;
    QStringList m_arguments;
    int m_timeoutMs = 0;

    QProcess m_process;
    QTimer m_timeoutTimer;
    QTimer m_killTimer;
    CommandResult m_result;
    bool m_started = false;
    bool m_completed = false;
};
