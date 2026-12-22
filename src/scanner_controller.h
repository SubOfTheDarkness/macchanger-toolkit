#pragma once

#include <QObject>

#include "scan_worker.h"
#include "system/command_task.h"

class AliasRepository;
class NeighborCacheService;
class QComboBox;
class QLabel;
class QProgressBar;
class QPushButton;
class QTableWidget;
class QWidget;

class ScannerController final : public QObject {
    Q_OBJECT

public:
    ScannerController(QWidget *dialogParent,
                      QComboBox *interfaceSelector,
                      QTableWidget *deviceTable,
                      QLabel *statusLabel,
                      QProgressBar *progressBar,
                      QPushButton *startButton,
                      QPushButton *cancelButton,
                      QPushButton *flushCacheButton,
                      QPushButton *saveAliasButton,
                      QPushButton *changeMacButton,
                      AliasRepository *aliasRepository);

signals:
    void aliasesChanged();
    void macChangeRequested(const QString &macAddress, const QString &deviceName);

private:
    void startScan();
    void cancelScan();
    void handleScanProgress(int completed, int total);
    void handleScanFinished(const QVector<DiscoveredDevice> &devices);
    void handleScanFailed(const QString &reason);
    void handleScanCancelled();
    void saveSelectedAlias();
    void changeMacFromScanner();
    void flushNeighborCache();
    void handleNeighborCacheFinished(const QString &interfaceName,
                                     const CommandResult &result);

    QWidget *m_dialogParent = nullptr;
    QComboBox *m_interfaceSelector = nullptr;
    QTableWidget *m_deviceTable = nullptr;
    QLabel *m_statusLabel = nullptr;
    QProgressBar *m_progressBar = nullptr;
    QPushButton *m_startButton = nullptr;
    QPushButton *m_cancelButton = nullptr;
    QPushButton *m_flushCacheButton = nullptr;
    AliasRepository *m_aliasRepository = nullptr;

    ScanWorker *m_scanWorker = nullptr;
    NeighborCacheService *m_neighborCacheService = nullptr;
};
