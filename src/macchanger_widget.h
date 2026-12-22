#pragma once

#include <QWidget>
#include <QLabel>
#include <qobject.h>

class QSystemTrayIcon;
class NotificationService;
class ConfigStore;
class ScannerController;
class MacTabController;
class SettingsController;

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


    void openConfigAction();
    void exportConfigAction();
    void importConfigAction();


private:
    Ui::macchanger_widget *ui;
    QLabel *statusBarLabel;

    ConfigStore *m_configStore = nullptr;
    ScannerController *m_scannerController = nullptr;
    MacTabController *m_macTabController = nullptr;
    SettingsController *m_settingsController = nullptr;
    QSystemTrayIcon *trayIcon;
    bool m_hasTraySupport; 

    NotificationService *m_notificationService = nullptr;



    void createNewPingTab();
    void closePingTab(int index);
    void initTray();
    void initConnections();
    void initShortcuts();
    void reloadConfigAction();
    void applyScannerSelection(const QString &macAddress, const QString &deviceName);
};
