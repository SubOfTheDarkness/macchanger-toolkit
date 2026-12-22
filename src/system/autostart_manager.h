#pragma once

#include <QString>

struct AutostartResult {
    bool success = false;
    bool requiresConfirmation = false;
    QString errorMessage;
    QString existingExec;
};

class AutostartManager final {
public:
    static bool isEnabled();

    // When an existing entry points to another binary, the caller must ask
    // the user and retry with confirmDifferentEntry=true.
    static AutostartResult setEnabled(bool enabled,
                                      bool confirmDifferentEntry = false);

private:
    static QString desktopFilePath();
    static QString currentExecLine();
    static QString readExecLine(const QString &filePath);
};
