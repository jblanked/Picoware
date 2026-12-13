#pragma once
#include <QJsonObject>
#include <QJsonArray>
#include <QPoint>
#include <QStringList>
#include <array>

struct TileGame {
    QString title = "Gem Trail";
    QStringList rows;
    // Player frames first, then gem frames. Each frame has 8x8 palette indices.
    std::array<QString, 4> frames;
    bool sound = true;
    QJsonArray rules;
    static TileGame starter();
    QJsonObject json() const;
    static bool read(const QJsonObject &object, TileGame &game);
    QPoint start() const;
    int gemCount() const;
    QString playError() const;
};
