#pragma once
#include "project.hpp"
#include <QLockFile>
#include <memory>

class QWidget;

class SceneRecovery {
    QString path;
    std::unique_ptr<QLockFile> lock;
public:
    bool snapshot(const QString &file, const QString &project, const QByteArray &scene);
    void clear();
    static QStringList available();
    bool claim(const QString &record, QString &file, QString &project, Library &library, Scene &scene, QString &error);
};

void rememberDocument(const QString &path);
enum class StartAction { Close, NewGame, Open, Recent, Guide, Recover };
struct StartChoice { StartAction action = StartAction::Close; QString path; };
StartChoice welcomeScreen(QWidget *parent, const QStringList &recoveries);

struct SceneChoice { QString path; bool opening = false; };
QStringList projectScenes(const QString &manifest);
SceneChoice browseScenes(QWidget *parent, const QString &manifest, const QString &current);
QJsonObject projectInfo(const QString &manifest);
bool editProjectInfo(QWidget *parent, QJsonObject &info);
QString largeRoomWarning(const PlayWorld &world, const Library &library);
QStringList sceneStats(const Scene &scene, const Library &library, double renderMs);
