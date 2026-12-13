#pragma once
#include "document.hpp"

class QWidget;
class QLabel;
class QPushButton;
namespace author { struct Document; }
namespace Blender {
inline constexpr auto setting = "tools/blender";
inline constexpr auto staticMeshHint = "Edit in Blender… requires a static mesh. Save a project copy before clearing parts and poses.";
QString executable(QString configured);
std::optional<Asset> bake(QWidget *parent, const author::Document &doc, int pose);
std::optional<Asset> edit(Asset draft, QLabel &status, QPushButton &cancel);
}
