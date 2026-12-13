#include "asset_document.hpp"
#include "asset_generator.hpp"
#include "editor_view.hpp"
#include <QCryptographicHash>
#include <QDataStream>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QTemporaryDir>
#include <QtEndian>
#include <QtMath>
#include <zlib.h>

namespace author {
void require(bool ok, const QString &message) {
    if (!ok) throw message;
}
quint16 pack565(QRgb c) {
    return (qRed(c) * 31 + 127) / 255 << 11 | (qGreen(c) * 63 + 127) / 255 << 5 | (qBlue(c) * 31 + 127) / 255;
}
QRgb unpack565(quint16 n) {
    return qRgb((n >> 11) * 255 / 31, (n >> 5 & 63) * 255 / 63, (n & 31) * 255 / 31);
}
quint8 pack332(QRgb c) {
    return (qRed(c) * 7 + 127) / 255 << 5 | (qGreen(c) * 7 + 127) / 255 << 2 | (qBlue(c) * 3 + 127) / 255;
}
QRgb unpack332(quint8 n) {
    return qRgb((n >> 5) * 255 / 7, (n >> 2 & 7) * 255 / 7, (n & 3) * 85);
}
QImage quantize(const QImage &source, bool mask) {
    auto out = source.convertToFormat(QImage::Format_ARGB32);
    for (int y = 0; y < out.height(); ++y)
        for (int x = 0; x < out.width(); ++x) {
            auto c = out.pixel(x, y);
            out.setPixel(x, y,
                         mask ? (unpack332(pack332(c)) & (qAlpha(c) < 128 ? 0xffffff : 0xffffffff))
                              : unpack565(pack565(c)));
        }
    return out;
}
QByteArray textureBytes(const QImage &image) {
    QByteArray bytes(image.width() * image.height() * 2, Qt::Uninitialized);
    for (int i = 0; i < bytes.size() / 2; ++i)
        qToLittleEndian(pack565(image.pixel(i % image.width(), i / image.width())), bytes.data() + 2 * i);
    return bytes;
}
QImage readTexture(const QByteArray &bytes) {
    auto size = Asset::textureSize(bytes.size());
    require(size.isValid(), "Choose a 64×64, 128×64 or 128×128 RGB565 texture.");
    QImage out(size, QImage::Format_ARGB32);
    for (int i = 0; i < bytes.size() / 2; ++i)
        out.setPixel(i % out.width(), i / out.width(),
                     unpack565(qFromLittleEndian<quint16>(bytes.constData() + 2 * i)));
    return out;
}
namespace {
void setup(QDataStream &s) {
    s.setByteOrder(QDataStream::LittleEndian);
    s.setFloatingPointPrecision(QDataStream::SinglePrecision);
}
quint32 crc(const QByteArray &s) {
    return crc32(0, reinterpret_cast<const Bytef *>(s.constData()), s.size());
}
QJsonArray vec(V v) {
    return {v.x(), v.y(), v.z()};
}
double num(QJsonValue v, double lo = -1e12, double hi = 1e12) {
    require(v.isDouble() && v.toDouble() >= lo && v.toDouble() <= hi, "Invalid animation value.");
    return v.toDouble();
}
int integer(QJsonValue v, int lo, int hi) {
    auto n = num(v, lo, hi);
    require(int(n) == n, "Expected an integer.");
    return int(n);
}
bool flag(QJsonValue v) {
    require(v.isBool(), "Invalid animation flag.");
    return v.toBool();
}
V vector3(QJsonArray a, int i = 0) {
    return V(num(a.at(i)), num(a.at(i + 1)), num(a.at(i + 2)));
}
QByteArray encode(const Document &d) {
    const auto &c = d.clip;
    QByteArray owners;
    for (auto &f : d.mesh)
        owners.append(char(f.owner));
    QJsonArray parts, poses;
    for (auto &p : c.parts)
        parts.append(
            QJsonObject{{"name", p.name}, {"parent", p.parent}, {"pivot", vec(p.pivot)}, {"length", p.length}});
    for (auto &pose : c.poses) {
        QJsonArray a;
        for (auto &m : pose) {
            QJsonArray t;
            for (V v : {m.move, m.rotation, m.scale, m.bend})
                for (auto x : vec(v))
                    t.append(x);
            a.append(t);
        }
        poses.append(a);
    }
    // Picoware's editable capture settings support 8 and 16. PWBB itself supports larger frames.
    QJsonObject options{{"resolution", qMin(16, c.side)}, {"directions", c.views}, {"front", c.front},
                        {"elevation", c.elevation},       {"palette", c.palette},  {"outline", c.outline},
                        {"animated", c.animated}};
    QJsonObject data{{"owners", QString::fromLatin1(owners.toHex())},
                     {"parts", parts},
                     {"poses", poses},
                     {"fps", c.fps},
                     {"loop", c.loop},
                     {"export", options}};
    if (!d.generator.isEmpty()) data.insert("studioGenerator", d.generator);
    if (!c.mirror.isEmpty()) data.insert("mirror", c.mirror);
    if (c.side > 16) data.insert("studioResolution", c.side);
    auto bytes = QJsonDocument(data).toJson(QJsonDocument::Compact);
    require(bytes.size() <= 65536, "The animation exceeds Sprite3D’s 64 KiB metadata limit.");
    return bytes;
}
void decode(Document &d, QJsonObject data) {
    auto recipe = data.value("studioGenerator").toObject();
    if (generatorFor(recipe)) d.generator = recipe;
    auto &c = d.clip;
    auto parts = data["parts"].toArray(), poses = data["poses"].toArray();
    require(parts.size() >= 1 && parts.size() <= 16 && poses.size() >= 1 && poses.size() <= 8,
            "Use 1–16 parts and 1–8 poses.");
    c.parts.clear();
    c.poses.clear();
    QSet<QString> names;
    for (auto val : parts) {
        auto p = val.toObject();
        auto name = p["name"].toString();
        require(!name.trimmed().isEmpty() && name.toUtf8().size() <= 32 && !names.contains(name) &&
                    std::none_of(name.begin(), name.end(), [](QChar ch) { return ch.unicode() < 32; }),
                "Part names must be distinct and 1–32 bytes long.");
        names.insert(name);
        require(p["pivot"].toArray().size() == 3, "Invalid part pivot.");
        c.parts.append(
            Part{name, integer(p["parent"], c.parts.isEmpty() ? -1 : 0, c.parts.isEmpty() ? -1 : parts.size() - 1),
                 vector3(p["pivot"].toArray()), num(p["length"], 1e-12)});
    }
    for (int i = 0; i < c.parts.size(); i++) {
        int n = 0;
        for (int j = i; j >= 0; j = c.parts[j].parent)
            require(++n <= c.parts.size(), "Parts cannot form a cycle.");
    }
    auto hex = data["owners"].toString().toLatin1(), owners = QByteArray::fromHex(hex);
    require(hex.toLower() == owners.toHex() && owners.size() == d.mesh.size(), "Invalid part membership.");
    for (int i = 0; i < d.mesh.size(); ++i) {
        d.mesh[i].owner = quint8(owners[i]);
        require(d.mesh[i].owner < c.parts.size(), "Missing part.");
    }
    for (auto val : poses) {
        auto arr = val.toArray();
        require(arr.size() == parts.size(), "Pose does not match parts.");
        QVector<Motion> pose;
        for (auto tr : arr) {
            auto a = tr.toArray();
            require(a.size() == 12, "Invalid part transform.");
            Motion m{vector3(a), vector3(a, 3), vector3(a, 6), vector3(a, 9)};
            for (int i = 0; i < 3; i++)
                require(m.scale[i] > 0 && m.scale[i] <= 1000, "Invalid scale.");
            pose.append(m);
        }
        c.poses.append(pose);
    }
    c.fps = num(data["fps"], 1e-9, 60);
    c.loop = flag(data["loop"]);
    auto opt = data["export"].toObject();
    c.side = integer(opt["resolution"], 8, 16);
    require(c.side == 8 || c.side == 16, "Invalid capture size.");
    if (data.contains("studioResolution")) c.side = integer(data["studioResolution"], 8, 128);
    c.views = integer(opt["directions"], 1, 8);
    require(QList<int>{8, 16, 32, 64, 96, 128}.contains(c.side) && QList<int>{1, 4, 8}.contains(c.views),
            "Invalid billboard format.");
    c.front = integer(opt["front"], 0, 3);
    c.elevation = num(opt["elevation"], -45, 75);
    c.palette = flag(opt["palette"]);
    c.outline = flag(opt["outline"]);
    c.animated = flag(opt["animated"]);
    if (data.contains("mirror")) {
        auto m = data["mirror"].toObject();
        int a = integer(m["source"], 1, parts.size() - 1), b = integer(m["target"], 1, parts.size() - 1);
        require(a != b && integer(m["axis"], 0, 2) != 1, "Invalid mirror settings.");
        integer(m["offset"], 0, 7);
        flag(m["enabled"]);
        c.mirror = m;
    }
}
} // namespace
QByteArray Document::metadata(const QByteArray &geometry) const {
    QByteArray out;
    QDataStream s(&out, QIODevice::WriteOnly);
    setup(s);
    int count = 0;
    for (int i = 0; i < mesh.size(); i++)
        count += mesh[i].mate > i;
    s.writeRawData("S3QE", 4);
    s << quint32(3) << quint32(geometry.size()) << crc(geometry) << quint32(count);
    for (int i = 0; i < mesh.size(); i++)
        if (mesh[i].mate > i) s << quint32(i) << quint32(mesh[i].mate);
    V p = pivot.value_or(V());
    s << quint8(pivot.has_value()) << p.x() << p.y() << p.z();
    auto data = encode(*this);
    s << quint32(data.size());
    s.writeRawData(data.constData(), data.size());
    s << crc(out);
    return out;
}
void Document::readMetadata(QByteArray data, const QByteArray &geometry) {
    const QString bad = "Corrupt or mismatched Sprite3D .editor file.";
    require(data.size() >= 24 && data.startsWith("S3QE") &&
                crc(data.chopped(4)) == qFromLittleEndian<quint32>(data.constData() + data.size() - 4),
            bad);
    QDataStream s(data);
    setup(s);
    s.skipRawData(4);
    quint32 version, size, sum, count;
    s >> version >> size >> sum >> count;
    require(version >= 1 && version <= 3 && size == geometry.size() && sum == crc(geometry) &&
                count <= mesh.size() / 2,
            bad);
    for (quint32 i = 0; i < count; i++) {
        quint32 a, b;
        s >> a >> b;
        require(a < mesh.size() && b < mesh.size() && a != b && mesh[a].mate < 0 && mesh[b].mate < 0, bad);
        mesh[a].mate = b;
        mesh[b].mate = a;
    }
    repairPairs(mesh);
    int pairs = 0;
    for (auto &t : mesh)
        pairs += t.mate >= 0;
    require(pairs == 2 * int(count), bad);
    if (version >= 2) {
        quint8 present;
        float x, y, z;
        s >> present >> x >> y >> z;
        require(present <= 1 && qAbs(x) <= 1e12 && qAbs(y) <= 1e12 && qAbs(z) <= 1e12, bad);
        if (present) pivot = V(x, y, z);
    }
    if (version == 3) {
        quint32 n;
        s >> n;
        require(n <= 65536 && s.device()->bytesAvailable() == n + 4, bad);
        decode(*this, QJsonDocument::fromJson(s.device()->read(n)).object());
    }
    require(s.status() == QDataStream::Ok && s.device()->bytesAvailable() == 4, bad);
}

Document Document::fromAsset(const Asset &asset) {
    Document d;
    if (!asset.billboard.isEmpty()) {
        auto &b = d.sheet;
        b.views = asset.directions;
        b.fps = asset.fps;
        b.loop = asset.loop;
        b.height = asset.worldHeight;
        b.facing = asset.viewZeroDegrees;
        int n = asset.resolution;
        const auto *src = asset.frames().payload;
        for (int i = 0; i < asset.poses * b.views; i++) {
            QImage frame(n, n, QImage::Format_ARGB32);
            for (int k = 0; k < n * n; k++)
                frame.setPixel(k % n, k / n,
                               unpack332(src[k]) & ((src[n * n + k / 8] & (128 >> (k % 8))) ? 0xffffffff : 0xffffff));
            b.frames << frame;
            src += n * n + n * n / 8;
        }
        return d;
    }
    QDataStream uv(asset.uv);
    setup(uv);
    for (int i = 0; i < asset.faces.size(); i++) {
        auto &f = asset.faces[i];
        Triangle t;
        t.color = f.color;
        if (!asset.mesh.isEmpty()) {
            t.wire = asset.mesh[40 * i + 38];
            t.reserved = asset.mesh[40 * i + 39];
        }
        for (int j = 0; j < 3; j++) {
            t.v[j].p = {f.v[j * 3], f.v[j * 3 + 1], f.v[j * 3 + 2]};
            if (!asset.uv.isEmpty()) {
                float u, v;
                uv >> u >> v;
                t.v[j].uv = {u, v};
            }
        }
        d.mesh << t;
    }
    d.mapped = !asset.uv.isEmpty();
    if (!asset.texture.isEmpty()) d.texture = readTexture(asset.texture);
    if (!asset.editor.isEmpty())
        d.readMetadata(asset.editor, asset.mesh);
    else
        inferPairs(d.mesh);
    // External tools can attach textures or change the UV sidecar independently.
    if (!d.generator.isEmpty() && (!d.texture.isNull() || d.clip.active() ||
        d.mapped != d.generator["uv"].toBool())) d.generator = {};
    return d;
}

Asset Document::compile(const QString &name, bool billboard) const {
    Asset a;
    a.name = name.trimmed();
    require(!a.name.isEmpty() && a.name.size() <= 255, "Enter an asset name (1–255 characters).");
    if (billboard) {
        const auto &b = sheet;
        int n = b.side(), pixels = n * n;
        require(n && b.count() > 0 && b.count() <= 8, "Create or bake a billboard first.");
        QDataStream s(&a.billboard, QIODevice::WriteOnly);
        setup(s);
        s.writeRawData("PWBB", 4);
        s << quint8(1) << quint8(b.views) << quint8(b.count()) << quint8(b.loop) << quint16(n) << quint16(n)
          << float(b.fps) << float(b.height) << quint32(b.bytes() - 24);
        for (auto &img : b.frames) {
            require(img.size() == QSize(n, n), "Mismatched billboard frame sizes.");
            QByteArray mask(pixels / 8, 0);
            for (int i = 0; i < pixels; i++) {
                auto c = img.pixel(i % n, i / n);
                s << pack332(c);
                if (qAlpha(c) >= 128) mask[i / 8] |= 128 >> (i % 8);
            }
            s.writeRawData(mask.constData(), mask.size());
        }
        a.viewZeroDegrees = b.facing;
    } else {
        require(!mesh.isEmpty() && mesh.size() <= 2048, "A mesh needs 1–2,048 triangles.");
        QDataStream s(&a.mesh, QIODevice::WriteOnly), u(&a.uv, QIODevice::WriteOnly);
        setup(s);
        setup(u);
        for (auto &f : mesh) {
            for (auto &v : f.v) {
                s << v.p.x() << v.p.y() << v.p.z();
                if (mapped || !texture.isNull()) u << v.uv.x() << v.uv.y();
            }
            s << f.color << f.wire << f.reserved;
        }
        a.texture = textureBytes(texture);
        a.editor = metadata(a.mesh);
    }
    Asset checked;
    QString error;
    if (!unpackAsset(a.pack(), checked, error)) throw error;
    require(!checked.blankBillboard, "The billboard is entirely transparent. Paint at least one visible pixel.");
    return checked;
}

bool Clip::active() const {
    auto &m = poses.first().first();
    return parts.size() > 1 || poses.size() > 1 || !m.move.isNull() || !m.rotation.isNull() || !m.bend.isNull() ||
           m.scale != V(1, 1, 1);
}
Mesh Document::posed(int index) const {
    Mesh result = mesh;
    auto rotate = [](V v, V angles) {
        for (int i = 0; i < 3; i++)
            if (angles[i]) {
                V a;
                a[i] = 1;
                v = QQuaternion::fromAxisAndAngle(a, angles[i]).rotatedVector(v);
            }
        return v;
    };
    for (auto &t : result)
        for (auto &v : t.v) {
            for (int i = t.owner; i >= 0; i = clip.parts[i].parent) {
                const auto &m = clip.poses[index][i];
                const auto &part = clip.parts[i];
                V local = v.p - part.pivot;
                local = rotate(local, m.bend * (qMax(0.f, local.y()) / part.length));
                v.p = rotate(local * m.scale, m.rotation) + part.pivot + m.move;
                if (!qIsFinite(v.p.lengthSquared())) {
                    v.p = {};
                    break;
                }
            }
        }
    return result;
}
static QRgb limited(QRgb c) {
    int best = INT_MAX;
    QRgb result = 0;
    for (int code : {0, 37, 73, 146, 219, 255, 224, 236, 252, 104, 80, 20, 28, 121, 11, 151}) {
        QRgb p = unpack332(code);
        int r = qRed(c) - qRed(p), g = qGreen(c) - qGreen(p), b = qBlue(c) - qBlue(p);
        int distance = 2 * r * r + 3 * g * g + b * b;
        if (distance < best) {
            result = p;
            best = distance;
        }
    }
    return result;
}
void Document::bake(int pose) {
    require(!mesh.isEmpty(), "Create a model before baking.");
    Sheet out;
    out.views = clip.views;
    out.fps = clip.fps;
    out.loop = clip.loop;
    out.facing = clip.front == 3 ? -90 : 90 * clip.front;
    const int n = clip.side;
    QVector<Mesh> samples;
    V lo(1e20, 1e20, 1e20), hi = -lo;
    for (int i = 0; i < (clip.animated ? clip.poses.size() : 1); i++) {
        samples << posed(clip.animated ? i : pose);
        for (auto &t : samples.last())
            for (auto &v : t.v)
                for (int j = 0; j < 3; j++) {
                    require(qAbs(v.p[j]) <= 1e12, "Animation is too large to bake.");
                    lo[j] = qMin(lo[j], v.p[j]);
                    hi[j] = qMax(hi[j], v.p[j]);
                }
    }
    V center = (lo + hi) * .5f;
    QVector<EditorCamera> cameras;
    float width = 0, top = 0;
    float e = qDegreesToRadians(clip.elevation);
    for (int d = 0; d < out.views; d++) {
        float a = qDegreesToRadians(out.facing + 360. * d / out.views);
        V right(sinf(a), 0, -cosf(a)), forward(-cosf(a) * cosf(e), -sinf(e), -sinf(a) * cosf(e));
        V up = V::crossProduct(right, forward);
        cameras.append(EditorCamera{{}, right, up, forward, {4 * n, 4 * n}, 1, true});
        for (int i = 0; i < 8; i++) {
            V delta = V(i & 1 ? hi.x() : lo.x(), i & 2 ? hi.y() : lo.y(), i & 4 ? hi.z() : lo.z()) - center;
            width = qMax(width, 2 * qAbs(V::dotProduct(delta, right)));
            top = qMax(top, V::dotProduct(delta, up));
        }
    }
    float margin = clip.outline ? 1 : .5;
    float span = qMax(width, 2 * top) / (1 - 2 * margin / n);
    require(span > 0, "Model has no extent.");
    out.height = span;
    auto texture16 = texture.convertToFormat(QImage::Format_RGB16);
    EditorView renderer;
    for (const auto &sample : samples)
        for (auto cam : cameras) {
            cam.eye = center - cam.forward * ((hi - lo).length() + 1) + cam.up * (span * (.5 - margin / n) - top);
            cam.span = span;
            renderer.beginLayout(cam, ViewportShading::Textured);
            for (auto &t : sample) {
                float uv[6];
                for (int i = 0; i < 3; i++) {
                    uv[i * 2] = t.v[i].uv.x();
                    uv[i * 2 + 1] = t.v[i].uv.y();
                }
                renderer.assetFace(0, t.v[0].p, t.v[1].p, t.v[2].p, uv, t.color, texture16, false);
            }
            QImage frame(n, n, QImage::Format_ARGB32);
            frame.fill(Qt::transparent);
            bool any = false;
            for (int y = 0; y < n; y++)
                for (int x = 0; x < n; x++) {
                    int r = 0, g = 0, b = 0, count = 0;
                    for (int j = 0; j < 16; j++) {
                        QRgb c = renderer.image().pixel(4 * x + j % 4, 4 * y + j / 4);
                        if (!qAlpha(c)) continue;
                        c = unpack332(pack332(c));
                        count++;
                        r += qRed(c);
                        g += qGreen(c);
                        b += qBlue(c);
                    }
                    if (count >= 8) {
                        auto c = unpack332(pack332(
                            qRgb(qRound(double(r) / count), qRound(double(g) / count), qRound(double(b) / count))));
                        frame.setPixel(x, y, clip.palette ? limited(c) : c);
                        any = true;
                    }
                }
            require(any, "A view is empty. Adjust elevation, resolution or the model.");
            if (clip.outline) {
                QImage base = frame;
                for (int y = 0; y < n; y++)
                    for (int x = 0; x < n; x++)
                        if (!qAlpha(base.pixel(x, y)))
                            for (auto delta : {QPoint(1, 0), QPoint(-1, 0), QPoint(0, 1), QPoint(0, -1)}) {
                                auto p = QPoint(x, y) + delta;
                                if (base.valid(p) && qAlpha(base.pixel(p))) frame.setPixel(x, y, qRgb(0, 0, 0));
                            }
            }
            out.frames << frame;
        }
    sheet = out;
}

// Stage the complete set on the destination filesystem. Restore companions on failure.
QString exportAsset(const Asset &asset, const QString &path, bool source) {
    QFileInfo file(path);
    auto dir = file.dir();
    QString base = file.completeBaseName();
    QMap<QString, QByteArray> files;
    if (!asset.billboard.isEmpty()) {
        files[file.fileName()] = asset.billboard;
        QJsonObject info{{"format", "picoware-rgb332-mask"}, {"width", asset.resolution},
                         {"height", asset.resolution},       {"poses", asset.poses},
                         {"directions", asset.directions},   {"forward_axis", "POS_X"},
                         {"azimuth", -asset.viewZeroDegrees}};
        files[file.fileName() + ".json"] = QJsonDocument(info).toJson();
    } else {
        files[file.fileName()] = asset.mesh;
        if (source) files[file.fileName() + ".editor"] = asset.editor;
        if (!asset.uv.isEmpty()) files[base + ".uv"] = asset.uv;
        if (!asset.texture.isEmpty()) {
            files[base + ".rgb565"] = asset.texture;
            // Picoware's Blender add-on uses the complete filename and verifies all three hashes.
            const auto mesh = file.fileName();
            files[mesh + ".uv"] = asset.uv;
            files[mesh + ".rgb565"] = asset.texture;
            QJsonObject hashes;
            for (const auto &name : {mesh, mesh + ".uv", mesh + ".rgb565"})
                hashes[name] = QString::fromLatin1(QCryptographicHash::hash(files[name], QCryptographicHash::Sha256).toHex());
            QJsonObject info{{"version", 1}, {"format", "RGB565_LE"}, {"uv_origin", "top-left"},
                             {"width", asset.textureWidth()}, {"height", asset.textureHeight()},
                             {"triangles", int(asset.mesh.size() / 40)}, {"sha256", hashes}};
            files[mesh + ".json"] = QJsonDocument(info).toJson();
        }
    }
    QTemporaryDir stage(dir.filePath(".studio-XXXXXX"));
    if (!stage.isValid()) return "Cannot stage files in this folder.";
    for (auto it = files.cbegin(); it != files.cend(); ++it) {
        QFile f(stage.filePath(it.key()));
        if (!f.open(QIODevice::WriteOnly) || f.write(it.value()) != it.value().size() || !f.flush())
            return f.errorString();
    }
    QStringList moved, added;
    auto rollback = [&]() {
        bool ok = true;
        for (auto &name : added)
            ok = QFile::remove(dir.filePath(name)) && ok;
        for (auto &name : moved)
            ok = QFile::rename(stage.filePath(name + ".bak"), dir.filePath(name)) && ok;
        if (!ok) stage.setAutoRemove(false);
        return ok ? QString("Could not replace the asset. Previous files restored.")
                  : QString("Recover original files from %1").arg(stage.path());
    };
    for (auto &name : files.keys()) {
        auto dest = dir.filePath(name);
        if (QFile::exists(dest)) {
            if (!QFileInfo(dest).isFile() || !QFile::rename(dest, stage.filePath(name + ".bak"))) return rollback();
            moved << name;
        }
        if (!QFile::rename(stage.filePath(name), dest)) return rollback();
        added << name;
    }
    return {};
}
} // namespace author
