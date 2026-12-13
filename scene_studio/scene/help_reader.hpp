#pragma once
#include <QString>

class QWidget;

QWidget *createHelpReader(QWidget *parent, const QString &initialArticle = {});
