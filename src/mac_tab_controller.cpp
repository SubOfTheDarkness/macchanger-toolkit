#include "mac_tab_controller.h"

#include "alias_editor_dialog.h"
#include "alias_repository.h"
#include "config/config_store.h"
#include "mac/mac_address_service.h"
#include "network/interface_service.h"

#include <cstdint>

#include <QComboBox>
#include <QCompleter>
#include <QDialog>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QRandomGenerator>
#include <QStringList>
#include <QStyle>
#include <QTextEdit>
#include <QVBoxLayout>
#include <QWidget>

MacTabController::MacTabController(QWidget *dialogParent,
                                   ConfigStore *configStore,
                                   const MacTabWidgets &widgets)
    : QObject(dialogParent)
    , m_dialogParent(dialogParent)
    , m_configStore(configStore)
    , m_widgets(widgets)
    , m_interfaceService(new InterfaceService(this))
    , m_macAddressService(new MacAddressService(this))
{
    m_widgets.aliasSelector->setEditable(true);
    m_widgets.aliasSelector->setInsertPolicy(QComboBox::NoInsert);
    if (QCompleter *aliasCompleter = m_widgets.aliasSelector->completer()) {
        aliasCompleter->setCaseSensitivity(Qt::CaseInsensitive);
        aliasCompleter->setFilterMode(Qt::MatchContains);
        aliasCompleter->setCompletionMode(QCompleter::PopupCompletion);
    }

    m_widgets.addressEntry->setInputMask(QStringLiteral("HH:HH:HH:HH:HH:HH;_"));

    connect(m_widgets.interfaceSelector, &QComboBox::currentTextChanged,
            this, &MacTabController::updateCurrentMac);
    connect(m_widgets.reloadInterfacesButton, &QPushButton::clicked,
            this, &MacTabController::reloadInterfaces);
    connect(m_widgets.aliasSelector, &QComboBox::currentTextChanged,
            this, &MacTabController::updateProfileMac);
    connect(m_widgets.editAliasesButton, &QPushButton::clicked,
            this, &MacTabController::editAliases);
    connect(m_widgets.applyButton, &QPushButton::clicked,
            this, &MacTabController::applyMacChange);
    connect(m_widgets.defaultMacButton, &QPushButton::clicked,
            this, &MacTabController::setNativeMac);
    connect(m_widgets.interfaceInfoButton, &QPushButton::clicked,
            this, &MacTabController::showInterfaceInfo);
    connect(m_widgets.randomMacButton, &QPushButton::clicked,
            this, &MacTabController::generateRandomMac);
    connect(m_widgets.saveProfileButton, &QPushButton::clicked,
            this, &MacTabController::saveProfile);

    connect(m_widgets.addressEntry, &QLineEdit::textChanged,
            this, [this](const QString &text) {
        const bool isValid = m_widgets.addressEntry->hasAcceptableInput();
        m_widgets.applyButton->setEnabled(isValid);
        m_widgets.saveProfileButton->setEnabled(isValid);

        QString rawText = text;
        rawText.remove(QLatin1Char(':')).remove(QLatin1Char('_'));
        const bool hasError = !isValid && !rawText.trimmed().isEmpty();

        if (m_widgets.addressEntry->property("error").toBool() != hasError) {
            m_widgets.addressEntry->setProperty("error", hasError);
            m_widgets.addressEntry->style()->unpolish(m_widgets.addressEntry);
            m_widgets.addressEntry->style()->polish(m_widgets.addressEntry);
        }
    });

    connect(m_interfaceService, &InterfaceService::interfacesReady,
            this, [this](const QStringList &interfaces, const QString &error) {
        m_widgets.reloadInterfacesButton->setEnabled(true);

        if (!error.isEmpty()) {
            setStatus(
                QStringLiteral("Status Error: Could not list interfaces. %1")
                    .arg(error.toHtmlEscaped()),
                QStringLiteral("danger"));
            return;
        }

        m_widgets.interfaceSelector->blockSignals(true);
        m_widgets.interfaceSelector->clear();
        m_widgets.interfaceSelector->addItems(interfaces);

        int index = -1;
        if (!m_pendingInterfaceSelection.isEmpty()) {
            const QString resolved =
                m_interfaceService->resolveInterfaceName(m_pendingInterfaceSelection);
            index = m_widgets.interfaceSelector->findText(resolved);
        }
        if (index < 0) {
            const QString configuredDefault =
                m_configStore->settings()
                    ->value(QStringLiteral("DEFAULTS/interface"),
                            QStringLiteral("wlan0"))
                    .toString();
            const QString resolved =
                m_interfaceService->resolveInterfaceName(configuredDefault);
            index = m_widgets.interfaceSelector->findText(resolved);
        }
        if (index >= 0) {
            m_widgets.interfaceSelector->setCurrentIndex(index);
        }
        m_widgets.interfaceSelector->blockSignals(false);

        setStatus(QStringLiteral("Status: Network interfaces updated."),
                  QStringLiteral("default"));
        updateCurrentMac(m_widgets.interfaceSelector->currentText());
    });

    connect(m_interfaceService, &InterfaceService::interfaceInspected,
            this, [this](const InterfaceDetails &details) {
        m_widgets.interfaceInfoButton->setEnabled(true);

        if (!details.success) {
            m_widgets.currentMacLabel->setText(QStringLiteral("Interface reading error"));
            m_widgets.permanentMacLabel->setText(QStringLiteral("—"));
            m_widgets.alternativeNamesLabel->setText(QStringLiteral("—"));
            setStatus(
                QStringLiteral("Status Error: Could not read %1. %2")
                    .arg(details.interfaceName.toHtmlEscaped(),
                         details.errorString.toHtmlEscaped()),
                QStringLiteral("danger"));
        } else {
            m_widgets.currentMacLabel->setText(
                details.currentMac.isEmpty()
                    ? QStringLiteral("Not specified / Dynamic")
                    : details.currentMac);
            m_widgets.permanentMacLabel->setText(
                details.permanentMac.isEmpty()
                    ? QStringLiteral("Not reported")
                    : details.permanentMac);
            m_widgets.alternativeNamesLabel->setText(
                details.alternativeNames.isEmpty()
                    ? QStringLiteral("—")
                    : details.alternativeNames.join(QStringLiteral(", ")));

            setStatus(
                details.currentMac.isEmpty()
                    ? QStringLiteral("Status: Virtual or unconfigured link detected.")
                    : QStringLiteral("Status: Ready"),
                QStringLiteral("default"));
        }

        if (m_showInterfaceDetails) {
            m_showInterfaceDetails = false;
            auto *infoDialog = new QDialog(m_dialogParent);
            infoDialog->setWindowTitle(
                QStringLiteral("Interface Info: %1").arg(details.interfaceName));
            infoDialog->setMinimumSize(520, 320);

            auto *layout = new QVBoxLayout(infoDialog);
            auto *textInfo = new QTextEdit(infoDialog);
            textInfo->setReadOnly(true);
            textInfo->setStyleSheet(
                QStringLiteral("background-color: #2d3436; color: #00cec9; "
                               "font-family: monospace; font-size: 11px;"));
            textInfo->setPlainText(
                details.success ? details.rawDetails : details.errorString);
            layout->addWidget(textInfo);
            infoDialog->setAttribute(Qt::WA_DeleteOnClose);
            infoDialog->show();
        }
    });

    connect(m_macAddressService, &MacAddressService::finished,
            this, [this](const QString &interfaceName,
                         const QString &mac,
                         const CommandResult &result) {
        m_widgets.applyButton->setEnabled(true);

        if (result.success()) {
            setStatus(
                QStringLiteral("Status: MAC address changed to %1 on %2!")
                    .arg(mac, interfaceName),
                QStringLiteral("success"));
            QMessageBox::information(
                m_dialogParent,
                QStringLiteral("Success"),
                QStringLiteral("MAC address successfully changed."));
            reloadInterfaces();
            return;
        }

        QString details = QString::fromLocal8Bit(result.standardError).trimmed();
        if (details.isEmpty()) {
            details = result.errorString;
        }
        if (details.isEmpty()) {
            details = QStringLiteral("pkexec exited with code %1.").arg(result.exitCode);
        }

        setStatus(
            result.timedOut
                ? QStringLiteral("Status Error: Privileged operation timed out.")
                : QStringLiteral("Status Error: MAC address change failed."),
            QStringLiteral("danger"));
        QMessageBox::critical(
            m_dialogParent,
            QStringLiteral("MAC address change failed"),
            QStringLiteral("The operation could not be completed.\n\n%1").arg(details));
    });

    reloadAliases();
    reloadInterfaces();
}

void MacTabController::setStatus(const QString &message, const QString &state)
{
    m_widgets.statusLabel->setText(message);
    if (m_widgets.statusLabel->property("state").toString() != state) {
        m_widgets.statusLabel->setProperty("state", state);
        m_widgets.statusLabel->style()->unpolish(m_widgets.statusLabel);
        m_widgets.statusLabel->style()->polish(m_widgets.statusLabel);
    }
}

void MacTabController::reloadAliases()
{
    const QString previousSelection = m_widgets.aliasSelector->currentText();
    m_widgets.aliasSelector->blockSignals(true);
    m_widgets.aliasSelector->clear();
    m_widgets.aliasSelector->addItem(QStringLiteral("[Enter Custom]"));

    if (m_configStore->aliases()) {
        for (const AliasEntry &entry : m_configStore->aliases()->entries()) {
            m_widgets.aliasSelector->addItem(entry.name);
        }
    }

    int index = m_widgets.aliasSelector->findText(
        previousSelection, Qt::MatchFixedString);
    if (index < 0) {
        index = 0;
    }
    m_widgets.aliasSelector->setCurrentIndex(index);
    m_widgets.aliasSelector->blockSignals(false);
    updateProfileMac(m_widgets.aliasSelector->currentText());
}

void MacTabController::reloadInterfaces()
{
    m_pendingInterfaceSelection = m_widgets.interfaceSelector->currentText();
    m_widgets.reloadInterfacesButton->setEnabled(false);
    setStatus(QStringLiteral("Status: Reading network interfaces..."),
              QStringLiteral("default"));
    m_interfaceService->refreshInterfaces();
}

void MacTabController::updateProfileMac(const QString &profileName)
{
    if (profileName.isEmpty()) {
        return;
    }

    if (profileName == QStringLiteral("[Enter Custom]")) {
        m_widgets.aliasAddressLabel->hide();
        m_widgets.aliasAddressInfoLabel->setText(QStringLiteral("Enter custom address:"));
        m_widgets.addressEntry->show();
        m_widgets.randomMacButton->show();
        m_widgets.saveProfileButton->show();

        const bool valid = m_widgets.addressEntry->hasAcceptableInput();
        m_widgets.applyButton->setEnabled(valid);
        m_widgets.saveProfileButton->setEnabled(valid);
        return;
    }

    if (m_widgets.aliasSelector->currentIndex() < 0) {
        const int exactMatch = m_widgets.aliasSelector->findText(
            profileName, Qt::MatchFixedString);
        if (exactMatch >= 0) {
            m_widgets.aliasSelector->setCurrentIndex(exactMatch);
            return;
        }

        m_widgets.aliasAddressLabel->hide();
        m_widgets.aliasAddressInfoLabel->setText(
            QStringLiteral("Search and select an alias:"));
        m_widgets.addressEntry->hide();
        m_widgets.randomMacButton->hide();
        m_widgets.saveProfileButton->hide();
        m_widgets.applyButton->setEnabled(false);
        return;
    }

    m_widgets.addressEntry->hide();
    m_widgets.randomMacButton->hide();
    m_widgets.saveProfileButton->hide();
    m_widgets.aliasAddressLabel->show();
    m_widgets.aliasAddressInfoLabel->setText(QStringLiteral("Alias MAC:"));
    m_widgets.addressEntry->setStyleSheet(QString());

    const QString mac = m_configStore->aliases()
        ? m_configStore->aliases()->macForAlias(profileName)
        : QString();
    const bool valid = AliasRepository::isValidMac(mac);
    m_widgets.aliasAddressLabel->setText(
        mac.isEmpty() ? QStringLiteral("Not Found") : mac);
    m_widgets.applyButton->setEnabled(valid);
    m_widgets.aliasAddressLabel->setProperty("error", !valid);
    m_widgets.aliasAddressLabel->style()->unpolish(m_widgets.aliasAddressLabel);
    m_widgets.aliasAddressLabel->style()->polish(m_widgets.aliasAddressLabel);
}

void MacTabController::updateCurrentMac(const QString &interfaceName)
{
    if (interfaceName.trimmed().isEmpty()) {
        m_widgets.currentMacLabel->setText(QStringLiteral("—"));
        m_widgets.permanentMacLabel->setText(QStringLiteral("—"));
        m_widgets.alternativeNamesLabel->setText(QStringLiteral("—"));
        return;
    }

    m_showInterfaceDetails = false;
    m_widgets.interfaceInfoButton->setEnabled(true);
    m_widgets.currentMacLabel->setText(QStringLiteral("Reading..."));
    m_widgets.permanentMacLabel->setText(QStringLiteral("—"));
    m_widgets.alternativeNamesLabel->setText(QStringLiteral("—"));
    m_interfaceService->inspect(interfaceName);
}

void MacTabController::showInterfaceInfo()
{
    const QString interfaceName = m_widgets.interfaceSelector->currentText().trimmed();
    if (interfaceName.isEmpty()) {
        return;
    }

    m_showInterfaceDetails = true;
    m_widgets.interfaceInfoButton->setEnabled(false);
    m_interfaceService->inspect(interfaceName);
}

void MacTabController::setNativeMac()
{
    const QString currentDev = m_widgets.interfaceSelector->currentText().trimmed();
    if (currentDev.isEmpty()) {
        return;
    }

    AliasRepository *aliases = m_configStore->aliases();
    if (!aliases) {
        QMessageBox::warning(
            m_dialogParent,
            QStringLiteral("No alias storage"),
            QStringLiteral("The alias configuration is unavailable."));
        return;
    }

    const InterfaceDetails details = m_interfaceService->detailsFor(currentDev);
    QStringList identifiers = details.alternativeNames;
    if (!identifiers.contains(currentDev)) {
        identifiers.append(currentDev);
    }

    QString selectedAlias;
    for (const QString &identifier : identifiers) {
        const QString candidateAlias = QStringLiteral("default_") + identifier;
        const QString existingAliasMac = aliases->macForAlias(candidateAlias);
        if (AliasRepository::isValidMac(existingAliasMac)) {
            selectedAlias = candidateAlias;
            break;
        }

        const QString configuredMac =
            m_configStore->settings()
                ->value(QStringLiteral("DEFAULTS/") + identifier)
                .toString()
                .trimmed()
                .toUpper();
        if (!AliasRepository::isValidMac(configuredMac)) {
            continue;
        }

        if (existingAliasMac.compare(configuredMac, Qt::CaseInsensitive) != 0) {
            QString error;
            const QString oldName = existingAliasMac.isEmpty() ? QString() : candidateAlias;
            if (!aliases->upsert(oldName, candidateAlias, configuredMac, &error)) {
                QMessageBox::warning(
                    m_dialogParent,
                    QStringLiteral("Could not save default alias"),
                    error);
                return;
            }
        }

        selectedAlias = candidateAlias;
        break;
    }

    if (selectedAlias.isEmpty()) {
        if (!AliasRepository::isValidMac(details.permanentMac)) {
            QMessageBox::information(
                m_dialogParent,
                QStringLiteral("No default address"),
                QStringLiteral(
                    "No default MAC is configured for %1, and the system did not report a usable permaddr.")
                    .arg(currentDev.toHtmlEscaped()));
            return;
        }

        const QString stableIdentifier = details.alternativeNames.isEmpty()
            ? currentDev
            : details.alternativeNames.first();
        const QString fallbackAlias = QStringLiteral("default_") + stableIdentifier;
        const QString existingMac = aliases->macForAlias(fallbackAlias);

        const QMessageBox::StandardButton reply = QMessageBox::question(
            m_dialogParent,
            QStringLiteral("Use permanent MAC as default"),
            QStringLiteral(
                "No default MAC is configured for interface <b>%1</b> "
                "(or its alternative names).\n\n"
                "Use its permanent address <b>%2</b> as the default and save "
                "the profile <b>%3</b>?")
                .arg(currentDev.toHtmlEscaped(),
                     details.permanentMac.toHtmlEscaped(),
                     fallbackAlias.toHtmlEscaped()),
            QMessageBox::Yes | QMessageBox::No,
            QMessageBox::No);
        if (reply != QMessageBox::Yes) {
            return;
        }

        QString error;
        const QString oldName = existingMac.isEmpty() ? QString() : fallbackAlias;
        if (!aliases->upsert(oldName, fallbackAlias, details.permanentMac, &error)) {
            QMessageBox::warning(
                m_dialogParent,
                QStringLiteral("Could not save default alias"),
                error);
            return;
        }

        selectedAlias = fallbackAlias;
    }

    reloadAliases();
    const int index = m_widgets.aliasSelector->findText(
        selectedAlias, Qt::MatchFixedString);
    if (index >= 0) {
        m_widgets.aliasSelector->setCurrentIndex(index);
    } else {
        QMessageBox::warning(
            m_dialogParent,
            QStringLiteral("Default profile unavailable"),
            QStringLiteral("The default profile '%1' was saved but could not be selected.")
                .arg(selectedAlias.toHtmlEscaped()));
    }
}

void MacTabController::generateRandomMac()
{
    static const uint8_t validFirstBytes[] = {
        0x02, 0x06, 0x0A, 0x0E, 0x12, 0x16, 0x1A, 0x1E
    };
    const int index = QRandomGenerator::global()->bounded(0, 8);

    QStringList parts;
    parts.append(QStringLiteral("%1")
                     .arg(validFirstBytes[index], 2, 16, QChar('0'))
                     .toUpper());
    for (int i = 0; i < 5; ++i) {
        parts.append(QStringLiteral("%1")
                         .arg(QRandomGenerator::global()->bounded(0, 256),
                              2, 16, QChar('0'))
                         .toUpper());
    }

    m_widgets.addressEntry->setText(parts.join(QLatin1Char(':')));
}

void MacTabController::saveProfile()
{
    const QString mac = m_widgets.addressEntry->text().trimmed().toUpper();
    if (!AliasRepository::isValidMac(mac)) {
        QMessageBox::warning(
            m_dialogParent,
            QStringLiteral("Error"),
            QStringLiteral("Cannot save an invalid MAC address."));
        return;
    }

    bool accepted = false;
    const QString profileName = QInputDialog::getText(
        m_dialogParent,
        QStringLiteral("Save Profile"),
        QStringLiteral("Enter a name for this MAC profile:"),
        QLineEdit::Normal,
        QString(),
        &accepted);
    if (!accepted || profileName.trimmed().isEmpty()) {
        return;
    }

    const QString diskKey = AliasRepository::normalizeName(profileName);
    QString error;
    if (!m_configStore->aliases() ||
        !m_configStore->aliases()->upsert({}, diskKey, mac, &error)) {
        QMessageBox::warning(
            m_dialogParent, QStringLiteral("Could not save alias"), error);
        return;
    }

    reloadAliases();
    const int index = m_widgets.aliasSelector->findText(
        diskKey, Qt::MatchFixedString);
    if (index >= 0) {
        m_widgets.aliasSelector->setCurrentIndex(index);
    }

    QMessageBox::information(
        m_dialogParent,
        QStringLiteral("Success"),
        QStringLiteral("Profile '%1' saved successfully!").arg(diskKey));
}

void MacTabController::editAliases()
{
    AliasEditorDialog dialog(m_configStore->aliases(), m_dialogParent);
    const QString previousSelection = m_widgets.aliasSelector->currentText();

    if (dialog.exec() == QDialog::Accepted) {
        reloadAliases();
        const int index = m_widgets.aliasSelector->findText(
            previousSelection, Qt::MatchFixedString);
        m_widgets.aliasSelector->setCurrentIndex(index >= 0 ? index : 0);
    }
}

void MacTabController::applyMacChange()
{
    if (m_macAddressService->isBusy()) {
        return;
    }

    const QString interfaceName =
        m_widgets.interfaceSelector->currentText().trimmed();
    const QString profile = m_widgets.aliasSelector->currentText();
    if (interfaceName.isEmpty() || profile.isEmpty()) {
        return;
    }

    const QString mac = profile == QStringLiteral("[Enter Custom]")
        ? m_widgets.addressEntry->text().trimmed().toUpper()
        : (m_configStore->aliases()
            ? m_configStore->aliases()->macForAlias(profile)
            : QString());

    if (!MacAddressService::isValidMac(mac)) {
        QMessageBox::warning(
            m_dialogParent,
            QStringLiteral("Invalid MAC address"),
            QStringLiteral("The selected profile does not contain a valid MAC address."));
        return;
    }

    const QMessageBox::StandardButton reply = QMessageBox::question(
        m_dialogParent,
        QStringLiteral("Confirmation"),
        QStringLiteral("Change the MAC address to <b>%1</b> on interface <b>%2</b>?")
            .arg(mac.toHtmlEscaped(), interfaceName.toHtmlEscaped()),
        QMessageBox::Yes | QMessageBox::No);
    if (reply != QMessageBox::Yes) {
        return;
    }

    m_widgets.applyButton->setEnabled(false);
    setStatus(QStringLiteral("Status: Requesting root privileges via PolicyKit..."),
              QStringLiteral("default"));

    QString error;
    if (!m_macAddressService->apply(interfaceName, mac, &error)) {
        m_widgets.applyButton->setEnabled(true);
        setStatus(QStringLiteral("Status Error: %1").arg(error),
                  QStringLiteral("danger"));
        QMessageBox::warning(
            m_dialogParent,
            QStringLiteral("Could not start MAC address change"),
            error);
    }
}

void MacTabController::selectFromScanner(
    const QString &macAddress,
    const QString &deviceName)
{
    const int aliasIndex = m_widgets.aliasSelector->findText(
        deviceName, Qt::MatchFixedString);
    if (!deviceName.isEmpty() && aliasIndex >= 0) {
        m_widgets.aliasSelector->setCurrentIndex(aliasIndex);
    } else {
        const int customIndex = m_widgets.aliasSelector->findText(
            QStringLiteral("[Enter Custom]"), Qt::MatchFixedString);
        if (customIndex >= 0) {
            m_widgets.aliasSelector->setCurrentIndex(customIndex);
        }
        m_widgets.addressEntry->setText(macAddress);
    }

    const bool valid = m_widgets.addressEntry->hasAcceptableInput();
    m_widgets.applyButton->setEnabled(
        valid ||
        m_widgets.aliasSelector->currentText() != QStringLiteral("[Enter Custom]"));
    setStatus(
        QStringLiteral("Status: Target configuration loaded from scanner tab (%1)")
            .arg(macAddress),
        QStringLiteral("default"));
}
