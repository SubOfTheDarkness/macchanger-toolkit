#pragma once

#include <QMap>
#include <QString>
#include <QVector>

class QSettings;

enum class ConfigChangeType {
    Added,
    Modified,
    Removed
};

struct ConfigBackupChange {
    QString key;
    QString currentValue;
    QString backupValue;
    ConfigChangeType type = ConfigChangeType::Added;
};

class ConfigBackupService final {
public:
    static bool compare(const QString &currentConfigPath,
                        const QString &backupPath,
                        QVector<ConfigBackupChange> *changes,
                        QString *errorMessage = nullptr);

    static bool exportTo(const QString &currentConfigPath,
                         const QString &destinationPath,
                         QString *errorMessage = nullptr);

    static bool mergeInto(QSettings *currentSettings,
                          const QString &backupPath,
                          QString *errorMessage = nullptr);

    static bool replaceWith(const QString &currentConfigPath,
                            const QString &backupPath,
                            QString *errorMessage = nullptr);
};
