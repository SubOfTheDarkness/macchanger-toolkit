#pragma once

#include <QDialog>

#include "config_backup_service.h"

class ConfigImportDialog final : public QDialog {
public:
    enum class Strategy {
        Cancel,
        Merge,
        Replace
    };

    ConfigImportDialog(const QVector<ConfigBackupChange> &changes,
                       QWidget *parent = nullptr);

    Strategy selectedStrategy() const;

private:
    Strategy m_strategy = Strategy::Cancel;
};
