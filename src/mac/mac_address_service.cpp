#include "mac_address_service.h"

#include <QRegularExpression>

MacAddressService::MacAddressService(QObject *parent)
    : QObject(parent)
{
}

bool MacAddressService::isBusy() const
{
    return m_task != nullptr;
}

bool MacAddressService::isValidMac(const QString &macAddress)
{
    static const QRegularExpression macRegex(
        QStringLiteral("^([0-9A-Fa-f]{2}:){5}[0-9A-Fa-f]{2}$"));
    return macRegex.match(macAddress.trimmed()).hasMatch();
}

bool MacAddressService::apply(const QString &interfaceName,
                              const QString &macAddress,
                              QString *errorMessage)
{
    const QString interface = interfaceName.trimmed();
    const QString mac = macAddress.trimmed().toUpper();

    if (m_task) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("A MAC address change is already running.");
        }
        return false;
    }

    if (interface.isEmpty() || interface.contains('/') ||
        interface.contains('\n') || interface.contains('\r')) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("The selected interface name is invalid.");
        }
        return false;
    }

    if (!isValidMac(mac)) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("The MAC address is not valid.");
        }
        return false;
    }

    // Keep the command string constant. Interface and MAC are passed as
    // positional arguments, so neither value is interpreted by the shell.
    const QString script = QStringLiteral(
        "ip link set dev \"$1\" down || exit $?\n"
        "ip link set dev \"$1\" address \"$2\"\n"
        "address_status=$?\n"
        "ip link set dev \"$1\" up\n"
        "up_status=$?\n"
        "[ \"$address_status\" -eq 0 ] || exit \"$address_status\"\n"
        "exit \"$up_status\"");

    const QStringList arguments{
        QStringLiteral("sh"),
        QStringLiteral("-c"),
        script,
        QStringLiteral("macchanger-toolkit"),
        interface,
        mac
    };

    auto *task = new CommandTask(QStringLiteral("pkexec"), arguments, 30000, this);
    m_task = task;

    connect(task, &CommandTask::finished, this,
            [this, task, interface, mac](const CommandResult &result) {
        if (m_task == task) {
            m_task = nullptr;
        }

        emit finished(interface, mac, result);
        task->deleteLater();
    });

    task->start();
    return true;
}

void MacAddressService::cancel()
{
    if (m_task) {
        m_task->cancel();
    }
}
