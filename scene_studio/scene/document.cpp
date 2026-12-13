#include "gameplay.hpp"
#include "document.hpp"
#include <QFile>
#include <QSet>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QTextStream>
#include <algorithm>

Scene starterScene() {
    Scene s;
    s.objects = {{"house", {0, -2.4}, 0, {1.3,1.3,1.3}},
                 {"house", {2.8, 2.4}, 180},
                 {"tree", {4, -0.5}, 0, {1.2,1.2,1.2}},
                 {"crate", {-1, 1}},
                 {"tree", {7, 3.8}}};
    return s;
}
static QJsonObject pose(QPointF p, double angle) {
    return {{"x", p.x()}, {"z", p.y()}, {"angle", angle}};
}
QByteArray serialize(const Scene &s, const Library &library) {
    if (s.tiles) {
        QJsonObject root{{"version", 8}, {"tiles", s.tiles->json()}};
        if (!s.nodeLayout.isEmpty()) root.insert("nodeLayout",s.nodeLayout);
        return QJsonDocument(root).toJson();
    }
    const bool hasCity = std::any_of(s.objects.cbegin(), s.objects.cend(), [](const Object &obj) { return obj.placement.has_value(); });
    const bool gameplay = s.arena || !s.hud.item.isEmpty() || std::any_of(s.objects.cbegin(), s.objects.cend(),
        [](const Object &obj) { return !obj.event.trigger.isEmpty(); });
    const bool axisScale = s.hasTerrain() || gameplay || hasCity || std::any_of(s.objects.cbegin(), s.objects.cend(), [](const Object &obj) {
        return obj.scale[0] != obj.scale[1] || obj.scale[1] != obj.scale[2];
    });
    QJsonArray objects;
    for (const auto &obj : s.objects) {
        if (obj.placement) {
            const auto &p = *obj.placement;
            objects.append(QJsonObject{{"asset", obj.asset}, {"grid", QJsonObject{
                {"kind", p.kind == pico_studio::GridKind::Road ? "road" : "lot"},
                {"col", p.col}, {"row", p.row}, {"index", p.index}, {"choice", p.choice}}}});
            continue;
        }
        auto json = pose(obj.position, obj.angle);
        json["rotationX"] = obj.rotationX;
        json["rotationZ"] = obj.rotationZ;
        json["asset"] = obj.asset;
        if (obj.terrain) {
            const auto base=library.constFind(obj.asset);
            if (base==library.cend() || base->terrain!=obj.terrain) json["terrain"]=obj.terrain->json();
        }
        if (axisScale)
            json["scale"] = QJsonArray{obj.scale[0], obj.scale[1], obj.scale[2]};
        else
            json["scale"] = obj.scale[0];
        json["y"] = obj.height;
        if (!obj.event.trigger.isEmpty()) json["event"] = obj.event.json();
        objects.append(json);
    }
    QJsonObject imports;
    for (const Object &obj : s.objects) {
        const auto asset = library.constFind(obj.asset);
        if (asset != library.cend() && asset->imported() && !imports.contains(obj.asset))
            imports.insert(obj.asset, asset->pack());
    }
    QJsonObject root{{"version", s.hasTerrain() ? 10 : gameplay ? 7 : hasCity ? 6 : axisScale ? 5 : (imports.isEmpty() ? 3 : 4)},
                     {"spawn", pose(s.spawn, s.heading)},
                     {"objects", objects}};
    if (!s.rules.isEmpty()) root.insert("rules",s.rules);
    if (!s.nodeLayout.isEmpty()) root.insert("nodeLayout",s.nodeLayout);
    if (s.arena) root.insert("arena",s.arena->json());
    if (s.eyeHeight != 1.4) root.insert("eyeHeight", s.eyeHeight);
    root.insert("shadows", s.shadows);
    if (!s.hud.item.isEmpty()) root.insert("hud", s.hud.json());
    if (!imports.isEmpty())
        root.insert("imports", imports);
    return QJsonDocument(root).toJson();
}
static bool number(QJsonValue v, double low, double high) {
    return v.isDouble() && v.toDouble() >= low && v.toDouble() <= high;
}
static bool readPose(QJsonObject j, QPointF &position, double &angle) {
    if (!number(j["x"], -worldRadius, worldRadius) || !number(j["z"], -worldRadius, worldRadius) ||
        !number(j["angle"], -360, 360))
        return false;
    position = {j["x"].toDouble(), j["z"].toDouble()};
    angle = j["angle"].toDouble();
    return true;
}
bool deserialize(const QByteArray &bytes, Library &library, Scene &scene, QString &error) {
    const auto root = QJsonDocument::fromJson(bytes).object();
    Scene result;
    result.nodeLayout = root["nodeLayout"].toArray();
    Terrain legacyLand;
    const bool instances = root["version"] == QJsonValue(10);
    const bool terrain = root["version"] == QJsonValue(9);
    if (terrain != root.contains("terrain") || (terrain && !Terrain::read(root["terrain"].toObject(), legacyLand))) {
        error = "Invalid terrain dimensions, settings or height data.";
        return false;
    }
    if (root["version"] == QJsonValue(8)) {
        result.tiles.emplace();
        if (!TileGame::read(root["tiles"].toObject(), *result.tiles)) {
            error = "Invalid 2D tile map, player start or sprite frames.";
            return false;
        }
        error.clear();
        scene = std::move(result);
        return true;
    }
    const bool legacy = root["version"] == QJsonValue(1);
    const bool imported = root["version"] == QJsonValue(4);
    const bool hasCity = instances || terrain || root["version"] == QJsonValue(6) || root["version"] == QJsonValue(7);
    const bool axisScale = hasCity || root["version"] == QJsonValue(5);
    const bool fullRotation = axisScale || imported || root["version"] == QJsonValue(3);
    if ((!legacy && !fullRotation && root["version"] != QJsonValue(2)) ||
        !readPose(root["spawn"].toObject(), result.spawn, result.heading) ||
        !root["objects"].isArray()) {
        error = "Expected a version 1–7 or 9–10 scene with a valid player start and object list.";
        return false;
    }
    if (root["objects"].toArray().size() > objectLimit) {
        error = QString("This scene exceeds the %1-object limit.").arg(objectLimit);
        return false;
    }
    if (root.contains("shadows") && !root["shadows"].isBool()) {
        error = "Expected a boolean ground shadow setting.";
        return false;
    }
    if (root.contains("eyeHeight") && !number(root["eyeHeight"], .3, 3.0)) {
        error = "Player eye height must be between 0.3 and 3.";
        return false;
    }
    if (root.contains("arena")) {
        const auto j = root["arena"].toObject();
        ArenaRules rules{j["enemyHP"].toInt(),j["shield"].toInt(),j["interval"].toInt()};
        if (rules.enemyHP < 2 || rules.enemyHP > 20 || rules.shield < 1 || rules.shield > 50 ||
            rules.interval < 500 || rules.interval > 10000) {
            error = "Invalid arena rules.";
            return false;
        }
        result.arena = rules;
    }
    if (root.contains("rules")) {
        result.rules=root["rules"].toArray();
        error=validateRules(result.rules,result.arena ? GameKind::Arena : GameKind::Room);
        if (!root["rules"].isArray()) error="Expected gameplay rules.";
        if (!error.isEmpty()) return false;
    }
    result.eyeHeight = root["eyeHeight"].toDouble(1.4);
    result.shadows = root["shadows"].toBool(true);
    if (root.contains("hud") && !ItemIndicator::read(root["hud"].toObject(), result.hud)) {
        error = "Invalid HUD item indicator.";
        return false;
    }
    QSet<QString> eventIds;
    Library embedded;
    QMap<QString, QString> importedKeys;
    if (imported || (axisScale && root.contains("imports"))) {
        const auto records = root["imports"].toObject();
        if (!root["imports"].isObject() || records.size() > objectLimit) {
            error = "Invalid embedded asset library.";
            return false;
        }
        for (auto it = records.begin(); it != records.end(); ++it) {
            Asset asset;
            if (!unpackAsset(it.value().toObject(), asset, error)) {
                error.prepend("Embedded asset " + it.value().toObject().value("name").toString(it.key()) + ": ");
                return false;
            }
            if (!asset.matchesStoredKey(it.key())) {
                error = QString("Embedded asset %1 has a mismatched identity.").arg(asset.name);
                return false;
            }
            const auto key = asset.key();
            importedKeys.insert(it.key(), key);
            embedded.insert(key, asset);
        }
    }
    if (instances || terrain) embedded.insert("terrain",Asset{"Terrain"});
    for (auto item : root["objects"].toArray()) {
        const auto j = item.toObject();
        Object obj;
        const auto stored = j["asset"].toString();
        obj.asset = importedKeys.value(stored, stored);
        if (!library.contains(obj.asset) && !embedded.contains(obj.asset)) {
            error = QString("Object %1 references missing asset '%2'. Restore or replace the asset.")
                .arg(result.objects.size()+1).arg(obj.asset);
            return false;
        }
        const auto &catalog=embedded.contains(obj.asset) ? embedded : library;
        obj.terrain=catalog.constFind(obj.asset)->terrain;
        if (obj.terrain || obj.asset=="terrain" || j.contains("terrain")) {
            if (!instances || result.arena || j.contains("event") || j.contains("grid") ||
                (!obj.terrain && obj.asset!="terrain") || (!obj.terrain && !j.contains("terrain"))) {
                error="Invalid terrain instance.";
                return false;
            }
            if (j.contains("terrain")) {
                Terrain grid;
                if (!Terrain::read(j["terrain"].toObject(),grid)) {
                    error="Invalid terrain dimensions, settings or height data.";
                    return false;
                }
                obj.terrain=std::make_shared<Terrain>(std::move(grid));
            }
        }
        if (j.contains("event")) {
            if (j.contains("grid") || !ObjectEvent::read(j["event"].toObject(), obj.event) || eventIds.contains(obj.event.id)) {
                error = QString("Invalid or duplicate event on object %1.").arg(result.objects.size()+1);
                return false;
            }
            eventIds.insert(obj.event.id);
        }
        if (hasCity && j.contains("grid")) {
            const auto g = j["grid"].toObject();
            const auto kind = g["kind"].toString();
            const pico_studio::CityPlacement placement{
                kind == "road" ? pico_studio::GridKind::Road : pico_studio::GridKind::Lot,
                g["col"].toInt(-99), g["row"].toInt(-99), g["index"].toInt(-1), g["choice"].toInt(-1)};
            const Library &source = embedded.contains(obj.asset) ? embedded : library;
            const auto asset = source.constFind(obj.asset);
            if ((kind != "road" && kind != "lot") || !placement.valid() ||
                asset == source.cend() || asset->mesh.isEmpty() || asset->name != cityAssetName(placement)) {
                error = "Invalid grid address or PicoGTA model.";
                return false;
            }
            applyCityPlacement(obj, placement);
            result.objects.append(obj);
            continue;
        }
        const auto scale = axisScale ? j["scale"].toArray() : QJsonArray{j["scale"], j["scale"], j["scale"]};
        if (!readPose(j, obj.position, obj.angle) ||
            scale.size() != 3 || !std::all_of(scale.begin(), scale.end(), [](QJsonValue v){ return number(v, 0.1, 8); }) ||
            (fullRotation && (!number(j["rotationX"], -360, 360) || !number(j["rotationZ"], -360, 360))) ||
            (!legacy && !number(j["y"], -heightLimit, heightLimit))) {
            error =
                QString("Invalid asset or transform on object %1.").arg(result.objects.size() + 1);
            return false;
        }
        for (int axis = 0; axis < 3; ++axis) obj.scale[axis] = scale[axis].toDouble();
        if (fullRotation) {
            obj.rotationX = j["rotationX"].toDouble();
            obj.rotationZ = j["rotationZ"].toDouble();
        }
        obj.height = legacy ? 0 : j["y"].toDouble();
        if (obj.terrain && (obj.rotationX!=0 || obj.rotationZ!=0 || obj.height<0 || obj.height>terrainBaseLimit)) {
            error="Invalid terrain tilt or base height.";
            return false;
        }
        result.objects.append(obj);
    }
    if (terrain) {
        Object object{"terrain"};
        object.terrain=std::make_shared<Terrain>(std::move(legacyLand));
        result.objects.append(object);
    }
    error = validateCity(result);
    if (!error.isEmpty()) return false;
    library.insert(embedded);
    scene = result;
    return true;
}
QByteArray generateHeader(const Scene &source, const Library &assets, const QString &name) {
    // Append walkable terrain after authored entities so their indices remain stable.
    Scene s = source;
    Library library = assets;
    // Put the first chunk in the object's original slot so indices stay stable.
    for (int i=0;i<source.objects.size();++i) {
        const auto &obj=source.objects[i];
        if (!obj.terrain) continue;
        int part=0;
        for (const auto &chunk : obj.terrain->chunks) {
            auto tile=obj;
            tile.asset=QString("terrain_chunk_%1_%2").arg(i).arg(part);
            Asset model;
            model.name=tile.asset;
            model.faces=chunk;
            library.insert(tile.asset,model);
            if (part++==0) s.objects[i]=tile;
            else s.objects.append(tile);
        }
    }
    QFile shared(":/scene/scene_mesh.hpp");
    if (!shared.open(QIODevice::ReadOnly))
        return {};
    QString ns = name;
    ns.replace(QRegularExpression("[^a-zA-Z0-9_]"), "_");
    QString code;
    QTextStream out(&code);
    out.setRealNumberPrecision(9);
    out << "#pragma once\n" << shared.readAll();
    const bool hasBillboards = std::any_of(s.objects.cbegin(), s.objects.cend(), [&](const Object &obj) {
        return !library.constFind(obj.asset)->billboard.isEmpty();
    });
    const bool shadowLevel = source.hasTerrain() || s.shadows || std::any_of(s.objects.cbegin(), s.objects.cend(), [&](const Object &obj) {
        return library.constFind(obj.asset)->roadSurface();
    });
    if (shadowLevel) {
        QFile helper(":/scene/scene_shadows.hpp");
        if (!helper.open(QIODevice::ReadOnly))
            return {};
        out << helper.readAll();
    }
    if (hasBillboards) {
        QFile helper(":/scene/scene_billboard.hpp");
        if (!helper.open(QIODevice::ReadOnly))
            return {};
        out << helper.readAll();
    }
    const bool hasCity = std::any_of(s.objects.cbegin(), s.objects.cend(),
                                     [](const Object &obj) { return obj.placement.has_value(); });
    if (hasCity) {
        QFile grid(":/scene/city_grid.hpp");
        if (!grid.open(QIODevice::ReadOnly)) return {};
        out << grid.readAll();
    }
    out << "\nnamespace scene_" << ns << " {\n";
    if (source.hasTerrain()) {
        out << "inline float terrainHeight(float x, float z) {\n    float top = 0;\n";
        for (const auto &obj : source.objects) {
            if (!obj.terrain) continue;
            const auto &land=*obj.terrain;
            const auto inv=obj.terrainTransform().inverted();
            out << "    {\n        static constexpr uint16_t grid[] = {";
            for (auto h : land.heights) out << h << ",";
            out << "};\n        constexpr int n = " << land.cells << ";\n"
                << "        float u = ((" << inv.m11() << "*x + " << inv.m21() << "*z + " << inv.dx()
                << ")/" << land.width << " + .5f)*n;\n"
                << "        float v = ((" << inv.m12() << "*x + " << inv.m22() << "*z + " << inv.dy()
                << ")/" << land.depth << " + .5f)*n;\n"
                << "        if (u>=0 && v>=0 && u<=n && v<=n) {\n"
                   "            int i=int(v)*(n+1)+int(u); u-=int(u); v-=int(v);\n"
                << "            float h = " << obj.height << " + " << .01*obj.scale[1]
                << " * (i >= n*(n+1) || i%(n+1)==n ? 0 : u+v<=1 ? grid[i]*(1-u-v)+grid[i+1]*u+grid[i+n+1]*v\n"
                   "                : grid[i+n+2]*(u+v-1)+grid[i+1]*(1-v)+grid[i+n+1]*(1-u));\n"
                   "            if (h>top) top=h;\n        }\n    }\n";
        }
        out << "    return top;\n}\n";
    }
    if (hasCity) {
        out << "struct GridObject { int entityIndex; pico_studio::CityPlacement placement; };\n"
               "static constexpr GridObject gridObjects[] = {\n";
        for (int i = 0; i < s.objects.size(); ++i) {
            if (!s.objects[i].placement) continue;
            const auto &p = *s.objects[i].placement;
            out << "    {" << i << ", {pico_studio::GridKind::"
                << (p.kind == pico_studio::GridKind::Road ? "Road" : "Lot")
                << ", " << p.col << ", " << p.row << ", " << p.index << ", " << p.choice << "}},\n";
        }
        out << "};\n";
    }
    QMap<QString, int> indices;
    for (const Object &obj : s.objects) {
        if (indices.contains(obj.asset))
            continue;
        const int id = indices.size();
        indices.insert(obj.asset, id);
        const Asset &asset = library.constFind(obj.asset).value();
        if (!asset.billboard.isEmpty()) {
            out << "static constexpr uint8_t frames" << id << "[] = {";
            for (int i = 24; i < asset.billboard.size(); ++i) {
                if ((i - 24) % 32 == 0)
                    out << "\n    ";
                out << unsigned(quint8(asset.billboard[i])) << ",";
            }
            out << "\n};\n";
            continue;
        }
        const auto &faces = asset.faces;
        if (faces.size() > 64)
            out << "static_assert(ENGINE_MAX_TRIANGLES_PER_SPRITE >= " << faces.size()
                << ", \"Increase the engine triangle budget for this mesh.\");\n";
        out << "static constexpr pico_studio::v3::Face mesh" << id << "[] = {\n";
        for (const auto &face : faces) {
            out << "    {{";
            for (int i = 0; i < 9; ++i) {
                if (i)
                    out << ", ";
                out << face.v[i];
            }
            out << "}, " << face.color << "},\n";
        }
        out << "};\n";
    }
    // Return ownership to the caller only after all assets were constructed.
    out << "inline Level *create(Game &game) {\n"
           "    auto *level = ENGINE_MEM_NEW " << (shadowLevel ? "pico_studio::ShadowLevel" : "Level")
        << "(\"Scene\", Vector(" << 2*worldRadius << "," << 2*worldRadius << "), &game);\n"
           "    if (!level) return nullptr;\n";
    if (shadowLevel && !s.shadows)
        out << "    level->shadowsEnabled = false;\n";
    for (const Object &obj : s.objects) {
        const Asset &asset = library.constFind(obj.asset).value();
        const QString stretch = QString("Vector(%1, %2, %3)").arg(obj.scale[0], 0, 'g', 9)
            .arg(obj.scale[1], 0, 'g', 9).arg(obj.scale[2], 0, 'g', 9);
        if (!asset.billboard.isEmpty()) {
            out << "    if (!pico_studio::addBillboard(*level, \"Billboard\", {frames" << indices[obj.asset]
                << ", " << asset.resolution << ", " << int(asset.directions) << ", " << int(asset.poses)
                << ", " << asset.worldHeight << ", " << asset.fps << ", " << int(asset.loop) << ", " << asset.viewZeroDegrees << "}, "
                << obj.position.x() << ", " << obj.position.y() << ", " << obj.height << ", "
                << obj.angle << ", 1, {}, " << stretch << ")) { ENGINE_MEM_DELETE level; return nullptr; }\n";
            continue;
        }
        out << "    if (!pico_studio::v3::addMesh(*level, \"" << obj.asset << "\", mesh"
            << indices[obj.asset] << ", " << library.constFind(obj.asset)->faces.size() << ", "
            << obj.position.x() << ", " << obj.position.y() << ", " << obj.angle << ", "
            << "1, " << obj.height << ", " << obj.rotationX << ", " << obj.rotationZ << ", {}, " << stretch
            << ")) { ENGINE_MEM_DELETE level; return nullptr; }\n";
    }
    for (int i = 0; i < s.objects.size(); ++i) {
        const QString key = s.objects[i].asset;
        const auto &asset = library.constFind(key).value();
        if (s.shadows && !asset.billboard.isEmpty())
            out << "    level->markBillboard(level->getEntity(" << i << "), pico_studio::SceneBillboard::sunMask);\n";
        if (asset.roadSurface() || s.objects[i].terrain)
            out << "    level->markRoad(level->getEntity(" << i << "));\n";
        if (asset.mesh.isEmpty())
            continue;
        out << "    level->getEntity(" << i << ")->sprite_3d->setDepthSortEnabled(" << (asset.depthSort() ? "true" : "false") << ");\n";
        if (asset.texture.isEmpty())
            continue;
        out << "    { auto *sprite = level->getEntity(" << i << ")->sprite_3d;\n"
            << "      if (!sprite->fromUVPath(\"scene-assets/" << key << ".uv\") || "
            << "!sprite->fromTexturePath(\"scene-assets/" << key << ".rgb565\", "
            << asset.textureWidth() << ", " << asset.textureHeight() << ")) { ENGINE_MEM_DELETE level; return nullptr; } }\n";
    }
    out << "    pico_studio::v3::setView(*game.getCamera(), " << s.spawn.x() << ", " << s.spawn.y()
        << ", " << s.heading << ", " << s.eyeHeight + source.ground(s.spawn) << ");\n    return level;\n}\n";
    if (hasBillboards) {
        out << "inline void setBillboardTime(Level &level, float seconds) {\n";
        for (int i = 0; i < s.objects.size(); ++i)
            if (!library.constFind(s.objects[i].asset)->billboard.isEmpty())
                out << "    static_cast<pico_studio::SceneBillboard *>(level.getEntity(" << i
                    << "))->setTime(seconds);\n";
        out << "}\n";
    }
    out << "}\n";
    out.flush();
    return code.toUtf8();
}
