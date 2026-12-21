#include "config_store.h"

#include "alias_repository.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSettings>
#include <QStringConverter>
#include <QStandardPaths>
#include <QTextStream>

ConfigStore::ConfigStore(QObject *parent)
    : QObject(parent)
{
    initialize();
}

ConfigStore::~ConfigStore()
{
    delete m_aliasRepository;
}

void ConfigStore::initialize()
{
    m_configFilePath =
        QDir::homePath() +
        QStringLiteral("/.config/macchanger/address_aliases.ini");
    m_logsDirectory =
        QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) +
        QStringLiteral("/logs");

    const QFileInfo configInfo(m_configFilePath);
    if (!configInfo.exists()) {
        QDir().mkpath(configInfo.absolutePath());
        QFile file(m_configFilePath);
        if (file.open(QIODevice::WriteOnly | QIODevice::Text)) {
            QTextStream output(&file);
            output << "; External configuration file. Overrides defaults.\n";
            output << "[MAC_ALIASES]\n";
        }
    }

    m_settings = new QSettings(m_configFilePath, QSettings::IniFormat, this);
    m_aliasRepository =
        new AliasRepository(m_settings, QStringLiteral("MAC_ALIASES"));
    mergeDefaultSettings();
}

void ConfigStore::mergeDefaultSettings()
{
    QSettings defaults(QStringLiteral(":/default_config.ini"), QSettings::IniFormat);

    for (const QString &group : defaults.childGroups()) {
        defaults.beginGroup(group);
        m_settings->beginGroup(group);

        for (const QString &key : defaults.allKeys()) {
            if (!m_settings->contains(key)) {
                m_settings->setValue(key, defaults.value(key));
            }
        }

        m_settings->endGroup();
        defaults.endGroup();
    }

    m_settings->sync();
}

QSettings *ConfigStore::settings() const
{
    return m_settings;
}

AliasRepository *ConfigStore::aliases() const
{
    return m_aliasRepository;
}

QString ConfigStore::configFilePath() const
{
    return m_configFilePath;
}

QString ConfigStore::logsDirectory() const
{
    return m_logsDirectory;
}

bool ConfigStore::reload(QString *errorMessage)
{
    if (!m_settings) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("Configuration storage is not initialized.");
        }
        return false;
    }

    m_settings->sync();
    if (m_settings->status() != QSettings::NoError) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("Could not reload the configuration file.");
        }
        return false;
    }

    mergeDefaultSettings();
    if (m_settings->status() != QSettings::NoError) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("Could not merge default configuration values.");
        }
        return false;
    }

    return true;
}
