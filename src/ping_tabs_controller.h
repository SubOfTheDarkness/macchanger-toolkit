#pragma once

#include <QObject>
#include <QString>

class NotificationService;
class QSystemTrayIcon;
class QTabWidget;
class QWidget;

class PingTabsController final : public QObject {
public:
    PingTabsController(QWidget *dialogParent,
                       QTabWidget *tabs,
                       const QString &logsDirectory,
                       QSystemTrayIcon *trayIcon,
                       bool notificationsEnabled);

    void createNewTab();
    void closeCurrentTab();
    void toggleCurrentPing();

private:
    void closeTab(int index);
    void renumberTabs();

    QWidget *m_dialogParent = nullptr;
    QTabWidget *m_tabs = nullptr;
    QString m_logsDirectory;
    NotificationService *m_notificationService = nullptr;
};
