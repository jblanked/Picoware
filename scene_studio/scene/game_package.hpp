#pragma once
#include <QString>
#include <QJsonObject>
#include <QByteArray>

namespace GamePackage {
inline constexpr char target[] = "PicoCalc (Pico 2 W) · Picoware MicroPython";
inline constexpr char gamesDir[] = "picoware/apps/games/";
QString appName(const QString &projectName);
QString write(const QString &path, const QString &name, const QByteArray &app, bool tiles, bool arena = false,
              const QJsonObject &info = {}, bool flow = false);
QString archiveProject(const QString &path, const QString &manifest, const QStringList &scenes);
}
