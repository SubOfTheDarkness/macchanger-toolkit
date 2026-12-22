#include "alias_editor_dialog.h"
#include "alias_repository.h"

#include <QAbstractItemView>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QSet>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>

#include <algorithm>
#include <functional>

AliasEditorDialog::AliasEditorDialog(AliasRepository *repository, QWidget *parent)
    : QDialog(parent)
    , m_repository(repository)
{
    setWindowTitle(QStringLiteral("MAC alias editor"));
    resize(620, 420);

    auto *mainLayout = new QVBoxLayout(this);
    auto *description = new QLabel(
        QStringLiteral("Manage saved MAC aliases. Names and MAC addresses can be edited directly."),
        this);
    description->setWordWrap(true);
    mainLayout->addWidget(description);

    m_table = new QTableWidget(this);
    m_table->setColumnCount(2);
    m_table->setHorizontalHeaderLabels(
        {QStringLiteral("Alias"), QStringLiteral("MAC address")});
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_table->setEditTriggers(
        QAbstractItemView::DoubleClicked |
        QAbstractItemView::SelectedClicked |
        QAbstractItemView::EditKeyPressed);
    m_table->setSortingEnabled(false);
    m_table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    mainLayout->addWidget(m_table);

    auto *buttonLayout = new QHBoxLayout();
    auto *addButton = new QPushButton(QStringLiteral("Add"), this);
    auto *removeButton = new QPushButton(QStringLiteral("Remove"), this);
    auto *saveButton = new QPushButton(QStringLiteral("Save"), this);
    auto *cancelButton = new QPushButton(QStringLiteral("Cancel"), this);

    buttonLayout->addWidget(addButton);
    buttonLayout->addWidget(removeButton);
    buttonLayout->addStretch();
    buttonLayout->addWidget(saveButton);
    buttonLayout->addWidget(cancelButton);
    mainLayout->addLayout(buttonLayout);

    connect(addButton, &QPushButton::clicked, this, &AliasEditorDialog::addEntry);
    connect(removeButton, &QPushButton::clicked,
            this, &AliasEditorDialog::removeSelectedEntries);
    connect(saveButton, &QPushButton::clicked,
            this, &AliasEditorDialog::saveEntries);
    connect(cancelButton, &QPushButton::clicked, this, &QDialog::reject);

    loadEntries();
}

void AliasEditorDialog::loadEntries()
{
    m_table->setRowCount(0);
    if (!m_repository) {
        return;
    }

    const QVector<AliasEntry> entries = m_repository->entries();
    for (const AliasEntry &entry : entries) {
        const int row = m_table->rowCount();
        m_table->insertRow(row);
        m_table->setItem(row, 0, new QTableWidgetItem(entry.name));
        m_table->setItem(row, 1, new QTableWidgetItem(entry.mac));
    }
}

void AliasEditorDialog::addEntry()
{
    const int row = m_table->rowCount();
    m_table->insertRow(row);
    m_table->setItem(row, 0, new QTableWidgetItem());
    m_table->setItem(row, 1, new QTableWidgetItem());
    m_table->setCurrentCell(row, 0);
    m_table->editItem(m_table->item(row, 0));
}

void AliasEditorDialog::removeSelectedEntries()
{
    QSet<int> rows;
    for (const QModelIndex &index : m_table->selectionModel()->selectedRows()) {
        rows.insert(index.row());
    }

    QList<int> sortedRows = rows.values();
    std::sort(sortedRows.begin(), sortedRows.end(), std::greater<int>());
    for (int row : sortedRows) {
        m_table->removeRow(row);
    }
}

void AliasEditorDialog::saveEntries()
{
    if (!m_repository) {
        QMessageBox::critical(this, QStringLiteral("Error"),
                              QStringLiteral("Alias storage is not available."));
        return;
    }

    QVector<AliasEntry> entries;
    entries.reserve(m_table->rowCount());

    for (int row = 0; row < m_table->rowCount(); ++row) {
        const QTableWidgetItem *nameItem = m_table->item(row, 0);
        const QTableWidgetItem *macItem = m_table->item(row, 1);
        entries.append({
            nameItem ? nameItem->text().trimmed() : QString(),
            macItem ? macItem->text().trimmed() : QString()
        });
    }

    QString error;
    if (!m_repository->replaceAll(entries, &error)) {
        QMessageBox::warning(this, QStringLiteral("Could not save aliases"), error);
        return;
    }

    accept();
}
