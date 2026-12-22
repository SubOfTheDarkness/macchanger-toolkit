#include "config_backup_controller.h"

#include "config/config_backup_service.h"
#include "config/config_import_dialog.h"
#include "config/config_store.h"

#include <QDesktopServices>
#include <QDir>
#include <QFileDialog>
#include <QMessageBox>
#include <QPushButton>
#include <QUrl>
#include <QWidget>

ConfigBackupController::ConfigBackupController(
    QWidget *dialogParent,
    ConfigStore *configStore,
    QPushButton *reloadButton,
    QPushButton *openButton,
    QPushButton *exportButton,
    QPushButton *importButton)
    : QObject(dialogParent)
    , m_dialogParent(dialogParent)
    , m_configStore(configStore)
{
    connect(reloadButton, &QPushButton::clicked,
            this, &ConfigBackupController::reloadConfiguration);
    connect(openButton, &QPushButton::clicked,
            this, &ConfigBackupController::openConfiguration);
    connect(exportButton, &QPushButton::clicked,
            this, &ConfigBackupController::exportConfiguration);
    connect(importButton, &QPushButton::clicked,
            this, &ConfigBackupController::importConfiguration);
}

void ConfigBackupController::reloadConfiguration()
{
    QString error;
    if (!m_configStore->reload(&error)) {
        QMessageBox::critical(
            m_dialogParent,
            QStringLiteral("Configuration Reload Error"),
            error);
        return;
    }

    emit configurationReloaded();
    QMessageBox::information(
        m_dialogParent,
        QStringLiteral("Success"),
        QStringLiteral("The configuration file has been successfully re-read from the disk."));
}

void ConfigBackupController::openConfiguration()
{
    const QString path = m_configStore->configFilePath();
    if (!QDesktopServices::openUrl(QUrl::fromLocalFile(path))) {
        QMessageBox::warning(
            m_dialogParent,
            QStringLiteral("Could not open configuration"),
            QStringLiteral("The configuration file could not be opened:\n%1")
                .arg(path.toHtmlEscaped()));
    }
}

void ConfigBackupController::exportConfiguration()
{
    const QString path = QFileDialog::getSaveFileName(
        m_dialogParent,
        QStringLiteral("Export Configuration Backup"),
        QDir::homePath() + QStringLiteral("/macchanger_backup.ini"),
        QStringLiteral("Configuration Files (*.ini)"));
    if (path.isEmpty()) {
        return;
    }

    QString error;
    if (!ConfigBackupService::exportTo(
            m_configStore->configFilePath(), path, &error)) {
        QMessageBox::critical(
            m_dialogParent,
            QStringLiteral("Export Error"),
            error);
        return;
    }

    QMessageBox::information(
        m_dialogParent,
        QStringLiteral("Export Success"),
        QStringLiteral("Your configuration backup has been saved successfully."));
}

void ConfigBackupController::importConfiguration()
{
    const QString importPath = QFileDialog::getOpenFileName(
        m_dialogParent,
        QStringLiteral("Import Configuration Backup"),
        QDir::homePath(),
        QStringLiteral("Configuration Files (*.ini)"));
    if (importPath.isEmpty()) {
        return;
    }

    QVector<ConfigBackupChange> changes;
    QString error;
    if (!ConfigBackupService::compare(
            m_configStore->configFilePath(), importPath, &changes, &error)) {
        QMessageBox::critical(
            m_dialogParent,
            QStringLiteral("Import Error"),
            error);
        return;
    }

    if (changes.isEmpty()) {
        QMessageBox::information(
            m_dialogParent,
            QStringLiteral("Import Info"),
            QStringLiteral(
                "The backup file configuration is completely identical to your current settings."));
        return;
    }

    ConfigImportDialog dialog(changes, m_dialogParent);
    const ConfigImportDialog::Strategy strategy =
        dialog.exec() == QDialog::Accepted
            ? dialog.selectedStrategy()
            : ConfigImportDialog::Strategy::Cancel;
    if (strategy == ConfigImportDialog::Strategy::Cancel) {
        return;
    }

    const bool success = strategy == ConfigImportDialog::Strategy::Merge
        ? ConfigBackupService::mergeInto(
              m_configStore->settings(), importPath, &error)
        : ConfigBackupService::replaceWith(
              m_configStore->configFilePath(), importPath, &error);
    if (!success) {
        QMessageBox::critical(
            m_dialogParent,
            QStringLiteral("Import Error"),
            error);
        return;
    }

    reloadConfiguration();
}
