#pragma once

#include <QObject>
#include <QString>

class QSettings;
class AliasRepository;

class ConfigStore final : public QObject {
    Q_OBJECT

public:
    explicit ConfigStore(QObject *parent = nullptr);
    ~ConfigStore() override;

    QSettings *settings() const;
    AliasRepository *aliases() const;

    QString configFilePath() const;
    QString logsDirectory() const;

    bool reload(QString *errorMessage = nullptr);

private:
    QString m_configFilePath;
    QString m_logsDirectory;
    QSettings *m_settings = nullptr;
    AliasRepository *m_aliasRepository = nullptr;

    void initialize();
    void mergeDefaultSettings();
};
