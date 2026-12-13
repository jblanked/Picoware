#pragma once
#include <QIcon>

class QWidget;
class QAction;
class QMenu;

void loadEditorAppearance();
void showEditorSettings(QWidget *parent, QMenu *renderer, QMenu *viewDisplay, QMenu *mapDisplay,
                        QAction *viewGrid, QAction *mapGrid);
QIcon editorToolIcon(const QPixmap &mask, bool accent = false);
