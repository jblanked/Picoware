#pragma once
#include <QString>
#include <QByteArray>

class QWidget;

struct InstallResult {
    QString device, error;
    bool cancelled = false;
};

InstallResult installOnPicoCalc(QWidget *parent, const QString &name, const QByteArray &app);
