#pragma once

#include <QWidget>
#include <QLabel>
#include <qobject.h>
#include "scan_worker.h"

class CommandTask;
class QSystemTrayIcon;
class MacAddressService;
class AliasRepository;
class InterfaceService;
class NotificationService;
class NeighborCacheService;
class ConfigStore;
struct InterfaceDetails;

namespace Ui {
    class macchanger_widget;
}

class MacChangerWidget : public QWidget {
    Q_OBJECT

public:
    explicit MacChangerWidget(bool hasTraySupport, bool startInTray, QWidget *parent = nullptr);
    ~MacChangerWidget();

protected:
    void closeEvent(QCloseEvent *event) override;

private slots:
    void handleCtrlT();
    void handleCtrlR();
    void handleCtrlShiftR();
    void handleCtrlShiftW();
    void handleCtrlEnter();
    void onAutostartToggled(bool checked);
    void flushArpCache();
    void showAboutDialog();
    void showHelpDialog();
    void handleRandomMac();
    void handleSaveProfile();
    void loadSystemInterfaces();
    void editAliases();

    void startNetworkScan();
    void cancelNetworkScan();
    void onScanFinished(const QVector<DiscoveredDevice> &devices);
    void onScanFailed(const QString &reason);
    void saveSelectedAlias();
    void changeMacFromScanner();

    void openConfigAction();
    void exportConfigAction();
    void importConfigAction();

    void openLogsDirAction();
    void deleteOldLogsAction();

private:
    Ui::macchanger_widget *ui;
    QLabel *statusBarLabel;

    ConfigStore *m_configStore = nullptr;
    MacAddressService *m_macAddressService = nullptr;
    InterfaceService *m_interfaceService = nullptr;
    NeighborCacheService *m_neighborCacheService = nullptr;
    QSystemTrayIcon *trayIcon;
    bool m_hasTraySupport; 

    NotificationService *m_notificationService = nullptr;
    bool m_showInterfaceDetails = false;
    QString m_pendingInterfaceSelection;

    ScanWorker *m_scanWorker = nullptr;


    QString generateRandomMac();
    void createNewPingTab();
    void closePingTab(int index);
    void initTray();
    void initConnections();
    void initShortcuts();
    void loadConfig();
    void updateProfileMac(const QString &profileName);
    void updateCurrentMac(const QString &interface);
    void showInterfaceInfo();
    void reloadConfigAction();
    void setNativeMac();
    void applyMacChange();
};
