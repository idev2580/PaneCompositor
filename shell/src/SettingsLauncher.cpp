// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/shell/SettingsLauncher.hpp"
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QtGlobal>

namespace pane::shell {
QString SettingsLauncher::executable() {
    const QString overridePath = qEnvironmentVariable("PANE_SETTINGS_EXECUTABLE");
    if (!overridePath.isEmpty()) return overridePath;
    const QFileInfo sibling{QDir{QCoreApplication::applicationDirPath()}.filePath(QStringLiteral("pane-settings"))};
    if (sibling.isFile() && sibling.isExecutable()) return sibling.filePath();
    return QStringLiteral("pane-settings");
}

bool SettingsLauncher::open() {
    const QString program = executable();
    // Detached: the settings application outlives a shell restart.
    if (QProcess::startDetached(program, {})) return true;
    qWarning("Could not start the settings application %s.", qPrintable(program));
    return false;
}
} // namespace pane::shell
