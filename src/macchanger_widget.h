#pragma once

#include <QWidget>
#include <QLabel>
#include <qobject.h>

class CommandTask;
class QSystemTrayIcon;
class MacAddressService;
class AliasRepository;
class InterfaceService;
class NotificationService;
class ConfigStore;
class ScannerController;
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
    void showAboutDialog();
    void showHelpDialog();
    void handleRandomMac();
    void handleSaveProfile();
    void loadSystemInterfaces();
    void editAliases();


    void openConfigAction();
    void exportConfigAction();
    void importConfigAction();

    void openLogsDirAction();
    void deleteOldLogsAction();

private:
    Ui::macchanger_widget *ui;
    QLabel *statusBarLabel;

    ConfigStore *m_configStore = nullptr;
    ScannerController *m_scannerController = nullptr;
    MacAddressService *m_macAddressService = nullptr;
    InterfaceService *m_interfaceService = nullptr;
    QSystemTrayIcon *trayIcon;
    bool m_hasTraySupport; 

    NotificationService *m_notificationService = nullptr;
    bool m_showInterfaceDetails = false;
    QString m_pendingInterfaceSelection;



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
    void applyScannerSelection(const QString &macAddress, const QString &deviceName);
};
