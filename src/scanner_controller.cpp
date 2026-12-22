#include "scanner_controller.h"

#include "alias_repository.h"
#include "network/neighbor_cache_service.h"

#include <QAbstractItemView>
#include <QBrush>
#include <QColor>
#include <QComboBox>
#include <QLabel>
#include <QMap>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QTableWidget>
#include <QTableWidgetItem>

ScannerController::ScannerController(
    QWidget *dialogParent,
    QComboBox *interfaceSelector,
    QTableWidget *deviceTable,
    QLabel *statusLabel,
    QProgressBar *progressBar,
    QPushButton *startButton,
    QPushButton *cancelButton,
    QPushButton *flushCacheButton,
    QPushButton *saveAliasButton,
    QPushButton *changeMacButton,
    AliasRepository *aliasRepository)
    : QObject(dialogParent)
    , m_dialogParent(dialogParent)
    , m_interfaceSelector(interfaceSelector)
    , m_deviceTable(deviceTable)
    , m_statusLabel(statusLabel)
    , m_progressBar(progressBar)
    , m_startButton(startButton)
    , m_cancelButton(cancelButton)
    , m_flushCacheButton(flushCacheButton)
    , m_aliasRepository(aliasRepository)
    , m_scanWorker(new ScanWorker(this))
    , m_neighborCacheService(new NeighborCacheService(this))
{
    m_deviceTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_deviceTable->setSelectionMode(QAbstractItemView::SingleSelection);
    m_progressBar->setVisible(false);
    m_cancelButton->setEnabled(false);

    connect(m_startButton, &QPushButton::clicked,
            this, &ScannerController::startScan);
    connect(m_cancelButton, &QPushButton::clicked,
            this, &ScannerController::cancelScan);
    connect(flushCacheButton, &QPushButton::clicked,
            this, &ScannerController::flushNeighborCache);
    connect(saveAliasButton, &QPushButton::clicked,
            this, &ScannerController::saveSelectedAlias);
    connect(changeMacButton, &QPushButton::clicked,
            this, &ScannerController::changeMacFromScanner);

    connect(m_scanWorker, &ScanWorker::scanProgress,
            this, &ScannerController::handleScanProgress);
    connect(m_scanWorker, &ScanWorker::scanFinished,
            this, &ScannerController::handleScanFinished);
    connect(m_scanWorker, &ScanWorker::scanFailed,
            this, &ScannerController::handleScanFailed);
    connect(m_scanWorker, &ScanWorker::scanCancelled,
            this, &ScannerController::handleScanCancelled);

    connect(m_neighborCacheService, &NeighborCacheService::finished,
            this, &ScannerController::handleNeighborCacheFinished);
}

void ScannerController::startScan()
{
    const QString interfaceName = m_interfaceSelector->currentText().trimmed();
    if (interfaceName.isEmpty()) {
        handleScanFailed(QStringLiteral("Select a network interface before scanning."));
        return;
    }

    if (m_scanWorker->isRunning()) {
        return;
    }

    m_startButton->setEnabled(false);
    m_cancelButton->setEnabled(true);
    m_statusLabel->setText(
        QStringLiteral("Scanning interface %1...").arg(interfaceName));
    m_progressBar->setVisible(true);
    m_progressBar->setRange(0, 0);
    m_progressBar->setValue(0);
    m_deviceTable->clearContents();
    m_deviceTable->setRowCount(0);

    m_scanWorker->start(interfaceName);
}

void ScannerController::cancelScan()
{
    if (!m_scanWorker->isRunning()) {
        return;
    }

    m_cancelButton->setEnabled(false);
    m_statusLabel->setText(QStringLiteral("Cancelling network scan..."));
    m_scanWorker->cancel();
}

void ScannerController::handleScanProgress(int completed, int total)
{
    m_progressBar->setRange(0, total);
    m_progressBar->setValue(completed);
    m_statusLabel->setText(
        QStringLiteral("Scanning network: %1 / %2 hosts...")
            .arg(completed)
            .arg(total));
}

void ScannerController::handleScanFinished(
    const QVector<DiscoveredDevice> &devices)
{
    m_progressBar->setVisible(false);
    m_startButton->setEnabled(true);
    m_cancelButton->setEnabled(false);
    m_statusLabel->setText(
        QStringLiteral("Found %1 devices.").arg(devices.size()));
    m_deviceTable->setRowCount(devices.size());

    QMap<QString, QString> macToNameMap;
    if (m_aliasRepository) {
        for (const AliasEntry &entry : m_aliasRepository->entries()) {
            macToNameMap.insert(entry.mac.toUpper(), entry.name);
        }
    }

    for (int row = 0; row < devices.size(); ++row) {
        const DiscoveredDevice &device = devices.at(row);

        auto *ipItem = new QTableWidgetItem(device.ip);
        ipItem->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
        m_deviceTable->setItem(row, 0, ipItem);

        auto *macItem = new QTableWidgetItem(device.mac);
        macItem->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
        m_deviceTable->setItem(row, 1, macItem);

        const QString existingAlias = macToNameMap.value(device.mac.toUpper());
        auto *nameItem = new QTableWidgetItem(existingAlias);
        nameItem->setFlags(Qt::ItemIsEnabled |
                           Qt::ItemIsSelectable |
                           Qt::ItemIsEditable);
        nameItem->setData(Qt::UserRole, existingAlias);
        if (!existingAlias.isEmpty()) {
            nameItem->setForeground(QBrush(QColor(QStringLiteral("#00C3FF"))));
        }
        m_deviceTable->setItem(row, 2, nameItem);
    }

    m_deviceTable->resizeColumnsToContents();
}

void ScannerController::handleScanFailed(const QString &reason)
{
    m_progressBar->setVisible(false);
    m_startButton->setEnabled(true);
    m_cancelButton->setEnabled(false);
    m_statusLabel->setText(
        QStringLiteral("Scan failed: %1").arg(reason.toHtmlEscaped()));
}

void ScannerController::handleScanCancelled()
{
    m_progressBar->setVisible(false);
    m_startButton->setEnabled(true);
    m_cancelButton->setEnabled(false);
    m_statusLabel->setText(QStringLiteral("Scan cancelled."));
}

void ScannerController::saveSelectedAlias()
{
    const int currentRow = m_deviceTable->currentRow();
    if (currentRow < 0) {
        QMessageBox::warning(
            m_dialogParent,
            QStringLiteral("Selection Error"),
            QStringLiteral("Please select a row in the table first."));
        return;
    }

    QTableWidgetItem *macItem = m_deviceTable->item(currentRow, 1);
    QTableWidgetItem *nameItem = m_deviceTable->item(currentRow, 2);
    if (!macItem || !nameItem) {
        return;
    }

    if (!m_aliasRepository) {
        QMessageBox::warning(
            m_dialogParent,
            QStringLiteral("Could not save alias"),
            QStringLiteral("Alias storage is unavailable."));
        return;
    }

    const QString newName = nameItem->text().trimmed();
    const QString oldName = nameItem->data(Qt::UserRole).toString();
    const QString macAddress = macItem->text().trimmed().toUpper();

    QString error;
    if (!m_aliasRepository->upsert(oldName, newName, macAddress, &error)) {
        QMessageBox::warning(m_dialogParent, "Could not save alias", error);
        return;
    }

    const QString normalizedName = AliasRepository::normalizeName(newName);
    nameItem->setText(normalizedName);
    nameItem->setData(Qt::UserRole, normalizedName);
    nameItem->setForeground(QBrush(QColor(QStringLiteral("#00C3FF"))));

    emit aliasesChanged();
    QMessageBox::information(
        m_dialogParent,
        QStringLiteral("Alias saved"),
        oldName.isEmpty()
            ? QStringLiteral("Alias '%1' has been added.").arg(normalizedName)
            : QStringLiteral("Alias '%1' has been updated.").arg(normalizedName));
}

void ScannerController::changeMacFromScanner()
{
    const int currentRow = m_deviceTable->currentRow();
    if (currentRow < 0) {
        QMessageBox::warning(
            m_dialogParent,
            QStringLiteral("Selection Error"),
            QStringLiteral("Please select a device from the table first."));
        return;
    }

    QTableWidgetItem *macItem = m_deviceTable->item(currentRow, 1);
    QTableWidgetItem *nameItem = m_deviceTable->item(currentRow, 2);
    if (!macItem || !nameItem) {
        return;
    }

    emit macChangeRequested(
        macItem->text().trimmed().toUpper(),
        nameItem->text().trimmed());
}

void ScannerController::flushNeighborCache()
{
    if (!m_neighborCacheService || m_neighborCacheService->isBusy()) {
        return;
    }

    const QString interfaceName = m_interfaceSelector->currentText().trimmed();
    if (interfaceName.isEmpty()) {
        QMessageBox::warning(
            m_dialogParent,
            QStringLiteral("No interface selected"),
            QStringLiteral("Select a network interface before clearing its neighbor cache."));
        return;
    }

    const QMessageBox::StandardButton reply = QMessageBox::question(
        m_dialogParent,
        QStringLiteral("Clear ARP cache"),
        QStringLiteral("Flush IPv4 neighbor entries for interface <b>%1</b>?")
            .arg(interfaceName.toHtmlEscaped()),
        QMessageBox::Yes | QMessageBox::No);
    if (reply != QMessageBox::Yes) {
        return;
    }

    m_flushCacheButton->setEnabled(false);
    m_statusLabel->setText(
        QStringLiteral("Clearing IPv4 neighbor cache on %1...").arg(interfaceName));

    QString error;
    if (!m_neighborCacheService->flushIpv4(interfaceName, &error)) {
        m_flushCacheButton->setEnabled(true);
        m_statusLabel->setText(
            QStringLiteral("Could not start neighbor-cache operation: %1")
                .arg(error.toHtmlEscaped()));
    }
}

void ScannerController::handleNeighborCacheFinished(
    const QString &interfaceName,
    const CommandResult &result)
{
    m_flushCacheButton->setEnabled(true);

    if (result.success()) {
        m_statusLabel->setText(
            QStringLiteral("IPv4 neighbor cache flushed for %1.").arg(interfaceName));
        return;
    }

    QString details = QString::fromLocal8Bit(result.standardError).trimmed();
    if (details.isEmpty()) {
        details = result.errorString;
    }
    if (details.isEmpty()) {
        details = QStringLiteral("pkexec exited with code %1.").arg(result.exitCode);
    }

    m_statusLabel->setText(
        result.timedOut
            ? QStringLiteral("Neighbor-cache operation timed out.")
            : QStringLiteral("Could not clear neighbor cache: %1").arg(details));
}
