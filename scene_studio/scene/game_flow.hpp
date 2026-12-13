#pragma once
#include "project.hpp"
#include <QImage>

class QWidget;
class QPainter;
namespace flow {
constexpr int manifestLimit = 4 * 1024 * 1024;
QString name(const QString &kind);
QStringList outputs(const QJsonObject &node);
QString destination(const QJsonObject &node, int port);
QString levelId(const QJsonObject &graph, const QString &path);
QJsonObject defaults(const PlayWorld &world);
QString validate(const QJsonObject &graph);
QString load(const QString &manifest, const QString &editedPath, const Scene &edited,
             Library &library, PlayWorld &world, const QJsonObject *draft = nullptr);
QImage picture(const QJsonObject &node);
QString encodePicture(const QImage &source);
QByteArray appendPlayer(QByteArray app, const PlayWorld &world, QString &error);
void paintScreen(QPainter &p,const QJsonObject &screen,const QImage &art,int choice,double progress);
bool editScreen(QWidget *parent,QJsonObject &screen);
void play(QWidget *parent, PlayWorld &world, const Library &library);
}
