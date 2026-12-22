#include "notification_service.h"

#include <QSystemTrayIcon>
#include <QTimer>

NotificationService::NotificationService(QSystemTrayIcon *trayIcon,
                                         bool enabled,
                                         QObject *parent)
    : QObject(parent)
    , m_trayIcon(trayIcon)
    , m_enabled(enabled && trayIcon != nullptr)
{
    m_batchTimer = new QTimer(this);
    m_batchTimer->setSingleShot(true);
    connect(m_batchTimer, &QTimer::timeout,
            this, &NotificationService::sendBatchedNotification);

    m_spamLockTimer = new QTimer(this);
    m_spamLockTimer->setSingleShot(true);
    connect(m_spamLockTimer, &QTimer::timeout,
            this, &NotificationService::unlockSpamProtection);
}

void NotificationService::collectNetworkLossAlert(const QString &host,
                                                  const QString &error)
{
    if (!m_enabled || m_isSpamLocked || host.trimmed().isEmpty()) {
        return;
    }

    m_alertCache.insert(host, error);

    if (!m_batchTimer->isActive()) {
        m_batchTimer->start(1000);
    }
}

void NotificationService::sendBatchedNotification()
{
    if (m_alertCache.isEmpty()) {
        return;
    }

    QString hostReport;
    for (auto it = m_alertCache.cbegin(); it != m_alertCache.cend(); ++it) {
        hostReport.append(QString(" • %1 (%2)\n").arg(it.key(), it.value()));
    }

    if (m_trayIcon && m_trayIcon->isVisible()) {
        m_trayIcon->showMessage(
            QStringLiteral("MacChanger Network Report"),
            QString("[!] Connection Lost!\n"
                    "No response from following hosts:\n\n%1")
                .arg(hostReport.trimmed()),
            QSystemTrayIcon::Warning,
            6000);
    }

    m_alertCache.clear();
    m_isSpamLocked = true;
    m_spamLockTimer->start(30000);
}

void NotificationService::unlockSpamProtection()
{
    m_isSpamLocked = false;
}
