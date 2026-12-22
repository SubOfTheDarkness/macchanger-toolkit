#pragma once

#include <QSettings>
#include <QString>
#include <QVector>

struct AliasEntry {
    QString name;
    QString mac;
};

class AliasRepository final {
public:
    explicit AliasRepository(QSettings *settings = nullptr,
                             QString settingsGroup = QStringLiteral("MAC_ALIASES"));

    void setSettings(QSettings *settings);

    QVector<AliasEntry> entries() const;
    QString macForAlias(const QString &name) const;
    QString aliasForMac(const QString &mac) const;

    bool upsert(const QString &oldName,
                const QString &newName,
                const QString &mac,
                QString *errorMessage = nullptr);
    bool replaceAll(const QVector<AliasEntry> &entries,
                    QString *errorMessage = nullptr);

    static QString normalizeName(const QString &name);
    static bool isValidMac(const QString &mac);

private:
    QSettings *m_settings = nullptr; // non-owning
    QString m_settingsGroup;

    bool validateName(const QString &name, QString *errorMessage) const;
    void setError(QString *errorMessage, const QString &message) const;
};
