#include "scan_worker.h"

#include <QAbstractSocket>
#include <QHostAddress>
#include <QNetworkInterface>
#include <QNetworkAddressEntry>
#include <QProcess>
#include <QRegularExpression>
#include <QStringList>

ScanWorker::ScanWorker(QObject *parent)
    : QObject(parent)
{
}

ScanWorker::~ScanWorker()
{
    m_running = false;

    const auto processes = findChildren<QProcess *>();
    for (QProcess *process : processes) {
        QObject::disconnect(process, nullptr, this, nullptr);
        if (process->state() != QProcess::NotRunning) {
            process->kill();
            process->waitForFinished(1000);
        }
        delete process;
    }

    m_activeProcesses.clear();
    m_neighborProcess = nullptr;
}

bool ScanWorker::isRunning() const
{
    return m_running;
}

bool ScanWorker::buildTargets(const QString &interfaceName, QString *errorMessage)
{
    const QNetworkInterface interface =
        QNetworkInterface::interfaceFromName(interfaceName);

    if (!interface.isValid() ||
        interface.flags().testFlag(QNetworkInterface::IsLoopBack) ||
        !interface.flags().testFlag(QNetworkInterface::IsUp)) {
        *errorMessage = QString("Interface '%1' is unavailable or down.")
                            .arg(interfaceName);
        return false;
    }

    bool foundAddress = false;
    quint32 localAddress = 0;
    quint32 netmask = 0;

    for (const QNetworkAddressEntry &entry : interface.addressEntries()) {
        bool ipOk = false;
        bool maskOk = false;
        const quint32 ip = entry.ip().toIPv4Address(&ipOk);
        const quint32 mask = entry.netmask().toIPv4Address(&maskOk);

        if (ipOk && maskOk && mask != 0) {
            localAddress = ip;
            netmask = mask;
            foundAddress = true;
            break;
        }
    }

    if (!foundAddress) {
        *errorMessage =
            QString("Interface '%1' has no usable IPv4 address and netmask.")
                .arg(interfaceName);
        return false;
    }

    int prefixLength = 0;
    bool zeroBitSeen = false;
    for (int bit = 31; bit >= 0; --bit) {
        const bool set = (netmask & (quint32(1) << bit)) != 0;
        if (set) {
            if (zeroBitSeen) {
                *errorMessage = QStringLiteral("The interface has a non-contiguous IPv4 netmask.");
                return false;
            }
            ++prefixLength;
        } else {
            zeroBitSeen = true;
        }
    }

    const quint32 network = localAddress & netmask;
    const quint32 broadcast = network | ~netmask;
    if (prefixLength >= 31 || broadcast <= network + 1) {
        *errorMessage = QStringLiteral("The selected interface subnet has no scannable host range.");
        return false;
    }

    const quint64 hostCount =
        static_cast<quint64>(broadcast) - static_cast<quint64>(network) - 1;
    constexpr quint64 maximumHostCount = 4094;
    if (hostCount > maximumHostCount) {
        *errorMessage =
            QString("Subnet contains %1 host addresses; the scanner limit is %2. "
                    "Select a narrower interface/subnet.")
                .arg(hostCount)
                .arg(maximumHostCount);
        return false;
    }

    m_targets.clear();
    m_targetSet.clear();
    for (quint64 host = static_cast<quint64>(network) + 1;
         host < static_cast<quint64>(broadcast);
         ++host) {
        const quint32 address = static_cast<quint32>(host);
        if (address == localAddress) {
            continue;
        }
        const QString target = QHostAddress(address).toString();
        m_targets.append(target);
        m_targetSet.insert(target);
    }

    return !m_targets.isEmpty();
}

void ScanWorker::start(const QString &interfaceName)
{
    if (m_running) {
        cancel();
    }

    m_interfaceName = interfaceName.trimmed();
    m_targets.clear();
    m_targetSet.clear();
    m_nextTarget = 0;
    m_completed = 0;
    m_total = 0;
    m_finalizing = false;
    m_activeProcesses.clear();

    QString errorMessage;
    if (!buildTargets(m_interfaceName, &errorMessage)) {
        emit scanFailed(errorMessage);
        return;
    }

    m_total = m_targets.size();
    m_running = true;
    emit scanProgress(0, m_total);
    launchPendingProbes();
}

void ScanWorker::cancel()
{
    if (!m_running) {
        return;
    }

    m_running = false;
    m_targets.clear();
    m_activeProcesses.clear();

    const auto activeProcesses = findChildren<QProcess *>();
    for (QProcess *process : activeProcesses) {
        process->kill();
        process->deleteLater();
    }

    m_neighborProcess = nullptr;
    emit scanCancelled();
}

void ScanWorker::launchPendingProbes()
{
    if (!m_running || m_finalizing) {
        return;
    }

    while (m_activeProcesses.size() < m_maxConcurrentProbes &&
           m_nextTarget < m_targets.size()) {
        const QString target = m_targets.at(m_nextTarget++);
        auto *process = new QProcess(this);
        m_activeProcesses.insert(process, target);

        connect(process,
                qOverload<int, QProcess::ExitStatus>(&QProcess::finished),
                this,
                [this, process](int, QProcess::ExitStatus) {
            finishProbe(process);
        });
        connect(process, &QProcess::errorOccurred, this,
                [this, process](QProcess::ProcessError error) {
            if (error == QProcess::FailedToStart) {
                finishProbe(process);
            }
        });

        process->start(
            QStringLiteral("ping"),
            {QStringLiteral("-n"),
             QStringLiteral("-c"), QStringLiteral("1"),
             QStringLiteral("-W"), QStringLiteral("1"),
             QStringLiteral("-w"), QStringLiteral("2"),
             target});
    }

    if (m_nextTarget >= m_targets.size() && m_activeProcesses.isEmpty()) {
        readNeighborTable();
    }
}

void ScanWorker::finishProbe(QProcess *process)
{
    if (!m_running || !m_activeProcesses.contains(process)) {
        return;
    }

    m_activeProcesses.remove(process);
    process->deleteLater();

    ++m_completed;
    emit scanProgress(m_completed, m_total);

    if (m_completed >= m_total && m_activeProcesses.isEmpty()) {
        readNeighborTable();
        return;
    }

    launchPendingProbes();
}

void ScanWorker::readNeighborTable()
{
    if (!m_running || m_finalizing) {
        return;
    }

    m_finalizing = true;

    auto *process = new QProcess(this);
    m_neighborProcess = process;

    connect(process,
            qOverload<int, QProcess::ExitStatus>(&QProcess::finished),
            this,
            [this, process](int exitCode, QProcess::ExitStatus exitStatus) {
        if (m_neighborProcess != process || !m_running) {
            process->deleteLater();
            return;
        }

        m_neighborProcess = nullptr;
        m_running = false;

        if (exitStatus != QProcess::NormalExit || exitCode != 0) {
            const QString error = QString::fromLocal8Bit(
                process->readAllStandardError()).trimmed();
            emit scanFailed(error.isEmpty()
                ? QStringLiteral("Could not read the kernel neighbor table.")
                : error);
        } else {
            const QString output =
                QString::fromLocal8Bit(process->readAllStandardOutput());
            emit scanFinished(parseNeighborTable(output));
        }

        process->deleteLater();
    });

    connect(process, &QProcess::errorOccurred, this,
            [this, process](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart && m_neighborProcess == process) {
            m_neighborProcess = nullptr;
            m_running = false;
            emit scanFailed(process->errorString());
            process->deleteLater();
        }
    });

    process->start(
        QStringLiteral("ip"),
        {QStringLiteral("-4"), QStringLiteral("neigh"),
         QStringLiteral("show"), QStringLiteral("dev"), m_interfaceName});
}

QVector<DiscoveredDevice> ScanWorker::parseNeighborTable(const QString &output) const
{
    QVector<DiscoveredDevice> devices;
    QHash<QString, QString> seenAddresses;

    static const QRegularExpression validMacRegex(
        QStringLiteral("^(?!00:00:00:00:00:00)([0-9A-Fa-f]{2}:){5}[0-9A-Fa-f]{2}$"));

    for (const QString &line : output.split('\n')) {
        const QStringList tokens = line.split(' ', Qt::SkipEmptyParts);
        if (tokens.size() < 4) {
            continue;
        }

        QHostAddress address;
        if (!address.setAddress(tokens.first()) ||
            address.protocol() != QAbstractSocket::IPv4Protocol) {
            continue;
        }

        if (tokens.contains(QStringLiteral("FAILED")) ||
            tokens.contains(QStringLiteral("INCOMPLETE"))) {
            continue;
        }

        const int lladdrIndex = tokens.indexOf(QStringLiteral("lladdr"));
        if (lladdrIndex < 0 || lladdrIndex + 1 >= tokens.size()) {
            continue;
        }

        const QString mac = tokens.at(lladdrIndex + 1).toUpper();
        if (!validMacRegex.match(mac).hasMatch()) {
            continue;
        }

        const QString ip = address.toString();
        if (!m_targetSet.contains(ip) || seenAddresses.contains(ip)) {
            continue;
        }

        seenAddresses.insert(ip, mac);
        devices.append({ip, mac});
    }

    return devices;
}
