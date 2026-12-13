#pragma once
#include <QString>
#include <QJsonObject>

struct ObjectEvent {
    QString trigger; // "touch" or "interact"; empty disables the event.
    QString prompt, required, give, message, otherwise, destination;
    QString id;
    bool once = false, remove = false, finish = false, sound = false;
    QJsonObject json() const;
    static bool read(const QJsonObject &json, ObjectEvent &event);
};

struct ItemIndicator {
    QString item, corner = "Top left";
    QJsonObject json() const { return {{"item", item}, {"corner", corner}}; }
    static bool read(const QJsonObject &json, ItemIndicator &indicator);
};
