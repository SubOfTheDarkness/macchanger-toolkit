#pragma once

#include <QObject>
#include <QString>

#include "system/command_task.h"

class MacAddressService final : public QObject {
    Q_OBJECT

public:
    explicit MacAddressService(QObject *parent = nullptr);

    bool isBusy() const;
    bool apply(const QString &interfaceName,
               const QString &macAddress,
               QString *errorMessage = nullptr);
    void cancel();

    static bool isValidMac(const QString &macAddress);

signals:
    void finished(const QString &interfaceName,
                  const QString &macAddress,
                  const CommandResult &result);

private:
    CommandTask *m_task = nullptr;
};
