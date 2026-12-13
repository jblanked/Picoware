#include "game_flow.hpp"
#include "arena.hpp"
#include "asset_document.hpp"
#include "play_collision.hpp"
#include "project.hpp"
#include "play_geometry.hpp"
#include <QDataStream>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonArray>
#include <QTemporaryDir>
#include <QTextStream>
#include <algorithm>

QString readSceneFile(const QString &path, Library &library, Scene &scene) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return f.errorString();
    if (f.size() > 32 * 1024 * 1024) return "Scene file exceeds 32 MiB.";
    QString error;
    deserialize(f.readAll(), library, scene, error);
    return error;
}

QString createProject(const QString &folder, const PlayWorld &world, const Library &library, QString &manifest) {
    const QFileInfo target(folder);
    if (target.exists()) return "Choose a new folder name for the project.";
    if (!world.rooms.contains(world.entry)) return "Missing opening scene.";
    QTemporaryDir stage(target.dir().filePath(".studio-project-XXXXXX"));
    if (!stage.isValid() || !QDir(stage.path()).mkdir("scenes")) return "Could not create the project folder.";
    auto header = QJsonDocument::fromJson(projectManifest(world.entry)).object();
    header["hud"] = world.hud.json();
    if (!world.flow.isEmpty()) header["flow"]=world.flow;
    const auto json = QJsonDocument(header).toJson();
    if (json.size()>flow::manifestLimit) return "The project manifest is too large.";
    const QString name = target.fileName() + ".picoproject";
    auto store = [&](const QString &path, const QByteArray &data) {
        QFile f(stage.filePath(path));
        if (!QDir().mkpath(QFileInfo(f).absolutePath())) return false;
        return f.open(QIODevice::WriteOnly) && f.write(data) == data.size() && f.flush();
    };
    for (auto it = world.rooms.cbegin(); it != world.rooms.cend(); ++it) {
        for (const auto &object : it->objects)
            if (!library.contains(object.asset)) return it.key() + ": missing asset " + object.asset;
        const QByteArray bytes = serialize(it.value(), library);
        if (bytes.size() > 32 * 1024 * 1024) return it.key() + " exceeds 32 MiB.";
        if (!store(it.key(), bytes)) return "Could not write " + it.key();
    }
    if (!store(name, json) || !target.dir().rename(stage.path(), target.absoluteFilePath()))
        return "Could not write the project. Check the destination and available space.";
    stage.setAutoRemove(false);
    manifest = QDir(folder).absoluteFilePath(name);
    return {};
}

QByteArray projectManifest(const QString &entry) {
    return QJsonDocument(QJsonObject{{"version", 1}, {"openingScene", entry}}).toJson();
}

QString relativeProjectScene(const QString &manifest, const QString &path) {
    const QFileInfo target(path);
    if (!target.isFile() || !path.endsWith(".picoscene", Qt::CaseInsensitive)) return {};
    const QDir root(QFileInfo(manifest).absoluteDir().canonicalPath());
    const QString relative = root.relativeFilePath(target.canonicalFilePath());
    return relative.startsWith("../") || QDir::isAbsolutePath(relative) ? QString() : relative;
}

QString projectOpeningScene(const QString &manifest, QString &sceneFile) {
    QFile f(manifest);
    if (!f.open(QIODevice::ReadOnly)) return f.errorString();
    if (f.size() > flow::manifestLimit) return "The project manifest is too large.";
    const auto json = QJsonDocument::fromJson(f.readAll()).object();
    const QString entry = json["openingScene"].toString();
    const auto dir = QFileInfo(manifest).absoluteDir();
    const QFileInfo opening(dir.filePath(entry));

    if (json["version"] != QJsonValue(1) || !entry.endsWith(".picoscene", Qt::CaseInsensitive) ||
        QDir::isAbsolutePath(entry) || relativeProjectScene(manifest, opening.absoluteFilePath()).isEmpty())
        return QString("%1 refers to an invalid or missing opening scene '%2'. Restore the scene inside the project or choose another opening scene.").arg(QFileInfo(manifest).fileName(), entry);
    sceneFile = opening.absoluteFilePath();
    return {};
}

QString loadPlayWorld(const QString &manifest, const QString &entryPath, const Scene &entry,
                      const QString &editedPath, const Scene &edited, Library &library, PlayWorld &world) {
    world = {};
    world.entry = manifest.isEmpty() ? QStringLiteral("main") : relativeProjectScene(manifest, entryPath);
    world.hud = entry.hud;
    if (!manifest.isEmpty()) {
        QFile f(manifest);
        if (!f.open(QIODevice::ReadOnly)) return f.errorString();
        const auto j = QJsonDocument::fromJson(f.readAll()).object();
        if (world.entry.isEmpty() || j["version"] != 1) return "Invalid project or opening scene.";
        if (j.contains("hud") && !ItemIndicator::read(j["hud"].toObject(), world.hud))
            return "Invalid project HUD.";
    }
    world.rooms.insert(world.entry, entry);
    QStringList pending{world.entry};
    while (!pending.isEmpty()) {
        const auto name = pending.takeLast();
        const auto room = world.rooms.value(name);
        for (int i=0; i<room.objects.size(); ++i) {
            const auto &o = room.objects[i];
            const auto &dest = o.event.destination;
            if (dest.isEmpty()) continue;
            const QString path = QFileInfo(manifest).dir().absoluteFilePath(dest);
            if (manifest.isEmpty() || relativeProjectScene(manifest, path) != dest)
                return QString("%1, object %2 (%3): destination '%4' is missing or outside the project. "
                               "Open Edit event… and choose its Go to scene again.")
                    .arg(name).arg(i+1).arg(library.value(o.asset).name, dest);
            if (world.rooms.contains(dest)) continue;
            Scene next;
            if (QFileInfo(path) == QFileInfo(editedPath)) next = edited;
            else {
                const auto err = readSceneFile(path, library, next);
                if (!err.isEmpty()) return dest + ": " + err;
            }
            if (next.tiles) return dest + ": a 3D door needs a 3D destination.";
            world.rooms.insert(dest,next);
            pending.append(dest);
        }
    }
    return {};
}

QString checkPlayerStarts(const PlayWorld &world, const Library &library, bool includeEntry) {
    for (auto room = world.rooms.cbegin(); room != world.rooms.cend(); ++room) {
        if (room->arena) {
            if (world.rooms.size()!=1 && world.flow.isEmpty()) return "Keep arena matches in a single scene.";
            const auto issue = ArenaRound::validate(*room);
            if (!issue.isEmpty()) return room.key() + ": " + issue;
            if (!library.contains("pulse-pistol") || !library.contains("humanoid")) return "Missing arena models.";
        }
        for (const auto &obj:room->objects) {
            if (!obj.event.destination.isEmpty() && (room->arena || world.rooms.value(obj.event.destination).arena))
                return room.key()+": use a Game Flow level outcome to enter or leave an arena.";
        }
        if (room->tiles || (!includeEntry && room.key() == world.entry)) continue;
        const auto error = playerStartError(room.value(), library);
        if (!error.isEmpty()) return room.key() + ": " + error;
    }
    return {};
}

static void record(QTextStream &out, const char *tag, const QJsonArray &row) {
    out << "#@" << tag << ' ' << QJsonDocument(row).toJson(QJsonDocument::Compact) << '\n';
}

// Shared across rooms for this build only. The library keeps its original face tints and UVs.
using BakedColors = QMap<QString, QVector<quint16>>;

static bool writeRoom(QTextStream &out, const Scene &scene, const Library &library,
                      BakedColors &baked, QString &error) {
    record(out,"start",{scene.spawn.x(),scene.spawn.y(),scene.heading,scene.eyeHeight});
    QMap<QByteArray,int> grids;
    if (!scene.rules.isEmpty()) record(out,"rules",scene.rules);
    if (scene.arena) record(out,"arena",ArenaRound(scene,library).data(library));
    QMap<QString,int> spriteIds;
    QVector<PlayFace> geometry;
    for (int index = 0; index < scene.objects.size(); ++index) {
        const auto &object = scene.objects[index];
        if (object.terrain) {
            // Copies can share native meshes. Only scale and surface data affect
            // the local triangles. The player transforms the camera for each copy.
            const auto &land=*object.terrain;
            const auto key=object.terrainGridKey();
            if (!grids.contains(key)) {
                grids.insert(key,grids.size());
                record(out,"grid",object.terrainGrid());
                const auto data=land.packed();
                const int size=2*land.heights.size();
                for (int k=0;k<size;k+=1024)
                    record(out,"heights",{k,encodePlayMesh(data.mid(k,qMin(1024,size-k)))});
                constexpr int bytes=Terrain::chunkCells*Terrain::chunkCells*4;
                for (int k=size;k<data.size();k+=bytes)
                    record(out,"land",{encodePlayMesh(data.mid(k,bytes))});
            }
            QTransform rotation;
            rotation.rotate(object.angle);
            record(out,"terrain",{object.position.x(),object.position.y(),object.height,
                                   rotation.m11(),rotation.m12(),grids.value(key)});
            continue;
        }
        if (scene.arena && object.asset=="humanoid") {
            record(out,"rival",{}); // Preserve event and collider indices after an edit.
            continue;
        }
        const auto asset = library.constFind(object.asset);
        if (asset != library.cend() && !asset->billboard.isEmpty()) {
            if (asset->blankBillboard) {
                error = QString("Object %1 (%2) is completely transparent. Paint it in Billboard or remove it.")
                            .arg(index+1).arg(asset->name);
                return false;
            }
            if (!spriteIds.contains(object.asset)) {
                const int id = spriteIds.size();
                spriteIds.insert(object.asset,id);
                record(out,"sprite",{id, asset->resolution, asset->directions, asset->poses,
                    asset->fps, asset->loop, asset->viewZeroDegrees});
                const int pixels = asset->resolution * asset->resolution;
                const int stride = pixels + (pixels+7)/8;
                for (int i=0; i<asset->directions*asset->poses; ++i)
                    record(out,"frame",{id, encodePlayMesh(asset->billboard.mid(24+i*stride,stride))});
            }
            record(out,"billboard",{spriteIds[object.asset],object.position.x(),object.position.y(),
                object.height,object.angle,asset->worldHeight*object.scale[0],
                asset->worldHeight*object.scale[1],asset->worldHeight*object.scale[2]});
            if (!object.event.trigger.isEmpty()) record(out,"event",{index,object.event.json()});
            continue;
        }
        if (asset == library.cend() || !asset->picoCalcMesh()) {
            error = QString("Object %1 (%2): %3").arg(index+1)
                .arg(asset == library.cend() ? object.asset : asset->name,
                     asset == library.cend() ? "Asset missing. Restore or replace it in this scene." :
                     asset->roadSurface() ? "PicoGTA roads are unsupported on PicoCalc. Replace with a prop or terrain." :
                     "Replace with a mesh or PWBB billboard for the PicoCalc target.");
            return false;
        }
        const QVector<quint16> *colors = nullptr;
        if (!asset->texture.isEmpty()) {
            auto &cached = baked[object.asset];
            if (cached.isEmpty()) {
                try {
                    author::require(asset->uv.size() == 24 * asset->faces.size(), "Missing or incomplete UV map.");
                    auto draft = author::Document::fromAsset(*asset);
                    author::colorsFromTexture(draft.mesh, draft.texture);
                    cached.reserve(draft.mesh.size());
                    for (const auto &triangle : std::as_const(draft.mesh)) cached.append(triangle.color);
                } catch (const QString &reason) {
                    error = QString("Object %1 (%2): Cannot bake texture. %3").arg(index+1).arg(asset->name, reason);
                    return false;
                }
            }
            colors = &cached;
        }
        // Keep local collision faces and compile world-space faces for the renderer.
        const auto rotation = object.orientation();
        QByteArray packed;
        QDataStream faces(&packed, QIODevice::WriteOnly);
        faces.setByteOrder(QDataStream::LittleEndian);
        faces.setFloatingPointPrecision(QDataStream::SinglePrecision);
        for (int f = 0; f < asset->faces.size(); ++f) {
            const auto &face = asset->faces[f];
            const quint16 color = colors ? colors->at(f) : face.color;
            PlayFace worldFace{{}, color, object.event.remove ? index : -1};
            for (int i = 0; i < 9; i += 3) {
                const auto point = rotation.rotatedVector({float(face.v[i] * object.scale[0]),
                    float(face.v[i+1] * object.scale[1]), float(face.v[i+2] * object.scale[2])});
                worldFace.points[i/3] = point + QVector3D(object.position.x(), object.height, object.position.y());
                faces << point.x() << point.y() << point.z();
            }
            faces << color;
            geometry.append(worldFace);
        }
        record(out,"mesh",{object.position.x(),object.position.y(),object.height,encodePlayMesh(packed)});
        if (!object.event.trigger.isEmpty()) record(out,"event",{index,object.event.json()});
    }
    writePlayGeometry(out, geometry, scene.shadows);
    return true;
}

QByteArray buildPicoCalcApp(const PlayWorld &world, const Library &library, QString &error,
                            QStringList *bakedAssets) {
    if (bakedAssets) bakedAssets->clear();
    const auto entry = world.rooms.constFind(world.entry);
    if (entry == world.rooms.cend()) { error = "Missing opening scene."; return {}; }
    QFile chime(":/scene/game_chime.py");
    if (!chime.open(QIODevice::ReadOnly)) { error = chime.errorString(); return {}; }
    QFile logic(":/scene/gameplay.py");
    if (!logic.open(QIODevice::ReadOnly)) { error=logic.errorString(); return {}; }
    if (entry->tiles) {
        error = entry->tiles->playError();
        if (!error.isEmpty()) { error.prepend(world.entry + ": "); return {}; }
        QFile player(":/scene/tile_app.py");
        if (!player.open(QIODevice::ReadOnly)) { error = player.errorString(); return {}; }
        if (!world.flow.isEmpty())
            return flow::appendPlayer(player.readAll().replace("Center to restart","Center to continue")+"\n"+chime.readAll()+"\n"+logic.readAll(),world,error);
        const auto data = QJsonDocument(entry->tiles->json()).toJson(QJsonDocument::Compact).toBase64();
        return player.readAll() + "\n" + chime.readAll() + "\n" + logic.readAll() + "\nGAME = json.loads(a2b_base64(b'" + data + "'))\n";
    }
    error = checkPlayerStarts(world, library, true);
    if (!error.isEmpty()) return {};
    QFile runtime(":/scene/picocalc_app.py");
    if (!runtime.open(QIODevice::ReadOnly)) { error = runtime.errorString(); return {}; }
    QByteArray app = runtime.readAll() + "\n" + chime.readAll() + "\n" + logic.readAll();
    // Change the prompt before computing byte offsets into the self-contained SD app.
    if (!world.flow.isEmpty()) app.replace("Center to play again","Center to continue");
    const bool hasArena=std::any_of(world.rooms.cbegin(),world.rooms.cend(),[](const Scene &s){return s.arena.has_value();});
    if (hasArena) {
        QFile arena(":/scene/arena.py");
        if (!arena.open(QIODevice::ReadOnly)) { error=arena.errorString(); return {}; }
        app += "\n" + arena.readAll();
    }
    QTextStream out(&app, QIODevice::Append);
    out << "\n";
    BakedColors baked;
    QJsonObject offsets;
    bool sound = hasArena;
    for (auto room = world.rooms.cbegin(); room != world.rooms.cend(); ++room) {
        out.flush();
        offsets[room.key()] = app.size();
        for (const auto &row : room->rules) if (row.toArray().at(3)=="chime") sound=true;
        for (const auto &obj : room->objects)
            if (!obj.event.trigger.isEmpty() && obj.event.sound) sound = true;
        if (!writeRoom(out,room.value(),library,baked,error)) { error.prepend(room.key() + ": "); return {}; }
        out << "#@end\n";
    }
    const QJsonArray settings{world.entry,world.hud.json(),offsets,sound};
    out << "ENTRY, HUD, ROOMS, HAS_CHIME = json.loads(a2b_base64(b'"
        << QJsonDocument(settings).toJson(QJsonDocument::Compact).toBase64() << "'))\n";
    out.flush();
    if (bakedAssets) {
        for (auto it = baked.cbegin(); it != baked.cend(); ++it)
            bakedAssets->append(library.constFind(it.key())->name);
    }
    return flow::appendPlayer(std::move(app),world,error);
}

QByteArray buildPicoCalcApp(const Scene &scene, const Library &library, QString &error) {
    PlayWorld world;
    Library assets = library;
    error = loadPlayWorld({}, {}, scene, {}, scene, assets, world);
    if (!error.isEmpty()) return {};
    return buildPicoCalcApp(world, library, error);
}
