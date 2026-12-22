#include "macchanger_widget.h"
#include "ui_macchanger_widget.h"
#include "terminal_about_dialog.h"
#include "terminal_help_dialog.h"
#include "ping_tab.h"
#include "config/config_store.h"
#include "mac_tab_controller.h"
#include "config/config_backup_service.h"
#include "config/config_import_dialog.h"
#include "system/autostart_manager.h"
#include "system/notification_service.h"
#include <QMessageBox>
#include <QProcess>
#include <QFile>
#include <QSystemTrayIcon>
#include <QMenu>
#include <QCloseEvent>
#include <QFileInfo>
#include <QDir>
#include <QCoreApplication>
#include <QPushButton>
#include <QShortcut>
#include <QKeySequence>
#include <QFileDialog>
#include <QDesktopServices>
#include <QUrl>
#include <QSet>

/* 
 * Конструктор главного окна. Инициализирует разметку UI, устанавливает маску ввода MAC,
 * включает крестики закрытия табов пинга, а также последовательно запускает 
 * создание сервисов и конфигурации, инициализацию трея, связей и хоткеев.
 * В конце определяет режим отображения (обычный или скрытый в трей).
 */
MacChangerWidget::MacChangerWidget(bool hasTraySupport, bool startInTray, QWidget *parent) 
    : QWidget(parent)
    , ui(new Ui::macchanger_widget)
    , trayIcon(nullptr)
    , m_hasTraySupport(hasTraySupport)
{
    ui->setupUi(this);
    m_configStore = new ConfigStore(this);

    MacTabWidgets macWidgets;
    macWidgets.interfaceSelector = ui->mac_iface_dropbox;
    macWidgets.aliasSelector = ui->mac_alias_dropbox;
    macWidgets.addressEntry = ui->mac_address_entry;
    macWidgets.currentMacLabel = ui->mac_current_lbl;
    macWidgets.permanentMacLabel = ui->mac_permaddr_lbl;
    macWidgets.alternativeNamesLabel = ui->mac_altname_lbl;
    macWidgets.aliasAddressLabel = ui->mac_alias_address_lbl;
    macWidgets.aliasAddressInfoLabel = ui->info_mac_alias_address_lbl;
    macWidgets.statusLabel = ui->mac_status_lbl;
    macWidgets.reloadInterfacesButton = ui->mac_reload_ifaces_btn;
    macWidgets.interfaceInfoButton = ui->mac_iface_info_btn;
    macWidgets.applyButton = ui->mac_apply_btn;
    macWidgets.defaultMacButton = ui->mac_default_addr_btn;
    macWidgets.editAliasesButton = ui->mac_alias_edit_btn;
    macWidgets.randomMacButton = ui->mac_random_btn;
    macWidgets.saveProfileButton = ui->mac_save_btn;

    m_macTabController = new MacTabController(this, m_configStore, macWidgets);

    m_scannerController = new ScannerController(
        this,
        ui->mac_iface_dropbox,
        ui->scan_table,
        ui->scan_status_lbl,
        ui->scan_progress,
        ui->scan_start_btn,
        ui->scan_cancel_btn,
        ui->scan_flush_arp_btn,
        ui->scan_save_btn,
        ui->scan_macchage_btn,
        m_configStore->aliases());
    connect(m_scannerController, &ScannerController::aliasesChanged,
            this, [this]() { m_macTabController->reloadAliases(); });
    connect(m_scannerController, &ScannerController::macChangeRequested,
            this, &MacChangerWidget::applyScannerSelection);

    if (m_hasTraySupport) {
        initTray();
    }
    m_notificationService = new NotificationService(trayIcon, m_hasTraySupport, this);

    setWindowIcon(QIcon(":/icon.png")); 
    
    initConnections();
    initShortcuts(); 
    
    ui->subtabs_ping->setTabsClosable(true);
    connect(ui->subtabs_ping, &QTabWidget::tabCloseRequested, this, &MacChangerWidget::closePingTab);

    createNewPingTab();

    statusBarLabel = new QLabel(this);
    statusBarLabel->setText(QString(" Version: %1").arg(QCoreApplication::applicationVersion()));
    
    statusBarLabel->setStyleSheet(
        "QLabel {"
        "    font-size: 11px;"
        "    padding: 3px 5px;"
        "    border-top: 1px solid rgba(128, 128, 128, 0.3);"
        "}"
    );
    
    ui->verticalLayout->addWidget(statusBarLabel);

    ui->sett_autostart_switch->blockSignals(true);
    ui->sett_autostart_switch->setChecked(AutostartManager::isEnabled());
    ui->sett_autostart_switch->blockSignals(false);

    setWindowTitle(QString("%1 Toolkit").arg(QCoreApplication::applicationName()));

    if (startInTray) {
        this->hide();
    } else {
        this->showNormal();
    }
}


/* 
 * Деструктор главного окна. Освобождает оперативную память, 
 * занятую автоматически сгенерированным классом разметки UI.
 */
MacChangerWidget::~MacChangerWidget() {
    delete ui;
}

/* 
 * Перехватывает событие закрытия окна (нажатие на крестик). 
 * Если операционная система поддерживает трей и иконка активна, окно скрывается, 
 * а само приложение остается работать в фоне. В противном случае программа закрывается.
 */
void MacChangerWidget::closeEvent(QCloseEvent *event) {
    if (m_hasTraySupport && trayIcon && trayIcon->isVisible()) {
        this->hide();
        event->ignore();
    } else {
        event->accept(); 
    }
}

/* 
 * Инициализирует пути к конфигурационным файлам. Создает скрытую папку проекта 
 * в домашней директории пользователя (~/.config/macchanger/) и пустой файл настроек, 
 * если они отсутствуют. Затем выполняет слияние с дефолтными настройками из ресурсов.
 */
/* 
 * Конструирует системный значок утилиты в трее (области уведомлений) ОС.
 * Задает иконку, всплывающую подсказку, собирает контекстное меню (Deploy, Restart, Exit) 
 * и настраивает разворачивание/сворачивание главного окна по клику на иконку.
 */
void MacChangerWidget::initTray() {
    trayIcon = new QSystemTrayIcon(this);

    trayIcon->setIcon(QIcon(":/icon.png")); 

    trayIcon->setToolTip("MAC Changer Tool");

    QMenu *trayMenu = new QMenu(this);
    QAction *actShow = trayMenu->addAction("Deploy");
    QAction *actRestart = trayMenu->addAction("Restart App");
    QAction *actExit = trayMenu->addAction("Exit");

    trayIcon->setContextMenu(trayMenu);
    trayIcon->show();

    connect(actShow, &QAction::triggered, this, &QWidget::showNormal);
    connect(actExit, &QAction::triggered, []() { qApp->quit(); });
    connect(actRestart, &QAction::triggered, this, &MacChangerWidget::handleCtrlShiftR);

    connect(trayIcon, &QSystemTrayIcon::activated, [this](QSystemTrayIcon::ActivationReason reason){
        if (reason == QSystemTrayIcon::Trigger) {
            if (this->isVisible()) this->hide();
            else this->showNormal();
        }
    });
}

/* 
 * Регистрирует сигналы и слоты для всех интерактивных элементов формы (дропбоксы, кнопки).
 * Устанавливает регулярное выражение на поле ввода MAC-адреса и настраивает 
 * динамическое изменение цвета его фона, если адрес введен некорректно или не полностью.
 */
void MacChangerWidget::initConnections() {
    
    connect(ui->cfg_reload_btn, &QPushButton::clicked, this, &MacChangerWidget::reloadConfigAction);
    connect(ui->cfg_open_btn, &QPushButton::clicked, this, &MacChangerWidget::openConfigAction);
    connect(ui->cfg_export_btn, &QPushButton::clicked, this, &MacChangerWidget::exportConfigAction);
    connect(ui->cfg_import_btn, &QPushButton::clicked, this, &MacChangerWidget::importConfigAction);

    
    connect(ui->mac_help_btn, &QPushButton::clicked, this, [this]() {
        TerminalHelpDialog::showHelp(this, "MAC Help", 0);
    });
    connect(ui->scan_help_lbl, &QPushButton::clicked, this, [this]() {
        TerminalHelpDialog::showHelp(this, "Scanner Help", 1);
    });


    connect(ui->ping_add_tab_btn, &QPushButton::clicked, this, &MacChangerWidget::createNewPingTab);

    connect(ui->sett_autostart_switch, &QCheckBox::toggled, this, &MacChangerWidget::onAutostartToggled);

    connect(ui->sett_about_btn, &QPushButton::clicked, this, &MacChangerWidget::showAboutDialog);
    connect(ui->sett_help_btn, &QPushButton::clicked, this, &MacChangerWidget::showHelpDialog);
    connect(ui->sett_ping_logs_folder_btn, &QPushButton::clicked, this, &MacChangerWidget::openLogsDirAction);
    connect(ui->sett_ping_logs_delete_btn, &QPushButton::clicked, this, &MacChangerWidget::deleteOldLogsAction); 






}

/* 
 * Считывает все сохраненные профили и алиасы MAC-адресов из INI-файла настроек 
 * и заполняет ими выпадающий список на форме, предварительно добавив пункт кастомного ввода.
 */
void MacChangerWidget::initShortcuts() {
    // Ctrl+Q - Полное закрытие программы
    QShortcut *shortcutCloseAll = new QShortcut(QKeySequence("Ctrl+Q"), this);
    connect(shortcutCloseAll, &QShortcut::activated, []() { qApp->quit(); });

    // Ctrl+W - Закрыть окно (свернуться в трей)
    QShortcut *shortcutMinimize = new QShortcut(QKeySequence("Ctrl+W"), this);
    connect(shortcutMinimize, &QShortcut::activated, this, &QWidget::hide);

    // Ctrl+T - Новая вкладка пинга
    QShortcut *shortcutNewTab = new QShortcut(QKeySequence("Ctrl+T"), this);
    connect(shortcutNewTab, &QShortcut::activated, this, &MacChangerWidget::handleCtrlT);

    // Ctrl+R - Обновить конфиг
    QShortcut *shortcutReloadConfig = new QShortcut(QKeySequence("Ctrl+R"), this);
    connect(shortcutReloadConfig, &QShortcut::activated, this, &MacChangerWidget::handleCtrlR);

    // Ctrl+Shift+R - Перезапустить окно приложения
    QShortcut *shortcutRestartApp = new QShortcut(QKeySequence("Ctrl+Shift+R"), this);
    connect(shortcutRestartApp, &QShortcut::activated, this, &MacChangerWidget::handleCtrlShiftR);

    // Ctrl+Enter - Запуск пинга или применение MAC
    QShortcut *shortcutConfirm = new QShortcut(QKeySequence("Ctrl+Return"), this);
    connect(shortcutConfirm, &QShortcut::activated, this, &MacChangerWidget::handleCtrlEnter);

    // Ctrl+Shift+W - Закрыть текущую вкладку пинга
    QShortcut *shortcutCloseTab = new QShortcut(QKeySequence("Ctrl+Shift+W"), this);
    connect(shortcutCloseTab, &QShortcut::activated, this, &MacChangerWidget::handleCtrlShiftW);
}

/* 
 * handleCtrlT: Слот для Ctrl+T. Создает новую вкладку сетевого мониторинга (пинга), 
 * если пользователь находится в данный момент на соответствующей вкладке приложения.
 */
void MacChangerWidget::handleCtrlT() {
    if (ui->main_tabs->currentIndex() == 1) {
        createNewPingTab();
    }
}

/* 
 * handleCtrlR: Слот для Ctrl+R. Перезагружает конфигурационный файл профилей с диска, 
 * если активна главная вкладка макченджера.
 */
void MacChangerWidget::handleCtrlR() {
    if (ui->main_tabs->currentIndex() == 0) {
        reloadConfigAction();
    }
}

/* 
 * handleCtrlShiftR: Слот для Ctrl+Shift+R. Перезапускает приложение: создает независимый 
 * дочерний процесс текущего бинарника и завершает работу текущей сессии утилиты.
 */
void MacChangerWidget::handleCtrlShiftR() {
    QProcess::startDetached(QCoreApplication::applicationFilePath(), QCoreApplication::arguments());
    qApp->quit();
}

/* 
 * handleCtrlShiftW: Слот для Ctrl+Shift+W. Находит индекс текущей активной вкладки пинга 
 * и, если она существует, отправляет её на процедуру закрытия.
 */
void MacChangerWidget::handleCtrlShiftW() {
    if (ui->main_tabs->currentIndex() == 1) {
        int currentSubTabIndex = ui->subtabs_ping->currentIndex();
        
        if (currentSubTabIndex != -1) {
            closePingTab(currentSubTabIndex);
        }
    }
}

/* 
 * handleCtrlEnter: Слот для Ctrl+Return. На вкладке макченджера имитирует нажатие кнопки Apply. 
 * На вкладке пинга находит активный монитор и программно нажимает на его кнопку Start/Stop.
 */
void MacChangerWidget::handleCtrlEnter() {
    int currentTab = ui->main_tabs->currentIndex();
    
    if (currentTab == 0) {
        if (ui->mac_apply_btn->isEnabled()) {
            m_macTabController->applyMacChange();
        }
    } 
    else if (currentTab == 1) {
        PingTab *activePingTab = qobject_cast<PingTab*>(ui->subtabs_ping->currentWidget());
        if (activePingTab) {
            QPushButton *toggleBtn = activePingTab->findChild<QPushButton*>("ping_toggle_btn");
            if (toggleBtn) {
                toggleBtn->click();
            }
        }
    }
}

/* 
 * Вызывает системную утилиту 'ip -o link show' для сканирования сетевых интерфейсов Linux. 
 * Парсит текстовый ответ, отсекает локальную петлю/лупбак (loopback, lo) и наполняет выпадающий список dropbox. 
 * В конце выставляет интерфейс по умолчанию из файла конфигурации.
 */
void MacChangerWidget::reloadConfigAction() {
    QString error;
    if (!m_configStore->reload(&error)) {
        QMessageBox::critical(
            this,
            "Configuration Reload Error",
            error);
        return;
    }

    m_macTabController->reloadAliases();
    QMessageBox::information(
        this,
        "Success",
        "The configuration file has been successfully re-read from the disk.");
}

void MacChangerWidget::openConfigAction() {
    const QString configPath = m_configStore->configFilePath();
    if (!QDesktopServices::openUrl(QUrl::fromLocalFile(configPath))) {
        QMessageBox::warning(
            this,
            "Could not open configuration",
            QString("The configuration file could not be opened:\n%1")
                .arg(configPath.toHtmlEscaped()));
    }
}

void MacChangerWidget::exportConfigAction() {
    const QString savePath = QFileDialog::getSaveFileName(
        this,
        "Export Configuration Backup",
        QDir::homePath() + "/macchanger_backup.ini",
        "Configuration Files (*.ini)");
    if (savePath.isEmpty()) {
        return;
    }

    QString error;
    if (!ConfigBackupService::exportTo(
            m_configStore->configFilePath(), savePath, &error)) {
        QMessageBox::critical(
            this,
            "Export Error",
            error);
        return;
    }

    QMessageBox::information(
        this,
        "Export Success",
        "Your configuration backup has been saved successfully.");
}

void MacChangerWidget::importConfigAction() {
    const QString importPath = QFileDialog::getOpenFileName(
        this,
        "Import Configuration Backup",
        QDir::homePath(),
        "Configuration Files (*.ini)");
    if (importPath.isEmpty()) {
        return;
    }

    QVector<ConfigBackupChange> changes;
    QString error;
    if (!ConfigBackupService::compare(
            m_configStore->configFilePath(), importPath, &changes, &error)) {
        QMessageBox::critical(this, "Import Error", error);
        return;
    }

    if (changes.isEmpty()) {
        QMessageBox::information(
            this,
            "Import Info",
            "The backup file configuration is completely identical to your current settings.");
        return;
    }

    ConfigImportDialog dialog(changes, this);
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
        QMessageBox::critical(this, "Import Error", error);
        return;
    }

    reloadConfigAction();
}

/*
 * Считывает имя выбранной сетевой карты и запускает процесс 'ip addr show'.
 * Программно создает модальное диалоговое окно со стилизованным текстовым полем
 * и выводит подробную системную информацию об интерфейсе.
 */
void MacChangerWidget::createNewPingTab() {
    PingTab *newPingTab = new PingTab(m_configStore->logsDirectory(), this); 
    
    int currentTabCount = ui->subtabs_ping->count();
    QString tabTitle = QString("№%1").arg(currentTabCount + 1);

    int newIndex = ui->subtabs_ping->addTab(newPingTab, tabTitle);
    ui->subtabs_ping->setCurrentIndex(newIndex);

    connect(newPingTab, &PingTab::networkLossDetected,
            m_notificationService, &NotificationService::collectNetworkLossAlert);

    connect(newPingTab, &PingTab::statusChanged, this, [this, newPingTab](bool isRunning) {
        int idx = ui->subtabs_ping->indexOf(newPingTab);
        if (idx != -1) {
            QString newTitle = QString("№%1").arg(idx + 1);
            if (isRunning) {
                ui->subtabs_ping->setTabText(idx, newTitle + " [Active]");
            } else {
                ui->subtabs_ping->setTabText(idx, newTitle);
            }
        }
    });
}

/* 
 * Закрывает вкладку сетевого мониторинга по её индексу. Включает защиту 
 * (не позволяет удалить единственный оставшийся таб). После удаления запускает цикл 
 * перенумерации оставшихся вкладок, полностью исключая дыры в порядке номеров.
 */
void MacChangerWidget::closePingTab(int index) {
    QWidget *tabPage = ui->subtabs_ping->widget(index);
    if (tabPage) {
        if (ui->subtabs_ping->count() <= 1) {
            return; 
        }

        ui->subtabs_ping->removeTab(index);
        tabPage->deleteLater(); 

        for (int i = 0; i < ui->subtabs_ping->count(); ++i) {
            QString currentText = ui->subtabs_ping->tabText(i);
            QString statusSuffix = currentText.contains("[Active]") ? " [Active]" : "";
            ui->subtabs_ping->setTabText(i, QString("№%1%2").arg(i + 1).arg(statusSuffix));
        }
    }
}

void MacChangerWidget::applyScannerSelection(
    const QString &macAddress,
    const QString &deviceName)
{
    ui->main_tabs->setCurrentIndex(0);
    m_macTabController->selectFromScanner(macAddress, deviceName);
}

void MacChangerWidget::onAutostartToggled(bool checked) {
    AutostartResult result = AutostartManager::setEnabled(checked);

    if (result.requiresConfirmation) {
        const QString action = checked
            ? QStringLiteral("replace")
            : QStringLiteral("remove");
        const QMessageBox::StandardButton reply = QMessageBox::warning(
            this,
            "Alternative App Detected",
            QString("The existing autostart entry points to another application:\n\n"
                    "%1\n\nDo you want to %2 this entry?")
                .arg(result.existingExec.toHtmlEscaped(), action),
            QMessageBox::Yes | QMessageBox::No);

        if (reply == QMessageBox::Yes) {
            result = AutostartManager::setEnabled(checked, true);
        } else {
            ui->sett_autostart_switch->blockSignals(true);
            ui->sett_autostart_switch->setChecked(!checked);
            ui->sett_autostart_switch->blockSignals(false);
            return;
        }
    }

    if (!result.success) {
        QMessageBox::critical(
            this,
            "Autostart Error",
            result.errorMessage.isEmpty()
                ? QStringLiteral("The autostart setting could not be updated.")
                : result.errorMessage);

        ui->sett_autostart_switch->blockSignals(true);
        ui->sett_autostart_switch->setChecked(!checked);
        ui->sett_autostart_switch->blockSignals(false);
    }
}

/* Переключение автозапуска с проверкой на уже существующий экземпляр в автозапуске(в том же файле, другие не учитываются) и попапом на ошибку */


/* Диалог About(лицензия) */
void MacChangerWidget::showAboutDialog() {
    TerminalAboutDialog::showAbout(this, "A graphical tool for fast MAC address modification, profile management, and multi-threaded network diagnostics.");
}

void MacChangerWidget::showHelpDialog(){
    TerminalHelpDialog::showHelp(this, "Help");
}

void MacChangerWidget::openLogsDirAction() {
    QDesktopServices::openUrl(QUrl::fromLocalFile(m_configStore->logsDirectory()));
}

void MacChangerWidget::deleteOldLogsAction() {
    QDir logsDir(m_configStore->logsDirectory());
    if (!logsDir.exists()) {
        QMessageBox::information(this, "Delete Logs", "Logs folder is already empty or does not exist.");
        return;
    }

    QSet<QString> activeLogFiles;
    for (int i = 0; i < ui->subtabs_ping->count(); ++i) {
        PingTab *tab = qobject_cast<PingTab*>(ui->subtabs_ping->widget(i));
        if (tab) {
            QString activeFile = tab->currentLogFileName();
            if (!activeFile.isEmpty()) {
                activeLogFiles.insert(activeFile);
            }
        }
    }

    QMessageBox::StandardButton reply = QMessageBox::question(this, "Confirm Deletion",
                                "Are you sure you want to delete all historical ping logs?\n"
                                "Active tab sessions will be fully protected.",
                                QMessageBox::Yes | QMessageBox::No);
    
    if (reply == QMessageBox::No) return;

    QStringList filters;
    filters << "ping_tab_*.log";

    int deletedCount = 0;
    int skippedCount = 0;

    QFileInfoList logFiles = logsDir.entryInfoList(filters, QDir::Files);
    for (const QFileInfo &fileInfo : logFiles) {
        QString fileName = fileInfo.fileName();

        if (activeLogFiles.contains(fileName)) {
            skippedCount++;
            continue;
        }

        if (QFile::remove(fileInfo.absoluteFilePath())) {
            deletedCount++;
        }
    }

    if (deletedCount == 0 && skippedCount == 0) {
        QMessageBox::information(this, "Logs Cleaned", "No log files found to delete.");
    } else {
        QString statusMessage = QString("Successfully deleted %1 old log file(s).").arg(deletedCount);
        if (skippedCount > 0) {
            statusMessage.append(QString("\n%1 active tab session(s) skipped and protected.").arg(skippedCount));
        }
        QMessageBox::information(this, "Logs Cleaned", statusMessage);
    }
}