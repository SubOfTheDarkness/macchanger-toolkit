#pragma once

#include <QObject>
#include <QMap>
#include <QPointer>
#include <QString>

class QSystemTrayIcon;
class QTimer;

class NotificationService final : public QObject {
    Q_OBJECT

public:
    explicit NotificationService(QSystemTrayIcon *trayIcon,
                                 bool enabled,
                                 QObject *parent = nullptr);

public slots:
    void collectNetworkLossAlert(const QString &host, const QString &error);

private slots:
    void sendBatchedNotification();
    void unlockSpamProtection();

private:
    QPointer<QSystemTrayIcon> m_trayIcon;
    QTimer *m_batchTimer = nullptr;
    QTimer *m_spamLockTimer = nullptr;
    QMap<QString, QString> m_alertCache;
    bool m_enabled = false;
    bool m_isSpamLocked = false;
};
