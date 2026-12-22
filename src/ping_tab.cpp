#include "ping_tab.h"
#include "ping_logger_dialog.h"
#include "ui_ping_tab.h"

#include "ping/ping_log_model.h"
#include "ping/ping_session.h"
#include "system/command_task.h"
#include "terminal_help_dialog.h"

#include <QAbstractSocket>
#include <QHostAddress>
#include <QMessageBox>
#include <QStringList>
#include <QPushButton>
#include <QStyle>

PingTab::PingTab(const QString &logsDirectory, QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::ping_tab)
    , m_session(new PingSession(logsDirectory, this))
{
    ui->setupUi(this);

    connect(m_session, &PingSession::logStarted,
            this, &PingTab::logStarted);
    connect(m_session, &PingSession::logStopped,
            this, &PingTab::logStopped);
    connect(m_session, &PingSession::logSuccessReceived,
            this, &PingTab::logSuccessReceived);
    connect(m_session, &PingSession::logLossDetected,
            this, &PingTab::logLossDetected);
    connect(m_session, &PingSession::logInternalTimerTriggered,
            this, &PingTab::logInternalTimerTriggered);

    connect(m_session, &PingSession::statusChanged, this, [this](bool isRunning) {
        ui->ping_toggle_btn->setEnabled(true);
        ui->ping_toggle_btn->setText(isRunning ? "Stop Ping" : "Start Ping");
        ui->ping_toggle_btn->setProperty(
            "state", isRunning ? "active" : "default");
        ui->ping_toggle_btn->style()->unpolish(ui->ping_toggle_btn);
        ui->ping_toggle_btn->style()->polish(ui->ping_toggle_btn);

        if (isRunning) {
            ui->ping_status_lbl->setText(
                QString("Status: Monitoring %1...").arg(m_session->targetHost()));
            ui->ping_status_lbl->setProperty("state", "active");
        } else {
            ui->ping_status_lbl->setText("Status: Ready");
            ui->ping_status_lbl->setProperty("state", "default");
        }

        ui->ping_status_lbl->style()->unpolish(ui->ping_status_lbl);
        ui->ping_status_lbl->style()->polish(ui->ping_status_lbl);
        emit statusChanged(isRunning);
    });

    connect(m_session, &PingSession::replyReceived, this,
            [this](double currentRtt, double averageRtt) {
        ui->ping_current_entry->setText(formatRttValue(currentRtt));
        ui->ping_avg_entry->setText(formatRttValue(averageRtt));
        setCurrentPingDanger(false);
        ui->ping_graph_widget->addRttPoint(currentRtt, false);
    });

    connect(m_session, &PingSession::packetLossReceived, this,
            [this](int lostPackets) {
        ui->ping_loss_entry->setText(QString::number(lostPackets));
        ui->ping_current_entry->setText("Timeout");
        setCurrentPingDanger(true);
        ui->ping_graph_widget->addRttPoint(0.0, true);
    });

    connect(m_session, &PingSession::networkLossDetected, this,
            [this](const QString &host, const QString &error) {
        if (ui->ping_notify_switch->isChecked()) {
            emit networkLossDetected(host, error);
        }
    });

    connect(m_session, &PingSession::processError, this,
            [this](const QString &message) {
        QMessageBox::critical(
            this,
            "Ping Execution Error",
            QString("<b>Ping process error:</b><br><font color='#ff4f4f'>%1</font>")
                .arg(message.toHtmlEscaped()));
    });

    connect(ui->ping_toggle_btn, &QPushButton::clicked,
            this, &PingTab::togglePing);
    connect(ui->ping_masc_increase_btn, &QPushButton::clicked,
            this, [this]() { onOctetChanged(1); });
    connect(ui->ping_masc_decrease_btn, &QPushButton::clicked,
            this, [this]() { onOctetChanged(-1); });
    connect(ui->ping_log_clear_btn, &QPushButton::clicked,
            this, &PingTab::clearCurrentLog);

    connect(ui->ping_help_btn, &QPushButton::clicked, this, [this]() {
        TerminalHelpDialog::showHelp(this, "Ping Help", 2);
    });

    connect(ui->ping_logger_btn, &QPushButton::clicked, this, [this]() {
        auto *dialog = new PingLoggerDialog(this, this);
        dialog->setAttribute(Qt::WA_DeleteOnClose);
        dialog->show();
    });

    ui->ping_graph_switch->setChecked(true);
    connect(ui->ping_graph_switch, &SwitchButton::toggled, this, [this](bool checked) {
        ui->ping_graph_widget->setGraphEnabled(checked);
        if (!checked) {
            ui->ping_graph_widget->clearGraph();
        }
    });

    ui->ping_notify_switch->setChecked(true);
    autoDetectSystemGateway();
    connect(ui->ping_gateway_btn, &QPushButton::clicked, this, [this]() {
        autoDetectSystemGateway(true);
    });
}

PingTab::~PingTab()
{
    delete ui;
}

QString PingTab::targetHost() const
{
    if (m_session && m_session->isRunning()) {
        return m_session->targetHost();
    }
    return ui->ping_ip_entry->text().trimmed();
}

QString PingTab::currentLogFileName() const
{
    return m_session ? m_session->currentLogFileName() : QString();
}

QString PingTab::absoluteLogFilePath() const
{
    return m_session ? m_session->absoluteLogFilePath() : QString();
}

bool PingTab::isPingRunning() const
{
    return m_session && m_session->isRunning();
}

PingLogModel *PingTab::loggerModel() const
{
    return m_session ? m_session->loggerModel() : nullptr;
}

void PingTab::autoDetectSystemGateway(bool overwriteCurrent)
{
    if (m_gatewayTask) {
        return;
    }

    ui->ping_gateway_btn->setEnabled(false);
    auto *task = new CommandTask(
        QStringLiteral("ip"),
        {QStringLiteral("-4"), QStringLiteral("route"), QStringLiteral("show"),
         QStringLiteral("default")},
        5000,
        this);
    m_gatewayTask = task;

    connect(task, &CommandTask::finished, this,
            [this, task, overwriteCurrent](const CommandResult &result) {
        if (m_gatewayTask == task) {
            m_gatewayTask = nullptr;
            ui->ping_gateway_btn->setEnabled(true);
        }

        QString gatewayAddress;
        if (result.success()) {
            const QString output = QString::fromLocal8Bit(result.standardOutput);
            for (const QString &line : output.split('\n')) {
                const QStringList tokens = line.split(' ', Qt::SkipEmptyParts);
                for (int i = 0; i + 1 < tokens.size(); ++i) {
                    if (tokens.at(i) != QStringLiteral("via")) {
                        continue;
                    }

                    QHostAddress address;
                    if (address.setAddress(tokens.at(i + 1)) &&
                        address.protocol() == QAbstractSocket::IPv4Protocol) {
                        gatewayAddress = address.toString();
                    }
                    break;
                }

                if (!gatewayAddress.isEmpty()) {
                    break;
                }
            }
        }

        if (!gatewayAddress.isEmpty()) {
            if (overwriteCurrent || ui->ping_ip_entry->text().trimmed().isEmpty()) {
                ui->ping_ip_entry->setText(gatewayAddress);
            }
            if (overwriteCurrent) {
                ui->ping_status_lbl->setText(
                    QString("Status: Default gateway set to %1").arg(gatewayAddress));
                ui->ping_status_lbl->setProperty("state", "default");
                ui->ping_status_lbl->style()->unpolish(ui->ping_status_lbl);
                ui->ping_status_lbl->style()->polish(ui->ping_status_lbl);
            }
        } else if (overwriteCurrent) {
            QString details = QString::fromLocal8Bit(result.standardError).trimmed();
            if (details.isEmpty()) {
                details = result.errorString;
            }
            ui->ping_status_lbl->setText(
                details.isEmpty()
                    ? QStringLiteral("Status: No default IPv4 gateway found.")
                    : QStringLiteral("Status: Could not read gateway: %1").arg(details));
            ui->ping_status_lbl->setProperty("state", "default");
            ui->ping_status_lbl->style()->unpolish(ui->ping_status_lbl);
            ui->ping_status_lbl->style()->polish(ui->ping_status_lbl);
        }

        task->deleteLater();
    });

    task->start();
}

void PingTab::onOctetChanged(int value)
{
    const QString currentIp = ui->ping_ip_entry->text().trimmed();
    const QStringList parts = currentIp.split('.');
    if (parts.size() != 4) {
        return;
    }

    bool ok = false;
    int thirdOctet = parts.at(2).toInt(&ok);
    if (!ok) {
        return;
    }

    thirdOctet += value;
    if (thirdOctet < 0) {
        thirdOctet = 255;
    } else if (thirdOctet > 255) {
        thirdOctet = 0;
    }

    ui->ping_ip_entry->setText(
        QString("%1.%2.%3.%4")
            .arg(parts.at(0), parts.at(1))
            .arg(thirdOctet)
            .arg(parts.at(3)));
}

void PingTab::togglePing()
{
    if (m_session->isRunning()) {
        ui->ping_toggle_btn->setEnabled(false);
        ui->ping_toggle_btn->setText("Stopping...");
        ui->ping_toggle_btn->setProperty("state", "stopping");
        ui->ping_toggle_btn->style()->unpolish(ui->ping_toggle_btn);
        ui->ping_toggle_btn->style()->polish(ui->ping_toggle_btn);
        ui->ping_status_lbl->setText("Status: Stopping process...");
        m_session->stop();
        return;
    }

    const QString target = ui->ping_ip_entry->text().trimmed();
    if (target.isEmpty()) {
        return;
    }

    ui->ping_current_entry->setText("--");
    ui->ping_avg_entry->setText("--");
    ui->ping_loss_entry->setText("0");
    ui->ping_graph_widget->clearGraph();
    setCurrentPingDanger(false);

    if (!m_session->start(target)) {
        QMessageBox::warning(
            this,
            "Could not start ping",
            "The ping session could not be started.");
    }
}

void PingTab::clearCurrentLog()
{
    if (m_session) {
        m_session->clearRawLog();
    }
}

void PingTab::setCurrentPingDanger(bool isDanger)
{
    if (ui->ping_current_entry->property("danger").toBool() != isDanger) {
        ui->ping_current_entry->setProperty("danger", isDanger);
        ui->ping_current_entry->style()->unpolish(ui->ping_current_entry);
        ui->ping_current_entry->style()->polish(ui->ping_current_entry);
        ui->ping_current_entry->update();
    }

    if (isDanger) {
        ui->ping_status_lbl->setText(
            QString("Status Alert: Connection lost to %1!").arg(targetHost()));
        ui->ping_status_lbl->setProperty("state", "danger");
    } else if (m_session->isRunning()) {
        ui->ping_status_lbl->setText(
            QString("Status: Monitoring %1...").arg(targetHost()));
        ui->ping_status_lbl->setProperty("state", "active");
    }

    ui->ping_status_lbl->style()->unpolish(ui->ping_status_lbl);
    ui->ping_status_lbl->style()->polish(ui->ping_status_lbl);
}

QString PingTab::formatRttValue(double rttMs)
{
    if (rttMs > 9999.0) {
        return QString::number(rttMs / 1000.0, 'f', 2) + " s";
    }
    return QString::number(rttMs, 'f', 1) + " ms";
}
