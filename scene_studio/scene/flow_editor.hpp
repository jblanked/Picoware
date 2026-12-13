#pragma once
#include <QJsonObject>
#include <QWidget>
#include <QImage>
#include <functional>

class FlowEditor : public QWidget {
  public:
    static FlowEditor *create();
    virtual void reset(const QString &manifest) = 0;
    virtual void refresh() = 0;
    virtual bool pending() const = 0;
    virtual bool apply() = 0;
    std::function<void()> changed, playGame;
    std::function<void(QString)> openLevel;
    std::function<QImage(QString)> assetImage;
    std::function<QString(const QJsonObject &,bool)> check;
    std::function<QMap<QString,QStringList>(const QStringList &)> doors;
};
