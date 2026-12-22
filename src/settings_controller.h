#pragma once

#include <QObject>

class ConfigStore;
class QCheckBox;
class QPushButton;
class QTabWidget;
class QWidget;

class SettingsController final : public QObject {
public:
    SettingsController(QWidget *dialogParent,
                       ConfigStore *configStore,
                       QCheckBox *autostartSwitch,
                       QPushButton *aboutButton,
                       QPushButton *helpButton,
                       QPushButton *openLogsButton,
                       QPushButton *deleteLogsButton,
                       QTabWidget *pingTabs);

private:
    void setAutostartEnabled(bool checked);
    void showAbout();
    void showHelp();
    void openLogsDirectory();
    void deleteOldLogs();

    QWidget *m_dialogParent = nullptr;
    ConfigStore *m_configStore = nullptr;
    QCheckBox *m_autostartSwitch = nullptr;
    QTabWidget *m_pingTabs = nullptr;
};
