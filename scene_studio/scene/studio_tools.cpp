#include "game_flow.hpp"
#include "studio_tools.hpp"
#include "game_package.hpp"
#include <QCheckBox>
#include <QDateTime>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDirIterator>
#include <QFormLayout>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>
#include <QUuid>
#include <QVBoxLayout>

namespace {
QDir recoveryDir() {
    return QDir(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) + "/recovery");
}
QStringList recentFiles() {
    auto files = QSettings("PicoGameEngine","SceneStudio").value("files/recent").toStringList();
    files.removeIf([](const QString &path) { return !QFileInfo(path).isFile(); });
    return files;
}
QJsonObject readJson(const QString &path, qint64 limit) {
    if (path.isEmpty()) return {};
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly) || f.size()>limit) return {};
    return QJsonDocument::fromJson(f.readAll()).object();
}
}

bool SceneRecovery::snapshot(const QString &file, const QString &project, const QByteArray &scene) {
    if (scene.isEmpty() || scene.size()>32*1024*1024) return false;
    if (!lock) {
        auto dir = recoveryDir();
        if (!dir.mkpath(".")) return false;
        path = dir.filePath(QUuid::createUuid().toString(QUuid::WithoutBraces)+".snapshot");
        auto guard = std::make_unique<QLockFile>(path+".lock");
        guard->setStaleLockTime(0);
        if (!guard->tryLock()) return false;
        lock = std::move(guard);
    }
    const auto header = QJsonDocument(QJsonObject{{"file",file},{"project",project}}).toJson(QJsonDocument::Compact)+'\n';
    QSaveFile out(path);
    return out.open(QIODevice::WriteOnly) && out.write(header)==header.size() &&
           out.write(scene)==scene.size() && out.commit();
}

void SceneRecovery::clear() {
    if (lock) QFile::remove(path);
    lock.reset();
    path.clear();
}

QStringList SceneRecovery::available() {
    QStringList result;
    for (const auto &f : recoveryDir().entryInfoList({"*.snapshot"},QDir::Files|QDir::NoSymLinks,QDir::Time)) {
        QLockFile guard(f.filePath()+".lock");
        guard.setStaleLockTime(0);
        if (guard.tryLock()) result << f.filePath();
    }
    return result;
}

bool SceneRecovery::claim(const QString &record, QString &file, QString &project, Library &library,
                          Scene &scene, QString &error) {
    auto guard = std::make_unique<QLockFile>(record+".lock");
    guard->setStaleLockTime(0);
    QFile f(record);
    if (!guard->tryLock() || !f.open(QIODevice::ReadOnly)) {
        error = "This recovery copy is no longer available.";
        return false;
    }
    const auto header = QJsonDocument::fromJson(f.readLine(65536)).object();
    if (!header.contains("file") || f.size()-f.pos()>32*1024*1024) {
        error = "Invalid recovery copy.";
        return false;
    }
    if (!deserialize(f.readAll(),library,scene,error)) return false;
    file = header["file"].toString();
    project = header["project"].toString();
    if (!QFileInfo(project).isFile() || relativeProjectScene(project,file).isEmpty()) project.clear();
    path = record;
    lock = std::move(guard);
    return true;
}

void rememberDocument(const QString &path) {
    if (path.isEmpty()) return;
    auto files = recentFiles();
    const auto absolute = QFileInfo(path).absoluteFilePath();
    files.removeAll(absolute);
    files.prepend(absolute);
    QSettings("PicoGameEngine","SceneStudio").setValue("files/recent",files.mid(0,10));
}

StartChoice welcomeScreen(QWidget *parent, const QStringList &recoveries) {
    QDialog d(parent);
    d.setWindowTitle("Welcome to Pico Scene Studio");
    auto *layout = new QVBoxLayout(&d);
    layout->setContentsMargins(22,18,22,18);
    layout->setSpacing(12);
    auto *top = new QHBoxLayout;
    auto *logo = new QLabel;
    logo->setPixmap(QPixmap(":/packaging/studio.png").scaledToWidth(60,Qt::SmoothTransformation));
    top->addWidget(logo);
    top->addWidget(new QLabel("<h2>Pico Scene Studio</h2>Design, play and package a Picoware game."),1);
    layout->addLayout(top);
    StartChoice choice;
    auto finish = [&](StartAction action, const QString &path = {}) { choice = {action,path}; d.accept(); };
    auto *actions = new QHBoxLayout;
    auto button = [&](QString label, StartAction action) {
        auto *b = new QPushButton(label);
        actions->addWidget(b);
        QObject::connect(b,&QPushButton::clicked,&d,[&,action]{finish(action);});
        return b;
    };
    button("New Game…",StartAction::NewGame)->setDefault(true);
    button("Open…",StartAction::Open);
    button("First steps",StartAction::Guide);
    layout->addLayout(actions);
    layout->addWidget(new QLabel("Try 2D Collection Game or 3D Exploration Game under New Game."));
    auto addList = [&](QString label,const QStringList &files,bool recover) {
        if (files.isEmpty()) return;
        layout->addWidget(new QLabel("<b>"+label+"</b>"));
        auto *list = new QListWidget;
        list->setAccessibleName(label);
        list->setMaximumHeight(130);
        list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        list->setTextElideMode(Qt::ElideRight);
        for (const auto &path : files) {
            QString title = QFileInfo(path).fileName()+"   ·   "+QDir::toNativeSeparators(QFileInfo(path).absolutePath());
            if (recover) {
                QFile f(path);
                if (!f.open(QIODevice::ReadOnly)) continue;
                title = QJsonDocument::fromJson(f.readLine(65536)).object()["file"].toString();
                if (title.isEmpty()) title = "Untitled";
                title = QFileInfo(path).lastModified().toString("yyyy-MM-dd hh:mm")+"   "+title;
            }
            auto *item = new QListWidgetItem(title,list);
            item->setToolTip(recover ? title : QDir::toNativeSeparators(path));
            item->setData(Qt::UserRole,path);
        }
        layout->addWidget(list);
        auto *go = new QPushButton(recover ? "Recover scene" : "Open selected");
        layout->addWidget(go);
        list->setCurrentRow(0);
        auto run = [&,list,recover] {
            if (auto *item = list->currentItem())
                finish(recover ? StartAction::Recover : StartAction::Recent,item->data(Qt::UserRole).toString());
        };
        QObject::connect(go,&QPushButton::clicked,&d,run);
        QObject::connect(list,&QListWidget::itemActivated,&d,run);
    };
    addList("Unsaved scenes",recoveries,true);
    addList("Recent projects and scenes",recentFiles(),false);
    auto *bottom = new QHBoxLayout;
    QSettings settings("PicoGameEngine","SceneStudio");
    auto *startup = new QCheckBox("Show on startup");
    startup->setChecked(settings.value("files/welcome",true).toBool());
    bottom->addWidget(startup,1);
    auto *close = new QPushButton("Continue to editor");
    bottom->addWidget(close);
    layout->addLayout(bottom);
    QObject::connect(close,&QPushButton::clicked,&d,&QDialog::reject);
    d.setMinimumWidth(505);
    d.exec();
    settings.setValue("files/welcome",startup->isChecked());
    return choice;
}

QStringList projectScenes(const QString &manifest) {
    QStringList result;
    QDirIterator it(QFileInfo(manifest).absolutePath(),{"*.picoscene"},QDir::Files|QDir::NoSymLinks,
                    QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const auto relative = relativeProjectScene(manifest,it.next());
        if (!relative.isEmpty()) result << relative;
    }
    result.sort(Qt::CaseInsensitive);
    return result;
}

SceneChoice browseScenes(QWidget *parent, const QString &manifest, const QString &current) {
    QDialog d(parent);
    d.setWindowTitle("Project Browser");
    auto *layout = new QVBoxLayout(&d);
    const auto root = QFileInfo(manifest).absoluteDir();
    QString opening;
    projectOpeningScene(manifest,opening);
    auto *label = new QLabel(QFileInfo(manifest).fileName());
    label->setToolTip(QDir::toNativeSeparators(root.path()));
    label->setTextFormat(Qt::PlainText);
    label->setWordWrap(true);
    layout->addWidget(label);
    auto *list = new QListWidget;
    layout->addWidget(list);
    for (const auto &relative : projectScenes(manifest)) {
        const auto path = root.filePath(relative);
        auto *item = new QListWidgetItem(relative + (QFileInfo(path)==QFileInfo(opening) ? "   ·   Opening scene" : ""), list);
        item->setData(Qt::UserRole,path);
        if (QFileInfo(path)==QFileInfo(current)) list->setCurrentItem(item);
    }
    if (!list->currentItem()) list->setCurrentRow(0);
    layout->addWidget(new QLabel("Use File → Save as… inside this folder to add a scene."));
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Open|QDialogButtonBox::Cancel);
    auto *set = buttons->addButton("Set as opening scene",QDialogButtonBox::ActionRole);
    layout->addWidget(buttons);
    SceneChoice choice;
    auto select = [&](bool change) {
        if (auto *item = list->currentItem()) {
            choice = {item->data(Qt::UserRole).toString(),change};
            d.accept();
        }
    };
    QObject::connect(set,&QPushButton::clicked,&d,[&]{select(true);});
    QObject::connect(list,&QListWidget::itemActivated,&d,[&]{select(false);});
    QObject::connect(buttons,&QDialogButtonBox::accepted,&d,[&]{select(false);});
    QObject::connect(buttons,&QDialogButtonBox::rejected,&d,&QDialog::reject);
    d.resize(530,330);
    d.exec();
    return choice;
}

QJsonObject projectInfo(const QString &manifest) {
    return readJson(manifest,flow::manifestLimit).value("game").toObject();
}
bool editProjectInfo(QWidget *parent, QJsonObject &info) {
    QDialog d(parent);
    d.setWindowTitle("Project Settings");
    auto *form = new QFormLayout(&d);
    auto field = [&](const QString &label, const QString &key) {
        auto *edit = new QLineEdit(info.value(key).toString());
        edit->setMaxLength(100);
        form->addRow(label,edit);
        return edit;
    };
    auto *name = field("Game title","title");
    auto *author = field("Author","author");
    auto *version = field("Game version","version");
    form->addRow("Target",new QLabel(GamePackage::target));
    form->addRow(new QLabel("These details appear in the game ZIP. The SD filename stays the same."));
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Save|QDialogButtonBox::Cancel);
    QObject::connect(buttons,&QDialogButtonBox::accepted,&d,&QDialog::accept);
    QObject::connect(buttons,&QDialogButtonBox::rejected,&d,&QDialog::reject);
    form->addRow(buttons);
    if (d.exec()!=QDialog::Accepted) return false;
    info["title"]=name->text().trimmed();
    info["version"]=version->text().trimmed();
    info["author"]=author->text().trimmed();
    return true;
}

// The SD player retains mesh colliders and one sampled frame per asset.
// During a draw, distinct visible directions may coexist. Each direction
// shares one frame across copies, and only the current pose is sampled.
static qint64 roomBuffers(const Scene &room, const Library &library) {
    qint64 bytes = 0;
    QSet<QByteArray> grids;
    QHash<QString, int> instances;
    for (const auto &obj : room.objects) {
        if (obj.terrain) {
            const auto key=obj.terrainGridKey();
            if (!grids.contains(key)) {
                grids.insert(key);
                bytes+=obj.terrain->heights.size()*2 + obj.terrain->cells*obj.terrain->cells*2*40;
            }
            continue;
        }
        if (room.arena && obj.asset == "humanoid") continue;
        const auto asset = library.constFind(obj.asset);
        if (asset == library.cend() || (!asset->picoCalcMesh() && asset->billboard.isEmpty()))
            return -1; // Let the builder report the unsupported object.
        if (asset->billboard.isEmpty()) bytes += asset->faces.size() * 38;
        else if (++instances[obj.asset] <= asset->directions)
            bytes += asset->resolution * asset->resolution * 9 / 8;
    }
    return bytes;
}

QString largeRoomWarning(const PlayWorld &world, const Library &library) {
    for (auto room = world.rooms.cbegin(); room != world.rooms.cend(); ++room) {
        const auto bytes = roomBuffers(room.value(), library);
        if (bytes >= 176 * 1024)
            return QString("%1 may need %2 KiB for SD buffers and terrain meshes. The reference "
                "PicoCalc had about 176 KiB free before loading a room. Reduce billboard resolution "
                "or mesh detail, or split the room.")
                .arg(room.key()).arg((bytes + 1023) / 1024);
    }
    return {};
}

QStringList sceneStats(const Scene &scene, const Library &library, double renderMs) {
    if (scene.tiles) return {QString("%1 × %2 tiles, %3 gems").arg(scene.tiles->rows.first().size())
        .arg(scene.tiles->rows.size()).arg(scene.tiles->gemCount())};
    qint64 faces=0, frames=0, chunks=0, heights=0;
    QSet<QString> seen;
    for (const auto &object : scene.objects) {
        auto asset = library.constFind(object.asset);
        if (asset == library.cend()) continue;
        if (object.terrain) {
            chunks+=object.terrain->chunks.size();
            heights+=object.terrain->heights.size()*2;
        } else faces += asset->faces.size();
        if (!seen.contains(object.asset)) frames += asset->billboard.size();
        seen.insert(object.asset);
    }
    QStringList lines{QString("%1 objects · %2 triangles · %3 assets").arg(scene.objects.size()).arg(faces+chunks*128).arg(seen.size()),
        QString("Raw collider and billboard data estimate   %1 KiB").arg((faces*38+frames+1023)/1024)};
    if (chunks)
        lines << QString("Terrain · %1 chunks · %2 triangles · %3 bytes of heights before sharing")
                     .arg(chunks).arg(chunks*128).arg(heights);
    const auto buffers = roomBuffers(scene, library);
    if (buffers >= 0)
        lines << QString("%1   %2 KiB estimated").arg(chunks ? "SD colliders, frames and terrain" : "SD colliders and sampled frames")
                     .arg((buffers + 1023) / 1024);
    if (renderMs>0) lines << QString("Last desktop 3D render   %1 ms").arg(renderMs,0,'f',2);
    return lines;
}
