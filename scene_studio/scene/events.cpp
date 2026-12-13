#include "events.hpp"
#include <QStringList>

QJsonObject ObjectEvent::json() const {
    return {{"trigger",trigger},{"prompt",prompt},{"required",required},{"give",give},{"message",message},
            {"otherwise",otherwise},{"destination",destination},{"id",id},{"once",once},{"remove",remove},{"finish",finish},{"sound",sound}};
}

bool ObjectEvent::read(const QJsonObject &j, ObjectEvent &e) {
    for (const char *key : {"trigger","prompt","required","give","message","otherwise","destination","id"})
        if (!j.value(key).isString()) return false;
    e = {j["trigger"].toString(), j["prompt"].toString(), j["required"].toString(), j["give"].toString(),
         j["message"].toString(), j["otherwise"].toString(), j["destination"].toString(), j["id"].toString(),
         j["once"].toBool(), j["remove"].toBool(), j["finish"].toBool(), j["sound"].toBool()};
    return (e.trigger=="touch" || e.trigger=="interact") && !e.id.isEmpty() &&
           (!j.contains("finish") || j["finish"].isBool()) && (!j.contains("sound") || j["sound"].isBool()) &&
           (!e.finish || e.destination.isEmpty()) && j["once"].isBool() && j["remove"].isBool();
}

bool ItemIndicator::read(const QJsonObject &j, ItemIndicator &hud) {
    hud = {j["item"].toString(),j["corner"].toString()};
    return j["item"].isString() && QStringList{"Top left","Top right","Bottom left","Bottom right"}.contains(hud.corner);
}
