#include "ping_logger_dialog.h"
#include "ui_ping_logger_dialog.h"
#include "ping_tab.h"
#include "ping/ping_log_model.h"

#include <QAbstractItemModel>
#include <QDesktopServices>
#include <QFileInfo>
#include <QListView>
#include <QPushButton>
#include <QUrl>

PingLoggerDialog::PingLoggerDialog(PingTab *associatedTab, QWidget *parent)
    : QDialog(parent)
    , ui(new Ui::ping_logger_dialog)
    , m_tab(associatedTab)
{
    ui->setupUi(this);

    setWindowTitle(QString("Session Live Logger — %1").arg(m_tab->targetHost()));
    ui->ping_logger_list->setModel(m_tab->loggerModel());
    ui->ping_logger_list->scrollToBottom();

    updateInfoLabel(m_tab->isPingRunning(), m_tab->targetHost());

    connect(m_tab, &PingTab::statusChanged, this, [this](bool isRunning) {
        updateInfoLabel(isRunning, m_tab->targetHost());
    });
    connect(m_tab, &PingTab::logStarted, this, [this](const QString &host) {
        updateInfoLabel(true, host);
    });
    connect(m_tab, &PingTab::logStopped, this, [this]() {
        updateInfoLabel(false, m_tab->targetHost());
    });

    connect(m_tab->loggerModel(), &QAbstractItemModel::rowsInserted,
            this, [this]() {
        ui->ping_logger_list->scrollToBottom();
    });
    connect(ui->ping_logger_open_file_btn, &QPushButton::clicked,
            this, &PingLoggerDialog::openRawLogFile);
}

PingLoggerDialog::~PingLoggerDialog()
{
    delete ui;
}

void PingLoggerDialog::updateInfoLabel(bool isRunning, const QString &host)
{
    if (host.isEmpty() || host == "--") {
        ui->ping_logger_info_lbl->setText("Status: <N/a>");
    } else {
        ui->ping_logger_info_lbl->setText(
            QString("Pinging: %1 [%2]").arg(host.toHtmlEscaped(),
                                             isRunning ? "Active" : "Paused"));
    }
}

void PingLoggerDialog::openRawLogFile()
{
    if (!m_tab) {
        return;
    }

    const QString fullPath = m_tab->absoluteLogFilePath();
    if (QFileInfo::exists(fullPath)) {
        QDesktopServices::openUrl(QUrl::fromLocalFile(fullPath));
    }
}
