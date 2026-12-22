#pragma once

#include <QWidget>
#include <QString>

class QLabel;
class QSystemTrayIcon;
class ConfigStore;
class ScannerController;
class MacTabController;
class SettingsController;
class PingTabsController;
class ConfigBackupController;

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

private:
    Ui::macchanger_widget *ui;
    QLabel *statusBarLabel;

    ConfigStore *m_configStore = nullptr;
    ScannerController *m_scannerController = nullptr;
    MacTabController *m_macTabController = nullptr;
    SettingsController *m_settingsController = nullptr;
    ConfigBackupController *m_configBackupController = nullptr;
    PingTabsController *m_pingTabsController = nullptr;
    QSystemTrayIcon *trayIcon;
    bool m_hasTraySupport; 


    void initTray();
    void initConnections();
    void initShortcuts();
    void reloadConfigAction();
    void applyScannerSelection(const QString &macAddress, const QString &deviceName);
};
