#pragma once
#include "document.hpp"
class QWidget;
class QComboBox;
void itemChoices(QComboBox &box, const Scene &scene, const QString &value);
void sceneChoices(QComboBox &box, const QString &manifest, const QString &current);

bool editObjectEvent(QWidget *parent, ObjectEvent &event, const Scene &scene, const QString &manifest, bool &fromPreset);
bool editIndicator(QWidget *parent, ItemIndicator &hud, const Scene &scene);
