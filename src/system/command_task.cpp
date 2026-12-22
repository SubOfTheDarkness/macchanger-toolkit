#include "command_task.h"

#include <utility>

CommandTask::CommandTask(QString program,
                         QStringList arguments,
                         int timeoutMs,
                         QObject *parent)
    : QObject(parent)
    , m_program(std::move(program))
    , m_arguments(std::move(arguments))
    , m_timeoutMs(timeoutMs)
{
    m_process.setProcessChannelMode(QProcess::SeparateChannels);

    m_timeoutTimer.setSingleShot(true);
    m_killTimer.setSingleShot(true);

    connect(&m_process, &QProcess::readyReadStandardOutput, this, [this]() {
        m_result.standardOutput += m_process.readAllStandardOutput();
    });
    connect(&m_process, &QProcess::readyReadStandardError, this, [this]() {
        m_result.standardError += m_process.readAllStandardError();
    });

    connect(&m_process,
            qOverload<int, QProcess::ExitStatus>(&QProcess::finished),
            this,
            [this](int exitCode, QProcess::ExitStatus exitStatus) {
                m_result.exitCode = exitCode;
                m_result.exitStatus = exitStatus;
                if (exitStatus == QProcess::CrashExit &&
                    m_result.processError == QProcess::UnknownError) {
                    m_result.processError = QProcess::Crashed;
                }
                complete();
            });

    connect(&m_process, &QProcess::errorOccurred, this,
            [this](QProcess::ProcessError error) {
                m_result.processError = error;
                if (error == QProcess::FailedToStart) {
                    m_result.errorString = m_process.errorString();
                    complete();
                }
            });

    connect(&m_timeoutTimer, &QTimer::timeout,
            this, &CommandTask::handleTimeout);
    connect(&m_killTimer, &QTimer::timeout,
            this, &CommandTask::handleKillTimeout);
}

CommandTask::~CommandTask()
{
    m_timeoutTimer.stop();
    m_killTimer.stop();

    // Do not emit finished while the owning window is tearing down its UI.
    QObject::disconnect(&m_process, nullptr, this, nullptr);

    if (m_process.state() != QProcess::NotRunning) {
        m_process.kill();
        m_process.waitForFinished(1000);
    }
}

bool CommandResult::success() const
{
    return !timedOut &&
           !cancelled &&
           processError != QProcess::FailedToStart &&
           exitStatus == QProcess::NormalExit &&
           exitCode == 0;
}

void CommandTask::start()
{
    if (m_started || m_completed) {
        return;
    }

    m_started = true;
    m_process.start(m_program, m_arguments);

    if (m_timeoutMs > 0) {
        m_timeoutTimer.start(m_timeoutMs);
    }
}

void CommandTask::cancel()
{
    if (m_completed || !m_started) {
        return;
    }

    m_result.cancelled = true;
    if (m_result.errorString.isEmpty()) {
        m_result.errorString = QStringLiteral("Process cancelled.");
    }

    if (m_process.state() == QProcess::NotRunning) {
        complete();
        return;
    }

    m_process.terminate();
    m_killTimer.start(750);
}

void CommandTask::handleTimeout()
{
    if (m_completed) {
        return;
    }

    m_result.timedOut = true;
    m_result.errorString =
        QStringLiteral("Command timed out after %1 ms.").arg(m_timeoutMs);

    if (m_process.state() == QProcess::NotRunning) {
        complete();
        return;
    }

    m_process.terminate();
    m_killTimer.start(750);
}

void CommandTask::handleKillTimeout()
{
    if (m_completed) {
        return;
    }

    if (m_process.state() != QProcess::NotRunning) {
        m_process.kill();
    } else {
        complete();
    }
}

void CommandTask::complete()
{
    if (m_completed) {
        return;
    }

    m_completed = true;
    m_timeoutTimer.stop();
    m_killTimer.stop();

    m_result.standardOutput += m_process.readAllStandardOutput();
    m_result.standardError += m_process.readAllStandardError();

    if (m_result.errorString.isEmpty() &&
        m_result.processError != QProcess::UnknownError) {
        m_result.errorString = m_process.errorString();
    }

    emit finished(m_result);
}
