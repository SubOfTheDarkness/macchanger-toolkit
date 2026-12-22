#include "config_backup_service.h"

#include <QDir>
#include <QFile>
#include <QMap>
#include <QStringList>
#include <QVariant>
#include <QFileInfo>
#include <QSaveFile>
#include <QSettings>

namespace {

void setError(QString *errorMessage, const QString &message)
{
    if (errorMessage) {
        *errorMessage = message;
    }
}

bool isHelpKey(const QString &key)
{
    const QStringList parts = key.split(QLatin1Char('/'), Qt::SkipEmptyParts);
    for (const QString &part : parts) {
        if (part.startsWith(QStringLiteral("HELP_"))) {
            return true;
        }
    }
    return false;
}

QString normalizedValue(const QString &key, const QVariant &value)
{
    const QString text = value.toString().trimmed();
    if (key.startsWith(QStringLiteral("MAC_ALIASES/"))) {
        return text.toUpper();
    }
    return text;
}

QString pathIdentity(const QString &path)
{
    const QFileInfo info(path);
    const QString canonical = info.canonicalFilePath();
    return QDir::cleanPath(
        canonical.isEmpty() ? info.absoluteFilePath() : canonical);
}

bool readUserValues(const QString &path,
                    QMap<QString, QString> *values,
                    QString *errorMessage)
{
    if (!values) {
        setError(errorMessage, QStringLiteral("No destination was provided for configuration data."));
        return false;
    }

    QFileInfo fileInfo(path);
    if (!fileInfo.exists() || !fileInfo.isFile()) {
        setError(errorMessage,
                 QStringLiteral("Configuration file does not exist: %1").arg(path));
        return false;
    }

    QSettings settings(path, QSettings::IniFormat);
    settings.sync();
    if (settings.status() != QSettings::NoError) {
        setError(errorMessage,
                 QStringLiteral("Could not read configuration file: %1").arg(path));
        return false;
    }

    values->clear();
    for (const QString &key : settings.allKeys()) {
        if (!isHelpKey(key)) {
            values->insert(key, normalizedValue(key, settings.value(key)));
        }
    }
    return true;
}

bool copyFileAtomically(const QString &sourcePath,
                        const QString &destinationPath,
                        QString *errorMessage)
{
    QFile source(sourcePath);
    if (!source.open(QIODevice::ReadOnly)) {
        setError(errorMessage,
                 QStringLiteral("Could not open source configuration: %1").arg(source.errorString()));
        return false;
    }

    QSaveFile destination(destinationPath);
    destination.setDirectWriteFallback(false);
    if (!destination.open(QIODevice::WriteOnly)) {
        setError(errorMessage,
                 QStringLiteral("Could not create destination file: %1").arg(destination.errorString()));
        return false;
    }

    constexpr qint64 chunkSize = 64 * 1024;
    while (!source.atEnd()) {
        const QByteArray chunk = source.read(chunkSize);
        if (chunk.isEmpty() && source.error() != QFileDevice::NoError) {
            destination.cancelWriting();
            setError(errorMessage,
                     QStringLiteral("Could not read source configuration: %1").arg(source.errorString()));
            return false;
        }

        if (!chunk.isEmpty() && destination.write(chunk) != chunk.size()) {
            const QString error = destination.errorString();
            destination.cancelWriting();
            setError(errorMessage,
                     QStringLiteral("Could not write destination configuration: %1").arg(error));
            return false;
        }
    }

    destination.setPermissions(source.permissions());
    source.close();

    if (!destination.commit()) {
        setError(errorMessage,
                 QStringLiteral("Could not atomically replace destination configuration: %1")
                     .arg(destination.errorString()));
        return false;
    }

    return true;
}

bool validateBackup(const QString &backupPath, QString *errorMessage)
{
    QMap<QString, QString> ignored;
    return readUserValues(backupPath, &ignored, errorMessage);
}

} // namespace

bool ConfigBackupService::compare(const QString &currentConfigPath,
                                  const QString &backupPath,
                                  QVector<ConfigBackupChange> *changes,
                                  QString *errorMessage)
{
    if (!changes) {
        setError(errorMessage, QStringLiteral("No destination was provided for the comparison."));
        return false;
    }

    QMap<QString, QString> currentValues;
    QMap<QString, QString> backupValues;
    if (!readUserValues(currentConfigPath, &currentValues, errorMessage) ||
        !readUserValues(backupPath, &backupValues, errorMessage)) {
        return false;
    }

    changes->clear();

    for (auto it = backupValues.cbegin(); it != backupValues.cend(); ++it) {
        if (!currentValues.contains(it.key())) {
            changes->append({
                it.key(),
                QStringLiteral("<Not found>"),
                it.value(),
                ConfigChangeType::Added
            });
        } else if (currentValues.value(it.key()) != it.value()) {
            changes->append({
                it.key(),
                currentValues.value(it.key()),
                it.value(),
                ConfigChangeType::Modified
            });
        }
    }

    for (auto it = currentValues.cbegin(); it != currentValues.cend(); ++it) {
        if (!backupValues.contains(it.key())) {
            changes->append({
                it.key(),
                it.value(),
                QStringLiteral("<Not present in backup>"),
                ConfigChangeType::Removed
            });
        }
    }

    return true;
}

bool ConfigBackupService::exportTo(const QString &currentConfigPath,
                                   const QString &destinationPath,
                                   QString *errorMessage)
{
    if (pathIdentity(currentConfigPath) == pathIdentity(destinationPath)) {
        setError(errorMessage,
                 QStringLiteral("The backup destination is the active configuration file."));
        return false;
    }

    QMap<QString, QString> ignored;
    if (!readUserValues(currentConfigPath, &ignored, errorMessage)) {
        return false;
    }

    return copyFileAtomically(currentConfigPath, destinationPath, errorMessage);
}

bool ConfigBackupService::mergeInto(QSettings *currentSettings,
                                    const QString &backupPath,
                                    QString *errorMessage)
{
    if (!currentSettings) {
        setError(errorMessage, QStringLiteral("The current configuration is not available."));
        return false;
    }

    QMap<QString, QString> ignored;
    if (!readUserValues(backupPath, &ignored, errorMessage)) {
        return false;
    }

    QSettings backupSettings(backupPath, QSettings::IniFormat);
    backupSettings.sync();
    if (backupSettings.status() != QSettings::NoError) {
        setError(errorMessage, QStringLiteral("Could not read the backup configuration."));
        return false;
    }

    currentSettings->sync();
    if (currentSettings->status() != QSettings::NoError) {
        setError(errorMessage, QStringLiteral("Could not synchronize the current configuration."));
        return false;
    }

    for (const QString &key : backupSettings.allKeys()) {
        if (!isHelpKey(key)) {
            currentSettings->setValue(key, backupSettings.value(key));
        }
    }

    currentSettings->sync();
    if (currentSettings->status() != QSettings::NoError) {
        setError(errorMessage, QStringLiteral("Could not write merged configuration values."));
        return false;
    }

    return true;
}

bool ConfigBackupService::replaceWith(const QString &currentConfigPath,
                                      const QString &backupPath,
                                      QString *errorMessage)
{
    if (!validateBackup(backupPath, errorMessage)) {
        return false;
    }

    return copyFileAtomically(backupPath, currentConfigPath, errorMessage);
}
