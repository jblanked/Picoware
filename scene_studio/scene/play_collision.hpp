#pragma once
#include "document.hpp"
#include <QSet>

namespace pico_studio { class ShadowLevel; }

bool addSceneObject(pico_studio::ShadowLevel &level, const Object &object, const Asset &asset);
std::optional<int> playerBlocker(const Scene &room, const Library &library,
                                 const pico_studio::ShadowLevel &level, QPointF position,
                                 const QSet<QString> &completed);
QString playerStartError(const Scene &room, const Library &library, const QSet<QString> &completed = {});
