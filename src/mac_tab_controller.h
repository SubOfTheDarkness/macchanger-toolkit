#pragma once

#include <QObject>
#include <QString>

class ConfigStore;
class InterfaceService;
class MacAddressService;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QWidget;

struct MacTabWidgets {
    QComboBox *interfaceSelector = nullptr;
    QComboBox *aliasSelector = nullptr;
    QLineEdit *addressEntry = nullptr;

    QLabel *currentMacLabel = nullptr;
    QLabel *permanentMacLabel = nullptr;
    QLabel *alternativeNamesLabel = nullptr;
    QLabel *aliasAddressLabel = nullptr;
    QLabel *aliasAddressInfoLabel = nullptr;
    QLabel *statusLabel = nullptr;

    QPushButton *reloadInterfacesButton = nullptr;
    QPushButton *interfaceInfoButton = nullptr;
    QPushButton *applyButton = nullptr;
    QPushButton *defaultMacButton = nullptr;
    QPushButton *editAliasesButton = nullptr;
    QPushButton *randomMacButton = nullptr;
    QPushButton *saveProfileButton = nullptr;
};

class MacTabController final : public QObject {
public:
    MacTabController(QWidget *dialogParent,
                     ConfigStore *configStore,
                     const MacTabWidgets &widgets);

    void reloadAliases();
    void reloadInterfaces();
    void applyMacChange();
    void selectFromScanner(const QString &macAddress,
                           const QString &deviceName);

private:
    void setStatus(const QString &message, const QString &state);
    void updateProfileMac(const QString &profileName);
    void updateCurrentMac(const QString &interfaceName);
    void showInterfaceInfo();
    void setNativeMac();
    void generateRandomMac();
    void saveProfile();
    void editAliases();

    QWidget *m_dialogParent = nullptr;
    ConfigStore *m_configStore = nullptr;
    MacTabWidgets m_widgets;

    InterfaceService *m_interfaceService = nullptr;
    MacAddressService *m_macAddressService = nullptr;

    QString m_pendingInterfaceSelection;
    bool m_showInterfaceDetails = false;
};
