#include "interface_service.h"

#include "system/command_task.h"

#include <QRegularExpression>

InterfaceService::InterfaceService(QObject *parent)
    : QObject(parent)
{
}

void InterfaceService::refreshInterfaces()
{
    if (m_listTask) {
        CommandTask *previousTask = m_listTask;
        m_listTask = nullptr;
        QObject::disconnect(previousTask, nullptr, this, nullptr);
        previousTask->cancel();
        previousTask->deleteLater();
    }

    auto *task = new CommandTask(
        QStringLiteral("ip"),
        {QStringLiteral("-o"), QStringLiteral("link"), QStringLiteral("show")},
        5000,
        this);
    m_listTask = task;

    connect(task, &CommandTask::finished, this,
            [this, task](const CommandResult &result) {
        const bool isCurrentTask = (m_listTask == task);
        if (isCurrentTask) {
            m_listTask = nullptr;
        }

        if (isCurrentTask) {
            if (!result.success()) {
                QString error = QString::fromLocal8Bit(result.standardError).trimmed();
                if (error.isEmpty()) {
                    error = result.errorString;
                }
                if (error.isEmpty()) {
                    error = QStringLiteral("ip exited with code %1.").arg(result.exitCode);
                }
                emit interfacesReady({}, error);
            } else {
                QStringList interfaces;
                const QString output = QString::fromLocal8Bit(result.standardOutput);

                for (const QString &line : output.split('\n')) {
                    if (line.trimmed().isEmpty()) {
                        continue;
                    }

                    const int firstColon = line.indexOf(':');
                    const int secondColon = line.indexOf(':', firstColon + 1);
                    if (firstColon < 0 || secondColon < 0) {
                        continue;
                    }

                    QString name = line.mid(
                        firstColon + 1,
                        secondColon - firstColon - 1).trimmed();
                    const int peerSuffix = name.indexOf('@');
                    if (peerSuffix >= 0) {
                        name.truncate(peerSuffix);
                    }

                    if (!name.isEmpty() &&
                        name != QStringLiteral("lo") &&
                        !interfaces.contains(name)) {
                        interfaces.append(name);
                    }
                }

                emit interfacesReady(interfaces, {});
            }
        }

        task->deleteLater();
    });

    task->start();
}

void InterfaceService::inspect(const QString &interfaceName)
{
    const QString name = interfaceName.trimmed();
    if (m_inspectTask) {
        CommandTask *previousTask = m_inspectTask;
        m_inspectTask = nullptr;
        QObject::disconnect(previousTask, nullptr, this, nullptr);
        previousTask->cancel();
        previousTask->deleteLater();
    }

    if (name.isEmpty() || name.contains('/') ||
        name.contains('\n') || name.contains('\r')) {
        InterfaceDetails details;
        details.interfaceName = name;
        details.errorString = QStringLiteral("The selected interface name is invalid.");
        emit interfaceInspected(details);
        return;
    }

    // The script is constant; the interface name is passed as $1 rather than
    // interpolated into shell source.
    const QString script = QStringLiteral(
        "ip -d link show dev \"$1\" || exit $?\n"
        "printf '\\n--- IP addresses ---\\n'\n"
        "ip address show dev \"$1\"");

    auto *task = new CommandTask(
        QStringLiteral("sh"),
        {QStringLiteral("-c"), script,
         QStringLiteral("macchanger-toolkit"), name},
        5000,
        this);
    m_inspectTask = task;

    connect(task, &CommandTask::finished, this,
            [this, task, name](const CommandResult &result) {
        const bool isCurrentTask = (m_inspectTask == task);
        if (isCurrentTask) {
            m_inspectTask = nullptr;
        }

        if (isCurrentTask) {
            InterfaceDetails details;
            details.interfaceName = name;
            details.success = result.success();
            details.rawDetails = QString::fromLocal8Bit(result.standardOutput).trimmed();

            if (!details.success) {
                details.errorString =
                    QString::fromLocal8Bit(result.standardError).trimmed();
                if (details.errorString.isEmpty()) {
                    details.errorString = result.errorString;
                }
                if (details.errorString.isEmpty()) {
                    details.errorString =
                        QStringLiteral("ip exited with code %1.").arg(result.exitCode);
                }
            } else {
                static const QRegularExpression currentMacRegex(
                    QStringLiteral("\\blink/ether\\s+(([0-9A-Fa-f]{2}:){5}[0-9A-Fa-f]{2})"));
                static const QRegularExpression permanentMacRegex(
                    QStringLiteral("\\bpermaddr\\s+(([0-9A-Fa-f]{2}:){5}[0-9A-Fa-f]{2})"));
                static const QRegularExpression alternativeNameRegex(
                    QStringLiteral("\\baltname\\s+(\\S+)"));

                const auto currentMatch = currentMacRegex.match(details.rawDetails);
                if (currentMatch.hasMatch()) {
                    details.currentMac = currentMatch.captured(1).toUpper();
                }

                const auto permanentMatch =
                    permanentMacRegex.match(details.rawDetails);
                if (permanentMatch.hasMatch()) {
                    details.permanentMac = permanentMatch.captured(1).toUpper();
                }

                auto names = alternativeNameRegex.globalMatch(details.rawDetails);
                while (names.hasNext()) {
                    const QString alternativeName =
                        names.next().captured(1);
                    if (!details.alternativeNames.contains(alternativeName)) {
                        details.alternativeNames.append(alternativeName);
                    }
                }
            }

            emit interfaceInspected(details);
        }

        task->deleteLater();
    });

    task->start();
}
