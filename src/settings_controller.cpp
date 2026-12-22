#include "settings_controller.h"

#include "config/config_store.h"
#include "ping_tab.h"
#include "system/autostart_manager.h"
#include "terminal_about_dialog.h"
#include "terminal_help_dialog.h"

#include <QCheckBox>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMessageBox>
#include <QPushButton>
#include <QSet>
#include <QTabWidget>
#include <QWidget>
#include <QUrl>

SettingsController::SettingsController(
    QWidget *dialogParent,
    ConfigStore *configStore,
    QCheckBox *autostartSwitch,
    QPushButton *aboutButton,
    QPushButton *helpButton,
    QPushButton *openLogsButton,
    QPushButton *deleteLogsButton,
    QTabWidget *pingTabs)
    : QObject(dialogParent)
    , m_dialogParent(dialogParent)
    , m_configStore(configStore)
    , m_autostartSwitch(autostartSwitch)
    , m_pingTabs(pingTabs)
{
    m_autostartSwitch->blockSignals(true);
    m_autostartSwitch->setChecked(AutostartManager::isEnabled());
    m_autostartSwitch->blockSignals(false);

    connect(m_autostartSwitch, &QCheckBox::toggled,
            this, &SettingsController::setAutostartEnabled);
    connect(aboutButton, &QPushButton::clicked,
            this, &SettingsController::showAbout);
    connect(helpButton, &QPushButton::clicked,
            this, &SettingsController::showHelp);
    connect(openLogsButton, &QPushButton::clicked,
            this, &SettingsController::openLogsDirectory);
    connect(deleteLogsButton, &QPushButton::clicked,
            this, &SettingsController::deleteOldLogs);
}

void SettingsController::setAutostartEnabled(bool checked)
{
    AutostartResult result = AutostartManager::setEnabled(checked);

    if (result.requiresConfirmation) {
        const QString action = checked
            ? QStringLiteral("replace")
            : QStringLiteral("remove");
        const QMessageBox::StandardButton reply = QMessageBox::warning(
            m_dialogParent,
            QStringLiteral("Alternative App Detected"),
            QStringLiteral(
                "The existing autostart entry points to another application:\n\n"
                "%1\n\nDo you want to %2 this entry?")
                .arg(result.existingExec.toHtmlEscaped(), action),
            QMessageBox::Yes | QMessageBox::No);

        if (reply == QMessageBox::Yes) {
            result = AutostartManager::setEnabled(checked, true);
        } else {
            m_autostartSwitch->blockSignals(true);
            m_autostartSwitch->setChecked(!checked);
            m_autostartSwitch->blockSignals(false);
            return;
        }
    }

    if (!result.success) {
        QMessageBox::critical(
            m_dialogParent,
            QStringLiteral("Autostart Error"),
            result.errorMessage.isEmpty()
                ? QStringLiteral("The autostart setting could not be updated.")
                : result.errorMessage);

        m_autostartSwitch->blockSignals(true);
        m_autostartSwitch->setChecked(!checked);
        m_autostartSwitch->blockSignals(false);
    }
}

void SettingsController::showAbout()
{
    TerminalAboutDialog::showAbout(
        m_dialogParent,
        QStringLiteral(
            "A graphical tool for fast MAC address modification, profile management, "
            "and multi-threaded network diagnostics."));
}

void SettingsController::showHelp()
{
    TerminalHelpDialog::showHelp(m_dialogParent, QStringLiteral("Help"));
}

void SettingsController::openLogsDirectory()
{
    const QString path = m_configStore->logsDirectory();
    if (!QDesktopServices::openUrl(QUrl::fromLocalFile(path))) {
        QMessageBox::warning(
            m_dialogParent,
            QStringLiteral("Could not open logs folder"),
            QStringLiteral("The log directory could not be opened:\n%1")
                .arg(path.toHtmlEscaped()));
    }
}

void SettingsController::deleteOldLogs()
{
    QDir logsDirectory(m_configStore->logsDirectory());
    if (!logsDirectory.exists()) {
        QMessageBox::information(
            m_dialogParent,
            QStringLiteral("Delete Logs"),
            QStringLiteral("Logs folder is already empty or does not exist."));
        return;
    }

    QSet<QString> activeLogFiles;
    for (int i = 0; i < m_pingTabs->count(); ++i) {
        auto *tab = qobject_cast<PingTab *>(m_pingTabs->widget(i));
        if (!tab) {
            continue;
        }

        const QString activeFile = tab->currentLogFileName();
        if (!activeFile.isEmpty()) {
            activeLogFiles.insert(activeFile);
        }
    }

    const QMessageBox::StandardButton reply = QMessageBox::question(
        m_dialogParent,
        QStringLiteral("Confirm Deletion"),
        QStringLiteral(
            "Are you sure you want to delete all historical ping logs?\n"
            "Active tab sessions will be fully protected."),
        QMessageBox::Yes | QMessageBox::No);
    if (reply != QMessageBox::Yes) {
        return;
    }

    const QFileInfoList logFiles =
        logsDirectory.entryInfoList({QStringLiteral("ping_tab_*.log")}, QDir::Files);

    int deletedCount = 0;
    int skippedCount = 0;
    for (const QFileInfo &fileInfo : logFiles) {
        if (activeLogFiles.contains(fileInfo.fileName())) {
            ++skippedCount;
            continue;
        }

        if (QFile::remove(fileInfo.absoluteFilePath())) {
            ++deletedCount;
        }
    }

    if (deletedCount == 0 && skippedCount == 0) {
        QMessageBox::information(
            m_dialogParent,
            QStringLiteral("Logs Cleaned"),
            QStringLiteral("No log files found to delete."));
        return;
    }

    QString statusMessage =
        QStringLiteral("Successfully deleted %1 old log file(s).").arg(deletedCount);
    if (skippedCount > 0) {
        statusMessage.append(
            QStringLiteral("\n%1 active tab session(s) skipped and protected.")
                .arg(skippedCount));
    }

    QMessageBox::information(
        m_dialogParent,
        QStringLiteral("Logs Cleaned"),
        statusMessage);
}
