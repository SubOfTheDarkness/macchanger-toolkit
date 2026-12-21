#pragma once

#include <QObject>
#include <QHash>
#include <QSet>
#include <QString>
#include <QVector>

class QProcess;

struct DiscoveredDevice {
    QString ip;
    QString mac;
};

// Asynchronous, bounded-concurrency scanner for one explicitly selected
// Linux network interface.
class ScanWorker final : public QObject {
    Q_OBJECT

public:
    explicit ScanWorker(QObject *parent = nullptr);
    ~ScanWorker() override;

    void start(const QString &interfaceName);
    void cancel();
    bool isRunning() const;

signals:
    void scanProgress(int completed, int total);
    void scanFinished(const QVector<DiscoveredDevice> &devices);
    void scanFailed(const QString &reason);
    void scanCancelled();

private:
    bool buildTargets(const QString &interfaceName, QString *errorMessage);
    void launchPendingProbes();
    void finishProbe(QProcess *process);
    void readNeighborTable();
    QVector<DiscoveredDevice> parseNeighborTable(const QString &output) const;

    QString m_interfaceName;
    QVector<QString> m_targets;
    int m_nextTarget = 0;
    int m_completed = 0;
    int m_total = 0;
    int m_maxConcurrentProbes = 24;
    bool m_running = false;
    bool m_finalizing = false;

    QHash<QProcess *, QString> m_activeProcesses;
    QSet<QString> m_targetSet;
    QProcess *m_neighborProcess = nullptr;
};
