#pragma once

#include <QDialog>

namespace Ui {
    class ping_logger_dialog;
}

class PingTab;

class PingLoggerDialog : public QDialog {
    Q_OBJECT

public:
    explicit PingLoggerDialog(PingTab *associatedTab, QWidget *parent = nullptr);
    ~PingLoggerDialog() override;

private slots:
    void openRawLogFile();

private:
    Ui::ping_logger_dialog *ui;
    PingTab *m_tab;

    void updateInfoLabel(bool isRunning, const QString &host);
};
