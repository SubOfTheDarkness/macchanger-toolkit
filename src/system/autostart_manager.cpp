#include "autostart_manager.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QFile>
#include <QSaveFile>
#include <QStandardPaths>
#include <QStringConverter>
#include <QTextStream>

QString AutostartManager::desktopFilePath()
{
    const QString autostartDirectory =
        QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) +
        QStringLiteral("/autostart");
    return autostartDirectory + QLatin1Char('/') +
           QCoreApplication::applicationName().toLower() +
           QStringLiteral(".desktop");
}

QString AutostartManager::currentExecLine()
{
    QString escapedPath = QCoreApplication::applicationFilePath();
    escapedPath.replace(QStringLiteral("\\"), QStringLiteral("\\\\"));
    escapedPath.replace(QStringLiteral("\""), QStringLiteral("\\\""));
    escapedPath.replace(QLatin1Char('%'), QStringLiteral("%%"));

    return QStringLiteral("Exec=\"%1\" --tray").arg(escapedPath);
}

QString AutostartManager::readExecLine(const QString &filePath)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return {};
    }

    QTextStream input(&file);
    while (!input.atEnd()) {
        const QString line = input.readLine().trimmed();
        if (line.startsWith(QStringLiteral("Exec="))) {
            return line;
        }
    }

    return {};
}

bool AutostartManager::isEnabled()
{
    const QString filePath = desktopFilePath();
    return QFile::exists(filePath) && readExecLine(filePath) == currentExecLine();
}

AutostartResult AutostartManager::setEnabled(bool enabled,
                                             bool confirmDifferentEntry)
{
    AutostartResult result;
    const QString filePath = desktopFilePath();
    const QString expectedExec = currentExecLine();

    if (enabled) {
        const QString existingExec = readExecLine(filePath);
        if (!existingExec.isEmpty() &&
            existingExec != expectedExec &&
            !confirmDifferentEntry) {
            result.requiresConfirmation = true;
            result.existingExec = existingExec;
            result.errorMessage =
                QStringLiteral("An autostart entry already points to another application path.");
            return result;
        }

        const QFileInfo fileInfo(filePath);
        if (!QDir().mkpath(fileInfo.absolutePath())) {
            result.errorMessage =
                QStringLiteral("Could not create the XDG autostart directory.");
            return result;
        }

        QSaveFile file(filePath);
        file.setDirectWriteFallback(false);
        if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
            result.errorMessage =
                QStringLiteral("Could not write the autostart desktop entry: %1")
                    .arg(file.errorString());
            return result;
        }

        QTextStream output(&file);
        output.setEncoding(QStringConverter::Utf8);
        output << "[Desktop Entry]\n";
        output << "Type=Application\n";
        output << "Name=MacChanger Toolkit\n";
        output << "Comment=Linux MAC address management and network diagnostics\n";
        output << expectedExec << "\n";
        output << "Icon=macchanger-toolkit\n";
        output << "Terminal=false\n";
        output << "StartupNotify=false\n";
        output << "X-GNOME-Autostart-Phase=Application\n";
        output << "X-KDE-autostart-phase=2\n";
        output.flush();

        if (output.status() != QTextStream::Ok) {
            file.cancelWriting();
            result.errorMessage =
                QStringLiteral("The autostart desktop entry could not be written completely.");
            return result;
        }

        if (!file.commit()) {
            result.errorMessage =
                QStringLiteral("Could not atomically save the autostart desktop entry: %1")
                    .arg(file.errorString());
            return result;
        }

        result.success = true;
        return result;
    }

    if (!QFile::exists(filePath)) {
        result.success = true;
        return result;
    }

    const QString existingExec = readExecLine(filePath);
    if (!existingExec.isEmpty() &&
        existingExec != expectedExec &&
        !confirmDifferentEntry) {
        result.requiresConfirmation = true;
        result.existingExec = existingExec;
        result.errorMessage =
            QStringLiteral("The existing autostart entry points to another application path.");
        return result;
    }

    if (!QFile::remove(filePath)) {
        result.errorMessage =
            QStringLiteral("Could not remove the autostart desktop entry.");
        return result;
    }

    result.success = true;
    return result;
}
