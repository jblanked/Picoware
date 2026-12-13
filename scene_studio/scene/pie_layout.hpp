#pragma once
#include "pie_menu.hpp"
#include <QList>
#include <QSet>
#include <QString>

class QPainter;
class QPalette;
class QRect;
class QRectF;

struct PieDefinition {
    const char *key;
    const char *name;
    QList<PieCommand> defaults;
    QList<PieCommand> available;
};

const PieDefinition &pieDefinition(PieContext context);
QString pieLabel(PieCommand command);
QList<PieCommand> loadPie(PieContext context);
void savePie(PieContext context, const QList<PieCommand> &layout);

QRectF pieLabelRect(QRect bounds, int index, int count);
int pieSector(QPointF point, QRect bounds, int count);
void paintPie(QPainter &painter, QRect bounds, const QPalette &palette, const QList<PieCommand> &layout,
              int selected, bool editing, int existing = -1);
