#include "document.hpp"
#include "asset_document.hpp"
#include "asset_storage.hpp"
#include <QCryptographicHash>
#include <QDataStream>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QSaveFile>
#include <QSettings>
#include <QScopedValueRollback>
#include <QStandardPaths>
#include <QSet>
#include <algorithm>
#include <cmath>

namespace {
constexpr int meshLimit = ENGINE_MAX_TRIANGLES_PER_SPRITE * 40;
constexpr int billboardLimit = 24 + 8 * 8 * 128 * 128 * 9 / 8;
QDir userLibrary() {
    return QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/library");
}

QByteArray readFile(const QString &path, int limit, QString &error) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly) || f.size() <= 0 || f.size() > limit) {
        error = QString("Cannot read %1 or its size is outside the supported range.").arg(path);
        return {};
    }
    const auto bytes = f.read(limit);
    if (bytes.size() != f.size())
        error = QString("Incomplete read of %1.").arg(path);
    return bytes;
}

bool decodeBillboard(Asset &asset, QString &error) {
    QDataStream in(asset.billboard);
    in.setByteOrder(QDataStream::LittleEndian);
    in.setFloatingPointPrecision(QDataStream::SinglePrecision);
    in.skipRawData(4);
    quint8 version = 0, flags = 0;
    quint16 height = 0;
    quint32 length = 0;
    in >> version >> asset.directions >> asset.poses >> flags >> asset.resolution >> height
       >> asset.fps >> asset.worldHeight >> length;
    const unsigned pixels = unsigned(asset.resolution) * asset.resolution;
    if (in.status() != QDataStream::Ok || !asset.billboard.startsWith("PWBB") || version != 1 ||
        (asset.directions != 1 && asset.directions != 4 && asset.directions != 8) ||
        asset.poses < 1 || asset.poses > 8 || flags > 1 || height != asset.resolution ||
        !QList<int>{8,16,32,64,96,128}.contains(height) || !(asset.fps > 0 && asset.fps <= 60) ||
        !(std::isfinite(asset.worldHeight) && asset.worldHeight > 0) ||
        length != asset.directions * asset.poses * (pixels + (pixels + 7) / 8) ||
        asset.billboard.size() != 24 + length) {
        error = "Expected a complete Picoware PWBB v1 billboard.";
        return false;
    }
    // A single transparent frame is legitimate (e.g. a blinking light).
    // Keep old empty sheets editable so existing scenes can be repaired.
    asset.blankBillboard = true;
    const auto *mask = asset.frames().payload + pixels;
    for (int i = 0; i < asset.directions * asset.poses; ++i) {
        if (std::any_of(mask, mask + pixels / 8, [](quint8 byte) { return byte != 0; })) {
            asset.blankBillboard = false;
            break;
        }
        if (i + 1 < asset.directions * asset.poses) mask += pixels + pixels / 8;
    }
    asset.loop = flags != 0;
    return true;
}
bool decode(Asset &asset, QString &error) {
    const auto count = asset.mesh.size() / 40;
    if (asset.name.isEmpty() || asset.name.size() > 255 || !count ||
        asset.mesh.size() % 40 || asset.mesh.size() > meshLimit) {
        error = "Expected a named Sprite3D mesh with 1–2048 complete 40-byte triangles.";
        return false;
    }
    QDataStream mesh(asset.mesh);
    mesh.setByteOrder(QDataStream::LittleEndian);
    mesh.setFloatingPointPrecision(QDataStream::SinglePrecision);
    asset.faces.resize(count);
    for (auto &face : asset.faces) {
        for (auto &coord : face.v) {
            mesh >> coord;
            if (!std::isfinite(coord) || std::abs(coord) > 1e6f) {
                error = "Invalid Sprite3D vertex coordinate.";
                return false;
            }
        }
        mesh >> face.color;
        mesh.skipRawData(2); // PicoGTA loads meshes filled, ignoring the stored outline flag.
    }
    if (asset.uv.isEmpty() && asset.texture.isEmpty())
        return true;
    if (asset.uv.size() != count * 24 ||
        (!asset.texture.isEmpty() && !Asset::textureSize(asset.texture.size()).isValid())) {
        error = "Expected six float32 UV coordinates per triangle and a 64×64, 128×64 or 128×128 RGB565 texture.";
        return false;
    }
    QDataStream uv(asset.uv);
    uv.setByteOrder(QDataStream::LittleEndian);
    uv.setFloatingPointPrecision(QDataStream::SinglePrecision);
    while (!uv.atEnd()) {
        float coord;
        uv >> coord;
        if (!std::isfinite(coord) || std::abs(coord) > 1e6f) {
            error = "Invalid UV coordinate.";
            return false;
        }
    }
    return true;
}

bool saveBytes(const QString &path, const QByteArray &bytes, QString &error) {
    QSaveFile file(path);
    if (file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size() && file.commit())
        return true;
    error = path + ": " + file.errorString();
    return false;
}

// The engine loads materials through its storage callbacks. Expose the two
// immutable buffers only for the duration of a material load.
thread_local const Asset *loadingAsset = nullptr;
const QByteArray *storageBuffer(const char *path) {
    if (!loadingAsset || !path)
        return nullptr;
    if (std::strcmp(path, "material.uv") == 0)
        return &loadingAsset->uv;
    if (std::strcmp(path, "material.rgb565") == 0)
        return &loadingAsset->texture;
    return nullptr;
}
}

size_t assetStorageSize(const char *path) {
    const auto *bytes = storageBuffer(path);
    if (bytes)
        return size_t(bytes->size());
    const QFileInfo file(QString::fromUtf8(path));
    return file.isFile() ? size_t(file.size()) : 0;
}
size_t assetStorageRead(const char *path, void *target, size_t count) {
    const auto *bytes = storageBuffer(path);
    if (!target)
        return 0;
    if (!bytes) {
        QFile file(QString::fromUtf8(path));
        if (!file.open(QIODevice::ReadOnly))
            return 0;
        return size_t(std::max<qint64>(0, file.read(static_cast<char *>(target), count)));
    }
    if (count > size_t(bytes->size()))
        return 0;
    std::memcpy(target, bytes->constData(), count);
    return count;
}
bool applyMaterial(Sprite3D &sprite, const Asset &asset) {
    sprite.setDepthSortEnabled(asset.depthSort());
    if (asset.texture.isEmpty())
        return true;
    QScopedValueRollback<const Asset *> scope(loadingAsset, &asset);
    return sprite.fromUVPath("material.uv") &&
           sprite.fromTexturePath("material.rgb565", asset.textureWidth(), asset.textureHeight());
}

QJsonObject Asset::pack() const {
    if (terrain) return {{"name",name},{"terrain",terrain->json()}};
    if (!billboard.isEmpty()) {
        QJsonObject record{{"name", name}, {"billboard", QString::fromLatin1(billboard.toBase64())}};
        if (viewZeroDegrees != 0)
            record.insert("viewZeroDegrees", viewZeroDegrees);
        return record;
    }
    QJsonObject model{{"name", name}, {"mesh", QString::fromLatin1(mesh.toBase64())},
            {"uv", QString::fromLatin1(uv.toBase64())}, {"texture", QString::fromLatin1(texture.toBase64())}};
    if (!editor.isEmpty()) model.insert("editor", QString::fromLatin1(editor.toBase64()));
    return model;
}
QString Asset::key() const {
    const auto digest = QCryptographicHash::hash(QJsonDocument(pack()).toJson(QJsonDocument::Compact),
                                                 QCryptographicHash::Sha256);
    return "import-" + QString::fromLatin1(digest.toHex());
}
bool Asset::matchesStoredKey(const QString &stored) const {
    if (stored == key()) return true;
    if (billboard.isEmpty() || viewZeroDegrees == 0) return false;
    // Older libraries and embedded records omitted the facing angle from the hash.
    Asset legacy = *this;
    legacy.viewZeroDegrees = 0;
    return legacy.key() == stored;
}

bool unpackAsset(const QJsonObject &record, Asset &asset, QString &error) {
    asset.name = record["name"].toString();
    if (record.contains("terrain")) {
        Terrain grid;
        if (record.size()!=2 || asset.name.trimmed().isEmpty() || asset.name.size()>255 ||
            !Terrain::read(record["terrain"].toObject(),grid)) {
            error="Invalid terrain asset.";
            return false;
        }
        asset.faces=grid.faces();
        asset.terrain=std::make_shared<Terrain>(std::move(grid));
        return true;
    }
    asset.animatedMesh = false;
    auto unpack = [&](const char *name, QByteArray &out, int maxBytes) {
        const auto value = record[name];
        if (!value.isString() || value.toString().size() > 4 * ((maxBytes + 2) / 3))
            return false;
        auto decoded = QByteArray::fromBase64Encoding(value.toString().toLatin1(), QByteArray::AbortOnBase64DecodingErrors);
        if (!decoded)
            return false;
        out = decoded.decoded;
        return true;
    };
    if (record.contains("billboard")) {
        if (asset.name.isEmpty() || asset.name.size() > 255 || !unpack("billboard", asset.billboard, billboardLimit)) {
            error = "Invalid embedded billboard data.";
            return false;
        }
        asset.viewZeroDegrees = record["viewZeroDegrees"].toDouble(0);
        if (!std::isfinite(asset.viewZeroDegrees) || std::abs(asset.viewZeroDegrees) > 360) {
            error = "Invalid billboard facing angle.";
            return false;
        }
        return decodeBillboard(asset, error);
    }
    if (!unpack("mesh", asset.mesh, meshLimit) || !unpack("uv", asset.uv, meshLimit / 40 * 24) ||
        !unpack("texture", asset.texture, 32768)) {
        error = "Invalid embedded mesh or material data.";
        return false;
    }
    if (!decode(asset, error)) return false;
    if (record.contains("editor")) {
        if (!unpack("editor", asset.editor, 74000) || asset.editor.isEmpty()) {
            error = "Invalid Sprite3D editor metadata.";
            return false;
        }
        try { asset.animatedMesh = author::Document::fromAsset(asset).clip.active(); }
        catch (const QString &message) { error = message; return false; }
    }
    return true;
}
const Asset &exitBeaconAsset() {
    static const Asset beacon = [] {
        Asset asset;
        QString error;
        asset.name = "exit-beacon";
        asset.billboard = readFile(":/library/exit-beacon.bin", billboardLimit, error);
        if (!error.isEmpty() || !decodeBillboard(asset, error)) return Asset{};
        return asset;
    }();
    return beacon;
}

bool bundledAsset(const QString &key) {
    // The bundled billboard uses a content hash just like an imported one.
    static const QString beacon = exitBeaconAsset().key();
    return !key.startsWith("import-") || key == beacon;
}

Library readLibrary() {
    Library library;
    library.insert("terrain",Asset{"Terrain"}); // Unsaved procedural instances.
    const QDir bundled(":/library");
    for (const auto &file : bundled.entryInfoList({"*.sprite3d"}, QDir::Files)) {
        QString error;
        Asset asset;
        asset.name = file.completeBaseName();
        // The quest character has 68 faces. Keep the compact catalog for other props.
        asset.mesh = readFile(file.filePath(), asset.name == "humanoid" ? meshLimit : 64 * 40, error);
        if (error.isEmpty() && decode(asset, error)) {
            asset.mesh.clear(); // Bundled geometry travels with the application.
            library.insert(asset.name, asset);
        }
    }
    const Asset &beacon = exitBeaconAsset();
    if (!beacon.billboard.isEmpty())
        library.insert(beacon.key(), beacon);
    for (const auto &file : userLibrary().entryInfoList({"import-*.json"}, QDir::Files)) {
        Asset asset;
        QString error;
        const auto bytes = readFile(file.filePath(), 2 * 1024 * 1024, error);
        if (unpackAsset(QJsonDocument::fromJson(bytes).object(), asset, error) && asset.matchesStoredKey(file.completeBaseName()))
            library.insert(asset.key(), asset);
    }
    return library;
}

bool storeAsset(const Asset &asset, Library &library, QString &error) {
    Asset checked;
    const auto record = asset.pack();
    if (!unpackAsset(record, checked, error)) return false;
    if (checked.blankBillboard) {
        error = "The billboard is entirely transparent. Paint at least one visible pixel.";
        return false;
    }
    const auto catalog = userLibrary();
    if (!catalog.mkpath(".")) { error = "Cannot create the asset library."; return false; }
    const auto key = checked.key();
    if (!saveBytes(catalog.filePath(key + ".json"), QJsonDocument(record).toJson(QJsonDocument::Compact), error))
        return false;
    QSettings("PicoGameEngine", "SceneStudio").remove("library/removed/" + key);
    library.insert(key, checked);
    return true;
}

bool deleteLibraryCopy(const QString &key, const Asset &asset, QString &error) {
    if (bundledAsset(key) || !asset.imported() || asset.key() != key) {
        error = "Only custom library entries can be deleted.";
        return false;
    }
    // Never use the original import path. Older billboards used a hash without
    // the facing angle, which can also be the key of a different valid asset.
    QStringList candidates{key};
    if (!asset.billboard.isEmpty() && asset.viewZeroDegrees != 0) {
        Asset legacy = asset;
        legacy.viewZeroDegrees = 0;
        candidates.prepend(legacy.key());
    }
    const auto catalog = userLibrary();
    QStringList files;
    for (const auto &id : candidates) {
        QFileInfo file(catalog.filePath(id + ".json"));
        if (!file.exists()) continue;
        if (!file.isFile() || file.isSymLink() || QFileInfo(catalog.path()).isSymLink()) {
            error = "The library entry is not a regular file.";
            return false;
        }
        Asset stored;
        const auto bytes = readFile(file.filePath(), 2 * 1024 * 1024, error);
        if (!error.isEmpty() || !unpackAsset(QJsonDocument::fromJson(bytes).object(), stored, error)) return false;
        if (stored.key() != key) {
            if (id != key) continue;
            error = "The library entry changed on disk. Reopen Studio before deleting it.";
            return false;
        }
        files << file.filePath();
    }
    for (const auto &path : files) {
        QFile file(path);
        if (!file.remove()) {
            error = file.errorString();
            return false;
        }
    }
    // Scenes embed their own copies. Keep them available to rendering, saving
    // and Undo without putting them back in the catalog on the next load.
    QSettings settings("PicoGameEngine", "SceneStudio");
    settings.setValue("library/removed/" + key, true);
    settings.remove("library/names/" + key);
    qInfo() << "Deleted library entry" << key;
    return true;
}

bool readBillboard(const QString &path, Asset &asset, QString &error, QStringList *warnings) {
    const QFileInfo file(path);
    asset = {};
    asset.name = file.completeBaseName();
    asset.billboard = readFile(path, billboardLimit, error);
    if (!error.isEmpty() || !decodeBillboard(asset, error)) return false;
    if (asset.blankBillboard) {
        error = "All billboard frames are transparent.";
        return false;
    }
    // PWBB v1 stores the relative ordering of views, but omits the angle of view zero.
    const auto dir = file.dir();
    QString meta = path + ".json";
    if (!QFile::exists(meta) && dir.entryList({"*.bin", "*.billboard"}, QDir::Files).size() == 1)
        meta = dir.filePath("metadata.json");
    QFile metadata(meta);
    if (metadata.exists()) {
        if (metadata.open(QIODevice::ReadOnly) && metadata.size() <= 65536) {
            const auto m = QJsonDocument::fromJson(metadata.readAll()).object();
            const QMap<QString, double> yaw{{"POS_X",0},{"NEG_X",180},{"POS_Y",-90},{"NEG_Y",90}};
            const auto axis = yaw.constFind(m["forward_axis"].toString());
            if (m["format"] == "picoware-rgb332-mask" && axis != yaw.cend() &&
                (!m.contains("azimuth") || m["azimuth"].isDouble()) &&
                m["width"].toInt() == asset.resolution && m["height"].toInt() == asset.resolution &&
                m["directions"].toInt() == asset.directions && m["poses"].toInt() == asset.poses) {
                asset.viewZeroDegrees = std::remainder(axis.value() - m["azimuth"].toDouble(), 360.);
                return true;
            }
        }
        if (warnings) *warnings << file.fileName() + ": invalid or mismatched metadata. Check View zero °.";
    }
    QFile boxes(path + ".colliders");
    if (asset.directions > 1 && boxes.open(QIODevice::ReadOnly) && boxes.read(4) == "PCB1") {
        asset.viewZeroDegrees = 90; // Older Picoware Blender exports defaulted to -Y.
        if (warnings) *warnings << file.fileName() +
            ": assumed Blender’s default −Y front (90°). For a custom angle, use Billboard → View zero °.";
    }
    return true;
}

static bool readTextureBundle(const QString &path, Asset &asset, QString &error) {
    const auto json = readFile(path + ".json", 65536, error);
    if (!error.isEmpty()) return false;
    const auto info = QJsonDocument::fromJson(json).object();
    const QSize size(info["width"].toInt(), info["height"].toInt());
    if (info["version"].toInt() != 1 || info["format"] != "RGB565_LE" ||
        info["uv_origin"] != "top-left" || info["triangles"].toInt() != asset.mesh.size() / 40) {
        error = "Invalid or mismatched Picoware texture metadata.";
        return false;
    }
    if (size != QSize(64, 64) && size != QSize(128, 64) && size != QSize(128, 128)) {
        error = "Unsupported atlas size. Export a 64×64 or 128×128 atlas from Blender.";
        return false;
    }
    asset.uv = readFile(path + ".uv", meshLimit / 40 * 24, error);
    asset.texture = readFile(path + ".rgb565", 32768, error);
    if (!error.isEmpty()) return false;
    const auto hashes = info["sha256"].toObject();
    const auto name = QFileInfo(path).fileName();
    auto matches = [&](const QString &suffix, const QByteArray &bytes) {
        return hashes[name + suffix].toString().toLatin1() ==
               QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex();
    };
    if (size != Asset::textureSize(asset.texture.size()) || !matches({}, asset.mesh) ||
        !matches(".uv", asset.uv) || !matches(".rgb565", asset.texture)) {
        error = "Texture bundle changed or incomplete. Re-export the mesh and companions together.";
        return false;
    }
    return decode(asset, error);
}

QStringList importAssets(const QStringList &paths, Library &library, QStringList &errors, QStringList *warnings) {
    const QDir catalog = userLibrary();
    QStringList loaded;
    if (!catalog.mkpath(".")) {
        errors << "Could not create the user asset library.";
        return loaded;
    }
    auto store = [&](const Asset &asset, QString &error) {
        if (storeAsset(asset, library, error) && !loaded.contains(asset.key()))
            loaded << asset.key();
    };
    QSet<QString> hillDirectories;
    QSet<QString> seen;
    for (QString path : paths) {
        const QFileInfo selected(path);
        if (QStringList{"uv", "rgb565"}.contains(selected.suffix().toLower()) &&
            QStringList{"sprite3d", "bin"}.contains(QFileInfo(selected.completeBaseName()).suffix().toLower()))
            path = selected.dir().filePath(selected.completeBaseName());
        if (seen.contains(path)) continue;
        seen.insert(path);
        const QFileInfo file(path);
        const QDir dir = file.dir();
        const QString base = file.completeBaseName();
        const QString suffix = file.suffix().toLower();
        QFile probe(path);
        const bool binaryMesh = suffix == "bin" && probe.open(QIODevice::ReadOnly) && probe.peek(4) != "PWBB";
        if (suffix == "billboard" || (suffix == "bin" && !binaryMesh)) {
            Asset asset;
            QString error;
            if (readBillboard(path, asset, error, warnings)) store(asset, error);
            if (!error.isEmpty())
                errors << file.fileName() + ": " + error;
            continue;
        }
        if (suffix == "sprite3d" && base.size() == QStringLiteral("road-flat-hill-0").size() &&
            base.startsWith("road-flat-hill-") && base.back() >= '0' && base.back() <= '3')
            hillDirectories.insert(dir.absolutePath());
        QString mesh = base;
        if (suffix != "sprite3d" && !binaryMesh) {
            if (suffix != "rgb565" && suffix != "uv") {
                errors << file.fileName() + ": unsupported asset type.";
                continue;
            }
            while (!dir.exists(mesh + ".sprite3d") && mesh.contains('-'))
                mesh.truncate(mesh.lastIndexOf('-'));
        }
        QString error;
        const auto meshPath = suffix == "sprite3d" || binaryMesh ? path : dir.filePath(mesh + ".sprite3d");
        const auto geometry = readFile(meshPath, meshLimit, error);
        QByteArray metadata;
        if (QFile::exists(meshPath + ".editor"))
            metadata = readFile(meshPath + ".editor", 74000, error);
        if (!error.isEmpty()) {
            errors << error;
            continue;
        }
        const bool bundle = (suffix == "sprite3d" || binaryMesh) && (QFile::exists(meshPath + ".json") ||
                            QFile::exists(meshPath + ".uv") || QFile::exists(meshPath + ".rgb565"));
        if (bundle) {
            Asset asset;
            asset.mesh = geometry;
            asset.editor = metadata;
            asset.name = mesh;
            if (readTextureBundle(meshPath, asset, error)) store(asset, error);
            if (!error.isEmpty()) errors << mesh + ": " + error;
        }
        QStringList textures;
        if (suffix == "rgb565")
            textures << file.fileName();
        else {
            for (const auto &tex : dir.entryInfoList({"*.rgb565"}, QDir::Files)) {
                const auto variant = tex.completeBaseName();
                if (variant.endsWith(".sprite3d", Qt::CaseInsensitive) || variant.endsWith(".bin", Qt::CaseInsensitive))
                    continue;
                if ((!bundle && variant == base) || (base == mesh && variant.startsWith(mesh + "-") &&
                    !dir.exists(variant + ".sprite3d")))
                    textures << tex.fileName();
            }
        }
        if (bundle && textures.isEmpty()) continue;
        if (textures.isEmpty())
            textures << QString();
        for (const QString &texture : textures) {
            error.clear();
            Asset asset;
            asset.mesh = geometry;
            asset.editor = metadata;
            asset.name = texture.isEmpty() ? mesh : QFileInfo(texture).completeBaseName();
            if (!texture.isEmpty() || suffix == "uv" || dir.exists(mesh + ".uv")) {
                const QString uv = dir.exists(asset.name + ".uv") ? asset.name + ".uv" : mesh + ".uv";
                asset.uv = readFile(dir.filePath(uv), meshLimit / 40 * 24, error);
                if (error.isEmpty() && !texture.isEmpty())
                    asset.texture = readFile(dir.filePath(texture), 32768, error);
                else if (error.isEmpty() && warnings)
                    *warnings << asset.name + ": UV map imported without an image. Use Texture → Import image… to assign one.";
            }
            if (error.isEmpty() && decode(asset, error)) {
                store(asset, error);
            }
            if (!error.isEmpty())
                errors << asset.name + ": " + error;
        }
    }
    for (const QString &directory : hillDirectories) {
        const QDir dir(directory);
        Asset hill;
        hill.name = "road-flat-hill";
        QString error;
        for (int i = 0; i < 4; ++i) {
            const QString part = dir.filePath(QString("road-flat-hill-%1.sprite3d").arg(i));
            if (!QFile::exists(part)) { hill.mesh.clear(); break; }
            const auto bytes = readFile(part, meshLimit, error);
            if (!error.isEmpty() || bytes.size() % 40) {
                errors << "Invalid hill section: " + part;
                hill.mesh.clear(); break;
            }
            hill.mesh += bytes; // All four sections are authored relative to the same segment center.
        }
        if (!hill.mesh.isEmpty()) {
            if (decode(hill, error))
                store(hill, error);
            if (!error.isEmpty())
                errors << hill.name + ": " + error;
        }
    }
    return loaded;
}

bool writeMaterials(const QString &directory, const Scene &scene, const Library &library, QString &error) {
    const QDir dir(QDir(directory).filePath("scene-assets"));
    QSet<QString> written;
    for (const Object &object : scene.objects) {
        const auto &asset = library.constFind(object.asset).value();
        if (asset.texture.isEmpty() || written.contains(object.asset))
            continue;
        if (!dir.mkpath(".")) {
            error = "Could not create " + dir.path();
            return false;
        }
        if (!saveBytes(dir.filePath(object.asset + ".uv"), asset.uv, error) ||
            !saveBytes(dir.filePath(object.asset + ".rgb565"), asset.texture, error))
            return false;
        written.insert(object.asset);
    }
    return true;
}
