#include "alias_repository.h"

#include <QRegularExpression>
#include <QStringList>
#include <QSet>
#include <utility>

AliasRepository::AliasRepository(QSettings *settings, QString settingsGroup)
    : m_settings(settings)
    , m_settingsGroup(std::move(settingsGroup))
{
}

void AliasRepository::setSettings(QSettings *settings)
{
    m_settings = settings;
}

QVector<AliasEntry> AliasRepository::entries() const
{
    QVector<AliasEntry> result;
    if (!m_settings) {
        return result;
    }

    m_settings->beginGroup(m_settingsGroup);
    const QStringList keys = m_settings->allKeys();
    result.reserve(keys.size());

    for (const QString &key : keys) {
        if (key.startsWith(QStringLiteral("HELP_"))) {
            continue;
        }

        result.append({
            key,
            m_settings->value(key).toString().trimmed().toUpper()
        });
    }

    m_settings->endGroup();
    return result;
}

QString AliasRepository::macForAlias(const QString &name) const
{
    if (!m_settings || name.isEmpty()) {
        return {};
    }

    m_settings->beginGroup(m_settingsGroup);
    const QString mac = m_settings->value(name).toString().trimmed().toUpper();
    m_settings->endGroup();
    return mac;
}

QString AliasRepository::aliasForMac(const QString &mac) const
{
    const QString normalizedMac = mac.trimmed().toUpper();
    for (const AliasEntry &entry : entries()) {
        if (entry.mac.compare(normalizedMac, Qt::CaseInsensitive) == 0) {
            return entry.name;
        }
    }
    return {};
}

QString AliasRepository::normalizeName(const QString &name)
{
    static const QRegularExpression whitespace(QStringLiteral("\\s+"));
    return name.trimmed().replace(whitespace, QStringLiteral("_"));
}

bool AliasRepository::isValidMac(const QString &mac)
{
    static const QRegularExpression macRegex(
        QStringLiteral("^([0-9A-Fa-f]{2}:){5}[0-9A-Fa-f]{2}$"));
    return macRegex.match(mac.trimmed()).hasMatch();
}

void AliasRepository::setError(QString *errorMessage, const QString &message) const
{
    if (errorMessage) {
        *errorMessage = message;
    }
}

bool AliasRepository::validateName(const QString &name, QString *errorMessage) const
{
    if (name.isEmpty()) {
        setError(errorMessage, QStringLiteral("Alias name cannot be empty."));
        return false;
    }

    if (name.compare(QStringLiteral("[Enter Custom]"), Qt::CaseInsensitive) == 0 ||
        name.startsWith(QStringLiteral("HELP_"), Qt::CaseInsensitive)) {
        setError(errorMessage, QStringLiteral("This alias name is reserved."));
        return false;
    }

    if (name.contains('/') || name.contains('\\') ||
        name.contains('\n') || name.contains('\r') ||
        name.contains('\t')) {
        setError(errorMessage,
                 QStringLiteral("Alias names cannot contain slashes or control whitespace."));
        return false;
    }

    return true;
}

bool AliasRepository::upsert(const QString &oldName,
                             const QString &newName,
                             const QString &mac,
                             QString *errorMessage)
{
    if (!m_settings) {
        setError(errorMessage, QStringLiteral("Alias storage is not initialized."));
        return false;
    }

    const QString normalizedName = normalizeName(newName);
    const QString normalizedOldName = oldName.trimmed();
    const QString normalizedMac = mac.trimmed().toUpper();

    if (!validateName(normalizedName, errorMessage)) {
        return false;
    }
    if (!isValidMac(normalizedMac)) {
        setError(errorMessage, QStringLiteral("The MAC address is not valid."));
        return false;
    }

    for (const AliasEntry &entry : entries()) {
        const bool isOriginal = !normalizedOldName.isEmpty() &&
            entry.name.compare(normalizedOldName, Qt::CaseInsensitive) == 0;
        if (!isOriginal &&
            entry.name.compare(normalizedName, Qt::CaseInsensitive) == 0) {
            setError(errorMessage,
                     QString("An alias named '%1' already exists.").arg(normalizedName));
            return false;
        }
    }

    m_settings->beginGroup(m_settingsGroup);
    if (!normalizedOldName.isEmpty() && normalizedOldName != normalizedName) {
        m_settings->remove(normalizedOldName);
    }
    m_settings->setValue(normalizedName, normalizedMac);
    m_settings->endGroup();
    m_settings->sync();

    if (m_settings->status() != QSettings::NoError) {
        setError(errorMessage, QStringLiteral("Could not write the alias configuration file."));
        return false;
    }

    return true;
}

bool AliasRepository::replaceAll(const QVector<AliasEntry> &newEntries,
                                 QString *errorMessage)
{
    if (!m_settings) {
        setError(errorMessage, QStringLiteral("Alias storage is not initialized."));
        return false;
    }

    QSet<QString> seenNames;
    QVector<AliasEntry> normalizedEntries;
    normalizedEntries.reserve(newEntries.size());

    for (const AliasEntry &entry : newEntries) {
        const QString name = normalizeName(entry.name);
        const QString mac = entry.mac.trimmed().toUpper();

        if (!validateName(name, errorMessage)) {
            return false;
        }
        if (!isValidMac(mac)) {
            setError(errorMessage,
                     QString("Alias '%1' has an invalid MAC address.").arg(name));
            return false;
        }

        const QString foldedName = name.toCaseFolded();
        if (seenNames.contains(foldedName)) {
            setError(errorMessage,
                     QString("Duplicate alias name '%1'.").arg(name));
            return false;
        }

        seenNames.insert(foldedName);
        normalizedEntries.append({name, mac});
    }

    m_settings->beginGroup(m_settingsGroup);
    const QStringList existingKeys = m_settings->allKeys();
    for (const QString &key : existingKeys) {
        if (!key.startsWith(QStringLiteral("HELP_"))) {
            m_settings->remove(key);
        }
    }

    for (const AliasEntry &entry : normalizedEntries) {
        m_settings->setValue(entry.name, entry.mac);
    }
    m_settings->endGroup();
    m_settings->sync();

    if (m_settings->status() != QSettings::NoError) {
        setError(errorMessage, QStringLiteral("Could not write the alias configuration file."));
        return false;
    }

    return true;
}
