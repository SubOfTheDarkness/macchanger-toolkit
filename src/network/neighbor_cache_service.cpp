#include "neighbor_cache_service.h"

NeighborCacheService::NeighborCacheService(QObject *parent)
    : QObject(parent)
{
}

bool NeighborCacheService::isBusy() const
{
    return m_task != nullptr;
}

bool NeighborCacheService::flushIpv4(const QString &interfaceName,
                                      QString *errorMessage)
{
    const QString interface = interfaceName.trimmed();
    if (m_task) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("A neighbor-cache operation is already running.");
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

    auto *task = new CommandTask(
        QStringLiteral("pkexec"),
        {QStringLiteral("ip"),
         QStringLiteral("-4"),
         QStringLiteral("neigh"),
         QStringLiteral("flush"),
         QStringLiteral("dev"),
         interface},
        15000,
        this);
    m_task = task;

    connect(task, &CommandTask::finished, this,
            [this, task, interface](const CommandResult &result) {
        if (m_task == task) {
            m_task = nullptr;
        }

        emit finished(interface, result);
        task->deleteLater();
    });

    task->start();
    return true;
}

void NeighborCacheService::cancel()
{
    if (m_task) {
        m_task->cancel();
    }
}
