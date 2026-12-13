#include "game_flow.hpp"
#include "asset_document.hpp"
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QPainter>
#include <QRegularExpression>

namespace flow {
QString name(const QString &kind) {
    static const QMap<QString,QString> names{{"start","Game Start"},{"splash","Splash Screen"},
        {"menu","Main Menu"},{"level","Level"},{"over","Game Over"},{"credits","Credits"},
        {"fade","Transition"},{"exit","Exit"}};
    return names.value(kind);
}

QStringList outputs(const QJsonObject &node) {
    const auto kind=node["kind"].toString();
    if (kind=="exit") return {};
    if (kind=="level") return {"Completed","Failed"};
    if (kind=="menu" || kind=="over") return node["choices"].toVariant().toStringList();
    return {"Next"};
}

QString destination(const QJsonObject &node, int port) {
    return node["to"].toArray().at(port).toString();
}

QString levelId(const QJsonObject &graph, const QString &path) {
    for (auto it=graph.begin();it!=graph.end();++it)
        if (it.value().toObject()["scene"]==path && it.value().toObject()["kind"]=="level") return it.key();
    return {};
}

QJsonObject defaults(const PlayWorld &world) {
    QJsonObject result;
    result["start"]=QJsonObject{{"kind","start"},{"x",0},{"y",0},{"to",QJsonArray{"n1"}}};
    auto paths=world.rooms.keys();
    paths.removeAll(world.entry);
    paths.prepend(world.entry);
    int i=0;
    for (const auto &path:paths) {
        result["n"+QString::number(i+1)]=QJsonObject{{"kind","level"},{"scene",path},
            {"x",230*(1+i%3)},{"y",175*(i/3)},{"to",QJsonArray{"",""}}};
        ++i;
    }
    return result;
}

QString validate(const QJsonObject &graph) {
    if (graph.size()>128 || graph["start"].toObject()["kind"]!="start")
        return "Use one Game Start and up to 128 nodes.";
    QSet<QString> scenes;
    static const QRegularExpression idPattern("^(start|n[0-9]{1,6})$");
    for (auto it=graph.begin();it!=graph.end();++it) {
        auto n=it.value().toObject();
        auto kind=n["kind"].toString();
        const auto label=name(kind);
        if (!idPattern.match(it.key()).hasMatch() || label.isEmpty() || (kind=="start")!=(it.key()=="start"))
            return "Unknown Game Flow node or invalid ID.";
        if (kind=="level") {
            const auto path=n["scene"].toString();
            if (path.isEmpty()) return "Choose a scene for each Level.";
            if (scenes.contains(path)) return "Use one Level per scene. Reconnect to the existing node for "+path;
            scenes.insert(path);
        }
        const auto ports=outputs(n);
        if ((kind=="menu" || kind=="over") && (ports.isEmpty() || ports.size()>6))
            return label+" needs 1–6 buttons.";
        if (n["to"].toArray().size()!=ports.size()) return label+" has invalid outputs.";
        for (int i=0;i<ports.size();++i) {
            if (ports[i].trimmed().isEmpty() || ports[i].size()>26 || ports[i].contains('\n'))
                return label+" needs a short name for each button.";
            const auto next=destination(n,i);
            if (kind=="level" && next.isEmpty()) continue;
            if (!graph.contains(next) || next=="start")
                return QString("%1 · %2 — connect %3.").arg(label,n["title"].toString(),ports[i]);
        }
        const auto lines=n["title"].toString().split('\n');
        if (lines.size()>(kind=="credits" ? 32 : 1)) return label+" has too many lines.";
        for (auto &line:lines) if (line.size()>32) return label+" allows 32 characters per line.";
        if ((kind=="splash" || kind=="fade" || kind=="credits") &&
            (n["ms"].toInt()<100 || n["ms"].toInt()>60000)) return label+" needs a duration of 100–60000 ms.";
        if (n.contains("art") && picture(n).isNull()) return label+" has an invalid image.";
        QSet<QString> visited;
        auto id=it.key();
        while (true) {
            const auto step=graph[id].toObject();
            const auto type=step["kind"].toString();
            if (type!="start" && type!="fade" && type!="splash" && type!="credits") break;
            if (visited.contains(id)) return "An automatic screen loop never reaches a menu, level or exit.";
            visited.insert(id);
            id=destination(step,0);
        }
    }
    return scenes.isEmpty() ? "Add a Level to the game." : QString();
}

// Walk both kinds of links. Doors retain the scene's existing requirements and inventory.
QString load(const QString &manifest, const QString &editedPath, const Scene &edited,
             Library &library, PlayWorld &world, const QJsonObject *draft) {
    QString opening;
    auto error=projectOpeningScene(manifest,opening);
    if (!error.isEmpty()) return error;
    QFile file(manifest);
    if (!file.open(QIODevice::ReadOnly)) return file.errorString();
    const auto header=QJsonDocument::fromJson(file.readAll()).object();
    const bool configured=draft || header.contains("flow");
    const auto graph=draft ? *draft : header["flow"].toObject();
    auto loadRoom=[&](const QString &path,PlayWorld &rooms) -> QString {
        Scene first;
        if (QFileInfo(path)==QFileInfo(editedPath)) first=edited;
        else {
            auto issue=readSceneFile(path,library,first);
            if (!issue.isEmpty()) return QFileInfo(path).fileName()+": "+issue;
        }
        return loadPlayWorld(manifest,path,first,editedPath,edited,library,rooms);
    };
    if (!configured) return loadRoom(opening,world);
    error=validate(graph);
    if (!error.isEmpty()) return "Game Flow: "+error;
    world={};
    QStringList todo{"start"};
    const auto dir=QFileInfo(manifest).absoluteDir();
    while (!todo.isEmpty()) {
        auto id=todo.takeFirst();
        if (id.isEmpty() || world.flow.contains(id)) continue;
        auto node=graph[id].toObject();
        world.flow[id]=node;
        for (auto to:node["to"].toArray()) todo.append(to.toString());
        if (node["kind"]!="level") continue;
        const auto path=node["scene"].toString();
        if (world.rooms.contains(path)) continue;
        const auto full=dir.filePath(path);
        if (relativeProjectScene(manifest,full)!=path) return "Game Flow: missing or invalid scene "+path;
        PlayWorld rooms;
        error=loadRoom(full,rooms);
        if (!error.isEmpty()) return error;
        if (world.entry.isEmpty()) { world.entry=path; world.hud=rooms.hud; }
        else if (world.rooms.value(world.entry).tiles.has_value()!=rooms.rooms.value(path).tiles.has_value())
            return "Use either tile levels or 3D levels in one game.";
        for (auto r=rooms.rooms.cbegin();r!=rooms.rooms.cend();++r) {
            if (r->tiles && !r->tiles->playError().isEmpty()) return r.key()+": "+r->tiles->playError();
            world.rooms.insert(r.key(),r.value());
            todo.append(levelId(graph,r.key()));
        }
    }
    if (world.entry.isEmpty()) return "Game Flow: connect Game Start to a playable Level.";
    if (world.flow.size()!=graph.size()) {
        for (auto it=graph.begin();it!=graph.end();++it) if (!world.flow.contains(it.key())) {
            auto node=it.value().toObject();
            return "Game Flow: unreachable "+name(node["kind"].toString())+" "+node["scene"].toString()+node["title"].toString();
        }
    }
    return {};
}

// Store fixed-size RGB332 in the manifest, exactly as streamed to Picoware.
QString encodePicture(const QImage &source) {
    if (source.isNull()) return {};
    const auto image=source.scaled(320,320,Qt::KeepAspectRatio,Qt::SmoothTransformation);
    QImage square(320,320,QImage::Format_RGB32);
    square.fill(Qt::black);
    QPainter painter(&square);
    painter.drawImage((320-image.width())/2,(320-image.height())/2,image);
    painter.end();
    QByteArray pixels;
    pixels.reserve(320*320);
    for (int y=0;y<320;++y) for (int x=0;x<320;++x)
        pixels.append(char(author::pack332(square.pixel(x,y))));
    return QString::fromLatin1(pixels.toBase64());
}

QImage picture(const QJsonObject &node) {
    const auto pixels=QByteArray::fromBase64(node["art"].toString().toLatin1(),QByteArray::AbortOnBase64DecodingErrors);
    if (pixels.size()!=320*320) return {};
    QImage image(320,320,QImage::Format_RGB32);
    for (int y=0;y<320;++y) for (int x=0;x<320;++x)
        image.setPixel(x,y,author::unpack332(quint8(pixels[y*320+x])));
    return image;
}

QByteArray appendPlayer(QByteArray app,const PlayWorld &world,QString &error) {
    if (world.flow.isEmpty()) return app;
    QFile runtime(":/scene/flow_app.py");
    if (!runtime.open(QIODevice::ReadOnly)) { error=runtime.errorString(); return {}; }
    app+="\n"+runtime.readAll()+"\n";
    QJsonObject offsets,levels;
    auto store=[&](const QJsonObject &data) {
        const auto offset=app.size();
        app+="#@flow "+QJsonDocument(data).toJson(QJsonDocument::Compact).toBase64()+"\n";
        return offset;
    };
    const bool tiles=world.rooms.value(world.entry).tiles.has_value();
    for (auto it=world.flow.begin();it!=world.flow.end();++it) {
        auto node=it.value().toObject();
        node.remove("x"); node.remove("y");
        if (node.contains("art")) {
            auto data=QByteArray::fromBase64(node.take("art").toString().toLatin1());
            node["image"]=app.size();
            for (int i=0;i<data.size();i+=1280) app+="#@img "+data.mid(i,1280).toBase64()+"\n";
        }
        if (node["kind"]=="level") {
            auto path=node["scene"].toString();
            levels[path]=it.key();
            if (tiles) node["map"]=store(world.rooms.value(path).tiles->json());
        }
        offsets[it.key()]=store(node);
    }
    app+="FLOW, LEVELS, TILES = json.loads(a2b_base64(b'"+
        QJsonDocument(QJsonArray{offsets,levels,tiles}).toJson(QJsonDocument::Compact).toBase64()+"'))\n";
    return app;
}
}
