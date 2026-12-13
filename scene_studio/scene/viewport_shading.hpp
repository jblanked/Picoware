#pragma once
#include <QString>
#include <functional>
#include <optional>

class QMenu;

enum class ViewportShading { Textured, Solid, Wireframe, TexturedEdges };

// A null mode is the schematic footprint view, offered only for the layout map.
void addShadingChoices(QMenu *menu, const QString &setting, bool footprints,
                       std::function<void(std::optional<ViewportShading>)> apply,
                       const QString &defaultKey = {});
