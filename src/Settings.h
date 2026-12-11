#pragma once

#include <QDir>
#include <QSettings>
#include <QStandardPaths>

// ~/.config/music-idea-tagger/settings.ini
inline QSettings appSettings()
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
    return QSettings(QDir(dir).filePath(QStringLiteral("settings.ini")), QSettings::IniFormat);
}
