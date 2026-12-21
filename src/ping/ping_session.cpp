#include "ping_session.h"

#include "ping_log_model.h"

#include <QDateTime>
#include <QFileInfo>
#include <QDir>
#include <QProcessEnvironment>
#include <QRegularExpression>
#include <QUuid>

PingSession::PingSession(const QString &logsDirectory, QObject *parent)
    : QObject(parent)
    , m_loggerModel(new PingLogModel(this))
    , m_logsDirectory(logsDirectory)
{
    m_pingProcess.setProcessChannelMode(QProcess::SeparateChannels);

    m_lossTimeoutTimer.setSingleShot(true);
    connect(&m_lossTimeoutTimer, &QTimer::timeout,
            this, &PingSession::checkNetworkLossTimeout);

    connect(&m_pingProcess, &QProcess::readyReadStandardOutput,
            this, &PingSession::readPingOutput);
    connect(&m_pingProcess, &QProcess::readyReadStandardError,
            this, &PingSession::readPingOutput);

    connect(&m_pingProcess,
            qOverload<int, QProcess::ExitStatus>(&QProcess::finished),
            this,
            [this](int exitCode, QProcess::ExitStatus exitStatus) {
        readPingOutput();
        if (!m_stdoutBuffer.isEmpty()) {
            const QString trailingLine =
                QString::fromUtf8(m_stdoutBuffer).trimmed();
            if (!trailingLine.isEmpty()) {
                writeToLog(QStringLiteral("PING"), trailingLine);
                processOutputLine(trailingLine);
            }
            m_stdoutBuffer.clear();
        }

        m_lossTimeoutTimer.stop();
        emit statusChanged(false);

        if (!m_userStopped &&
            (exitCode != 0 || exitStatus == QProcess::CrashExit)) {
            QString error = QString::fromLocal8Bit(m_stderrBuffer).trimmed();
            if (error.isEmpty()) {
                error = QString::fromLocal8Bit(
                    m_pingProcess.readAllStandardError()).trimmed();
            }
            m_stderrBuffer.clear();
            if (error.isEmpty()) {
                error = QStringLiteral(
                    "Ping process exited unexpectedly (code %1).").arg(exitCode);
            }

            writeToLog(
                QStringLiteral("SYSTEM_ERROR"),
                QStringLiteral("Ping process failed: %1").arg(error));
            emit processError(error);
        }
    });

    connect(&m_pingProcess, &QProcess::errorOccurred, this,
            [this](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart) {
            return;
        }

        m_lossTimeoutTimer.stop();
        const QString message = m_pingProcess.errorString();
        writeToLog(
            QStringLiteral("SYSTEM_ERROR"),
            QStringLiteral("Could not start ping: %1").arg(message));
        emit statusChanged(false);
        emit processError(message);
    });

    QDir().mkpath(m_logsDirectory);
    const QString uniqueId =
        QUuid::createUuid().toString(QUuid::WithoutBraces).left(8);
    const QString logPath =
        QStringLiteral("%1/ping_tab_%2.log").arg(m_logsDirectory, uniqueId);

    m_logFile.setFileName(logPath);
    if (m_logFile.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate)) {
        writeToLog(QStringLiteral("SYSTEM"),
                   QStringLiteral("New ping tab session initialized."));
    }

    connect(this, &PingSession::logStarted,
            m_loggerModel, &PingLogModel::sessionStarted);
    connect(this, &PingSession::logStopped,
            m_loggerModel, &PingLogModel::sessionStopped);
    connect(this, &PingSession::logSuccessReceived,
            m_loggerModel, &PingLogModel::recordSuccess);
    connect(this, &PingSession::logLossDetected,
            m_loggerModel, &PingLogModel::recordLoss);
    connect(this, &PingSession::logInternalTimerTriggered,
            m_loggerModel, &PingLogModel::recordInternalTimeout);
}

PingSession::~PingSession()
{
    m_lossTimeoutTimer.stop();
    QObject::disconnect(&m_pingProcess, nullptr, this, nullptr);

    if (m_pingProcess.state() != QProcess::NotRunning) {
        m_pingProcess.kill();
        m_pingProcess.waitForFinished(1000);
    }

    if (m_logFile.isOpen()) {
        writeToLog(QStringLiteral("SYSTEM"),
                   QStringLiteral("Ping tab session closed."));
        m_logFile.close();
    }
}

QString PingSession::targetHost() const
{
    return m_currentActiveHost;
}

QString PingSession::currentLogFileName() const
{
    return QFileInfo(m_logFile.fileName()).fileName();
}

QString PingSession::absoluteLogFilePath() const
{
    return m_logFile.fileName();
}

bool PingSession::isRunning() const
{
    return m_pingProcess.state() == QProcess::Running ||
           m_pingProcess.state() == QProcess::Starting;
}

PingLogModel *PingSession::loggerModel() const
{
    return m_loggerModel;
}

bool PingSession::start(const QString &target)
{
    const QString normalizedTarget = target.trimmed();
    if (normalizedTarget.isEmpty() || isRunning()) {
        return false;
    }

    m_currentActiveHost = normalizedTarget;
    m_userStopped = false;
    m_sentPackets = 0;
    m_lostPackets = 0;
    m_totalRtt = 0.0;
    m_wasConnected = true;
    m_lastErrorType = QStringLiteral("Request timeout");
    m_isConnectionLost = false;
    m_stdoutBuffer.clear();
    m_stderrBuffer.clear();

    writeToLog(
        QStringLiteral("SYSTEM"),
        QStringLiteral("Monitoring started for target: %1").arg(m_currentActiveHost));
    emit logStarted(m_currentActiveHost);
    emit statusChanged(true);

    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    environment.insert(QStringLiteral("LC_ALL"), QStringLiteral("C"));
    environment.insert(QStringLiteral("LANG"), QStringLiteral("C"));
    m_pingProcess.setProcessEnvironment(environment);

    m_lossTimeoutTimer.start(5000);
    m_pingProcess.start(QStringLiteral("ping"), {normalizedTarget});
    return true;
}

void PingSession::stop()
{
    if (!isRunning()) {
        return;
    }

    m_userStopped = true;
    m_lossTimeoutTimer.stop();

    emit logStopped();
    writeToLog(QStringLiteral("SYSTEM"),
               QStringLiteral("Monitoring paused by user."));

    m_pingProcess.terminate();
    QTimer::singleShot(750, this, [this]() {
        if (m_pingProcess.state() != QProcess::NotRunning) {
            m_pingProcess.kill();
        }
    });
}

void PingSession::clearRawLog()
{
    if (!m_logFile.isOpen()) {
        return;
    }

    m_logFile.close();
    if (m_logFile.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate)) {
        writeToLog(QStringLiteral("SYSTEM"),
                   QStringLiteral("Log cleared by user. Resuming session..."));
    }
}

void PingSession::readPingOutput()
{
    m_stdoutBuffer += m_pingProcess.readAllStandardOutput();

    const QByteArray standardError = m_pingProcess.readAllStandardError();
    if (!standardError.isEmpty()) {
        m_stderrBuffer += standardError;
        const QString errorText = QString::fromLocal8Bit(standardError).trimmed();
        if (!errorText.isEmpty()) {
            for (const QString &line : errorText.split('\n')) {
                if (!line.trimmed().isEmpty()) {
                    writeToLog(QStringLiteral("PING_STDERR"), line.trimmed());
                }
            }
        }
    }

    int newlineIndex = -1;
    while ((newlineIndex = m_stdoutBuffer.indexOf('\n')) >= 0) {
        const QByteArray line = m_stdoutBuffer.left(newlineIndex);
        m_stdoutBuffer.remove(0, newlineIndex + 1);

        const QString text = QString::fromUtf8(line).trimmed();
        if (!text.isEmpty()) {
            writeToLog(QStringLiteral("PING"), text);
            processOutputLine(text);
        }
    }
}

void PingSession::processOutputLine(const QString &line)
{
    static const QRegularExpression rttRegex(
        QStringLiteral("time=([0-9]+(?:\\.[0-9]+)?)"));
    static const QRegularExpression lossRegex(
        QStringLiteral("timeout|unreachable|failed"),
        QRegularExpression::CaseInsensitiveOption);

    const QRegularExpressionMatch rttMatch = rttRegex.match(line);
    if (rttMatch.hasMatch()) {
        m_lossTimeoutTimer.start(5000);

        ++m_sentPackets;
        const double currentRtt = rttMatch.captured(1).toDouble();
        m_totalRtt += currentRtt;
        const double averageRtt = m_totalRtt / m_sentPackets;

        if (m_isConnectionLost) {
            writeToLog(
                QStringLiteral("APP_INFO"),
                QStringLiteral(
                    "Connection restored. First successful response RTT: %1 ms")
                    .arg(currentRtt));
            m_isConnectionLost = false;
        }

        m_wasConnected = true;
        emit replyReceived(currentRtt, averageRtt);
        emit logSuccessReceived(currentRtt);
        return;
    }

    if (lossRegex.match(line).hasMatch()) {
        m_isConnectionLost = true;
        ++m_lostPackets;
        emit packetLossReceived(m_lostPackets);

        if (line.contains(QStringLiteral("unreachable"),
                          Qt::CaseInsensitive)) {
            m_lastErrorType = QStringLiteral("Unreachable");
        } else {
            m_lastErrorType = QStringLiteral("Timeout");
        }

        emit logLossDetected(m_lastErrorType);
    }
}

void PingSession::checkNetworkLossTimeout()
{
    if (!m_wasConnected || !isRunning()) {
        return;
    }

    m_wasConnected = false;
    const bool alreadyReportedByPing = m_isConnectionLost;
    m_isConnectionLost = true;

    // Packet-level timeouts are already counted by processOutputLine().
    // The timer only adds a synthetic loss when ping produced no loss event.
    if (!alreadyReportedByPing) {
        ++m_lostPackets;
        emit packetLossReceived(m_lostPackets);
    }

    writeToLog(
        QStringLiteral("APP_ALERT"),
        QStringLiteral(
            "Connection lost detected by internal application timer (no response for 5000ms)."));
    emit logInternalTimerTriggered();
    emit networkLossDetected(m_currentActiveHost, m_lastErrorType);
}

void PingSession::writeToLog(const QString &category, const QString &message)
{
    if (!m_logFile.isOpen()) {
        return;
    }

    const QString timestamp =
        QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss.zzz"));
    const QString logLine =
        QStringLiteral("[%1] [%2] %3\n").arg(timestamp, category, message);

    m_logFile.write(logLine.toUtf8());
    m_logFile.flush();
}
