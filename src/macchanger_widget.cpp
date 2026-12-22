#include "macchanger_widget.h"
#include "ui_macchanger_widget.h"
#include "ping_tab.h"
#include "terminal_help_dialog.h"
#include "config/config_store.h"
#include "config_backup_controller.h"
#include "mac_tab_controller.h"
#include "system/notification_service.h"
#include <QMessageBox>
#include <QAction>
#include <QTabWidget>
#include <QProcess>
#include <QSystemTrayIcon>
#include <QMenu>
#include <QCloseEvent>
#include <QCoreApplication>
#include <QPushButton>
#include <QShortcut>
#include <QKeySequence>

/*
 * Builds the main window and coordinates the application-level controllers.
 */
MacChangerWidget::MacChangerWidget(bool hasTraySupport, bool startInTray, QWidget *parent) 
    : QWidget(parent)
    , ui(new Ui::macchanger_widget)
    , trayIcon(nullptr)
    , m_hasTraySupport(hasTraySupport)
{
    ui->setupUi(this);
    m_configStore = new ConfigStore(this);

    m_configBackupController = new ConfigBackupController(
        this,
        m_configStore,
        ui->cfg_reload_btn,
        ui->cfg_open_btn,
        ui->cfg_export_btn,
        ui->cfg_import_btn);
    connect(m_configBackupController, &ConfigBackupController::configurationReloaded,
            this, [this]() { m_macTabController->reloadAliases(); });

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

    m_settingsController = new SettingsController(
        this,
        m_configStore,
        ui->sett_autostart_switch,
        ui->sett_about_btn,
        ui->sett_help_btn,
        ui->sett_ping_logs_folder_btn,
        ui->sett_ping_logs_delete_btn,
        ui->subtabs_ping);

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

    setWindowTitle(QString("%1 Toolkit").arg(QCoreApplication::applicationName()));

    if (startInTray) {
        this->hide();
    } else {
        this->showNormal();
    }
}


/*
 * Controllers keep non-owning references to form widgets, so destroy them
 * before the generated UI object.
 */
MacChangerWidget::~MacChangerWidget()
{
    delete m_settingsController;
    m_settingsController = nullptr;

    delete m_scannerController;
    m_scannerController = nullptr;

    delete m_macTabController;
    m_macTabController = nullptr;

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
 * Wires application-level actions that are not owned by a tab controller.
 */
void MacChangerWidget::initConnections()
{
    

    
    connect(ui->mac_help_btn, &QPushButton::clicked, this, [this]() {
        TerminalHelpDialog::showHelp(this, "MAC Help", 0);
    });
    connect(ui->scan_help_lbl, &QPushButton::clicked, this, [this]() {
        TerminalHelpDialog::showHelp(this, "Scanner Help", 1);
    });


    connect(ui->ping_add_tab_btn, &QPushButton::clicked, this, &MacChangerWidget::createNewPingTab);



}

/*
 * Registers application-wide keyboard shortcuts.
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
 * Reloads the user configuration and refreshes the alias selector.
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
 * Closes a ping tab while preserving at least one tab and renumbering the rest.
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

