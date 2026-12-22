#pragma once

#include <QObject>
#include <QString>

#include "system/command_task.h"

class NeighborCacheService final : public QObject {
    Q_OBJECT

public:
    explicit NeighborCacheService(QObject *parent = nullptr);

    bool isBusy() const;
    bool flushIpv4(const QString &interfaceName,
                   QString *errorMessage = nullptr);
    void cancel();

signals:
    void finished(const QString &interfaceName,
                  const CommandResult &result);

private:
    CommandTask *m_task = nullptr;
};
