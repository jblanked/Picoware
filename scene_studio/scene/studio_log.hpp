#pragma once
#include <QString>

class QMenu;
namespace StudioLog {
void start(const QString &dataDirectory);
QString path();
void addMenuActions(QMenu *menu);
}
