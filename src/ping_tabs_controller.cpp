#include "ping_tabs_controller.h"

#include "ping_tab.h"
#include "system/notification_service.h"

#include <QPushButton>
#include <QSystemTrayIcon>
#include <QTabWidget>

PingTabsController::PingTabsController(QWidget *dialogParent,
                                       QTabWidget *tabs,
                                       const QString &logsDirectory,
                                       QSystemTrayIcon *trayIcon,
                                       bool notificationsEnabled)
    : QObject(dialogParent)
    , m_dialogParent(dialogParent)
    , m_tabs(tabs)
    , m_logsDirectory(logsDirectory)
    , m_notificationService(
          new NotificationService(trayIcon, notificationsEnabled, this))
{
    m_tabs->setTabsClosable(true);
    connect(m_tabs, &QTabWidget::tabCloseRequested,
            this, &PingTabsController::closeTab);
    createNewTab();
}

void PingTabsController::createNewTab()
{
    auto *tab = new PingTab(m_logsDirectory, m_dialogParent);
    const int index = m_tabs->addTab(
        tab,
        QStringLiteral("№%1").arg(m_tabs->count() + 1));
    m_tabs->setCurrentIndex(index);

    connect(tab, &PingTab::networkLossDetected,
            m_notificationService, &NotificationService::collectNetworkLossAlert);
    connect(tab, &PingTab::statusChanged,
            this, [this, tab](bool isRunning) {
        const int tabIndex = m_tabs->indexOf(tab);
        if (tabIndex < 0) {
            return;
        }

        const QString title = QStringLiteral("№%1").arg(tabIndex + 1);
        m_tabs->setTabText(
            tabIndex,
            isRunning ? title + QStringLiteral(" [Active]") : title);
    });
}

void PingTabsController::closeCurrentTab()
{
    closeTab(m_tabs->currentIndex());
}

void PingTabsController::toggleCurrentPing()
{
    auto *tab = qobject_cast<PingTab *>(m_tabs->currentWidget());
    if (!tab) {
        return;
    }

    auto *toggleButton = tab->findChild<QPushButton *>(
        QStringLiteral("ping_toggle_btn"));
    if (toggleButton) {
        toggleButton->click();
    }
}

void PingTabsController::closeTab(int index)
{
    if (index < 0 || index >= m_tabs->count() || m_tabs->count() <= 1) {
        return;
    }

    QWidget *tabPage = m_tabs->widget(index);
    if (!tabPage) {
        return;
    }

    m_tabs->removeTab(index);
    tabPage->deleteLater();
    renumberTabs();
}

void PingTabsController::renumberTabs()
{
    for (int i = 0; i < m_tabs->count(); ++i) {
        const bool isRunning =
            m_tabs->tabText(i).contains(QStringLiteral("[Active]"));
        const QString title = QStringLiteral("№%1").arg(i + 1);
        m_tabs->setTabText(
            i,
            isRunning ? title + QStringLiteral(" [Active]") : title);
    }
}
