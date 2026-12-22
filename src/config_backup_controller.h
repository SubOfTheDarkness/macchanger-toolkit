#pragma once

#include <QObject>

class ConfigStore;
class QPushButton;
class QWidget;

class ConfigBackupController final : public QObject {
    Q_OBJECT

public:
    ConfigBackupController(QWidget *dialogParent,
                           ConfigStore *configStore,
                           QPushButton *reloadButton,
                           QPushButton *openButton,
                           QPushButton *exportButton,
                           QPushButton *importButton);

signals:
    void configurationReloaded();

private:
    void reloadConfiguration();
    void openConfiguration();
    void exportConfiguration();
    void importConfiguration();

    QWidget *m_dialogParent = nullptr;
    ConfigStore *m_configStore = nullptr;
};
