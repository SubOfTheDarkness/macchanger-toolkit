#include "config_import_dialog.h"

#include <QAbstractItemView>
#include <QBrush>
#include <QColor>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>

namespace {

QString statusText(ConfigChangeType type)
{
    switch (type) {
    case ConfigChangeType::Added:
        return QStringLiteral("Added");
    case ConfigChangeType::Modified:
        return QStringLiteral("Modified");
    case ConfigChangeType::Removed:
        return QStringLiteral("Only in current");
    }

    return {};
}

QColor statusColor(ConfigChangeType type)
{
    switch (type) {
    case ConfigChangeType::Added:
        return QColor(QStringLiteral("#28a745"));
    case ConfigChangeType::Modified:
        return QColor(QStringLiteral("#00C3FF"));
    case ConfigChangeType::Removed:
        return QColor(QStringLiteral("#ff4f4f"));
    }

    return QColor();
}

} // namespace

ConfigImportDialog::ConfigImportDialog(
    const QVector<ConfigBackupChange> &changes,
    QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(QStringLiteral("Configuration Conflict Analysis"));
    setMinimumSize(720, 420);

    auto *mainLayout = new QVBoxLayout(this);
    auto *description = new QLabel(
        QStringLiteral("Differences between the current configuration and the selected backup:"),
        this);
    description->setWordWrap(true);
    mainLayout->addWidget(description);

    auto *diffTable = new QTableWidget(this);
    diffTable->setColumnCount(4);
    diffTable->setHorizontalHeaderLabels({
        QStringLiteral("Configuration key"),
        QStringLiteral("Current value"),
        QStringLiteral("Backup value"),
        QStringLiteral("Change")
    });
    diffTable->setRowCount(changes.size());
    diffTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    diffTable->setSelectionMode(QAbstractItemView::SingleSelection);
    diffTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    diffTable->verticalHeader()->setVisible(false);
    diffTable->horizontalHeader()->setStretchLastSection(true);

    for (int row = 0; row < changes.size(); ++row) {
        const ConfigBackupChange &change = changes.at(row);
        diffTable->setItem(row, 0, new QTableWidgetItem(change.key));
        diffTable->setItem(row, 1, new QTableWidgetItem(change.currentValue));
        diffTable->setItem(row, 2, new QTableWidgetItem(change.backupValue));

        auto *status = new QTableWidgetItem(statusText(change.type));
        status->setForeground(QBrush(statusColor(change.type)));
        diffTable->setItem(row, 3, status);
    }

    diffTable->resizeColumnsToContents();
    mainLayout->addWidget(diffTable);

    auto *descriptionLabel = new QLabel(
        QStringLiteral(
            "Merge: keep local-only entries and apply values from the backup, "
            "including updates to conflicting keys.\n"
            "Replace: replace the complete configuration with the backup."),
        this);
    descriptionLabel->setWordWrap(true);
    mainLayout->addWidget(descriptionLabel);

    auto *buttonLayout = new QHBoxLayout();
    auto *mergeButton = new QPushButton(QStringLiteral("Merge Configs"), this);
    auto *replaceButton = new QPushButton(QStringLiteral("Replace Entirely"), this);
    auto *cancelButton = new QPushButton(QStringLiteral("Cancel"), this);

    buttonLayout->addWidget(mergeButton);
    buttonLayout->addWidget(replaceButton);
    buttonLayout->addStretch();
    buttonLayout->addWidget(cancelButton);
    mainLayout->addLayout(buttonLayout);

    connect(mergeButton, &QPushButton::clicked, this, [this]() {
        m_strategy = Strategy::Merge;
        accept();
    });
    connect(replaceButton, &QPushButton::clicked, this, [this]() {
        m_strategy = Strategy::Replace;
        accept();
    });
    connect(cancelButton, &QPushButton::clicked, this, [this]() {
        m_strategy = Strategy::Cancel;
        reject();
    });
}

ConfigImportDialog::Strategy ConfigImportDialog::selectedStrategy() const
{
    return m_strategy;
}
