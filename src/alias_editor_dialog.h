#pragma once

#include <QDialog>

class QTableWidget;
class AliasRepository;

class AliasEditorDialog final : public QDialog {
    Q_OBJECT

public:
    explicit AliasEditorDialog(AliasRepository *repository,
                               QWidget *parent = nullptr);

private:
    AliasRepository *m_repository = nullptr;
    QTableWidget *m_table = nullptr;

    void loadEntries();
    void addEntry();
    void removeSelectedEntries();
    void saveEntries();
};
