#pragma once
#include <QString>
class QWidget;

// Resolve extensions and module names before confirming the final destination.
// Each filter has a single extension, e.g. "PNG (*.png);;RGB565 (*.rgb565)".
QString chooseSavePath(QWidget *parent, const QString &title, const QString &suggestion,
                       const QString &filters, bool appModule = false);
