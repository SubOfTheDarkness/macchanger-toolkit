#pragma once

#include <QMetaType>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVector>

class CommandTask;

struct InterfaceDetails {
    QString interfaceName;
    QString currentMac;
    QString permanentMac;
    QStringList alternativeNames;
    QString rawDetails;
    QString errorString;

    bool success = false;
};

Q_DECLARE_METATYPE(InterfaceDetails)

// Owns Linux interface discovery and parsing. UI classes consume typed results
// instead of depending on iproute2's textual output.
class InterfaceService final : public QObject {
    Q_OBJECT

public:
    explicit InterfaceService(QObject *parent = nullptr);

    void refreshInterfaces();
    void inspect(const QString &interfaceName);

    QString resolveInterfaceName(const QString &configuredName) const;
    InterfaceDetails detailsFor(const QString &interfaceName) const;

signals:
    void interfacesReady(const QStringList &interfaces, const QString &errorString);
    void interfaceInspected(const InterfaceDetails &details);

private:
    QVector<InterfaceDetails> m_inventory;
    CommandTask *m_listTask = nullptr;
    CommandTask *m_inspectTask = nullptr;
};
