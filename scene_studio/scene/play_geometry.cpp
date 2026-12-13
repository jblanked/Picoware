// Compile static faces into back-to-front draw batches. The PicoCalc only needs
// to classify the eye against each partition and render native Sprite3D batches.
#include "play_geometry.hpp"
#include <QDataStream>
#include <QIODevice>
#include <limits>
#include <QJsonArray>
#include <QJsonDocument>
#include <algorithm>
#include <cmath>


namespace {
using Polygon = QVector<QVector3D>;
constexpr float epsilon = .00001f;
const QVector3D sunlight(-.35f, 1, -.5f);

struct Plane {
    QVector3D n;
    float offset;
    float distance(QVector3D v) const { return QVector3D::dotProduct(n, v) - offset; }
};

struct Surface {
    Polygon vertices;
    Plane plane;
    quint16 color;
    int owner = -1, caster = -1;
};

Plane through(QVector3D normal, QVector3D point) {
    normal.normalize();
    return {normal, QVector3D::dotProduct(normal, point)};
}

// Keep the positive half-space. Snap near-plane classification consistently so
// adjacent fragments share boundary vertices and a split never duplicates an area.
Polygon clipped(const Polygon &in, Plane plane) {
    Polygon result;
    if (in.isEmpty()) return result;
    auto a = in.last();
    float da = plane.distance(a);
    for (auto b : in) {
        float db = plane.distance(b);
        if ((da > epsilon && db < -epsilon) || (da < -epsilon && db > epsilon))
            result.append(a + (b-a)*(da/(da-db)));
        if (db >= -epsilon) result.append(b);
        a = b;
        da = db;
    }
    return result;
}

template<class Emit>
void triangles(const Polygon &polygon, QVector3D normal, Emit emitFace) {
    for (qsizetype i = 2; i < polygon.size(); ++i) {
        auto a = polygon[0], b = polygon[i-1], c = polygon[i];
        const float area = QVector3D::dotProduct(QVector3D::crossProduct(b-a, c-a), normal);
        if (std::abs(area) < 1e-10f) continue;
        if (area < 0) std::swap(b,c);
        emitFace(a,b,c);
    }
}

void writePolygon(QDataStream &stream, const Surface &face) {
    triangles(face.vertices, face.plane.n, [&](auto a, auto b, auto c) {
        stream << a.x() << a.y() << a.z() << b.x() << b.y() << b.z() << c.x() << c.y() << c.z() << face.color;
    });
}

quint16 shaded(quint16 color) {
    return (((color >> 11)*2/3) << 11) | ((((color >> 5) & 63)*2/3) << 5) | ((color & 31)*2/3);
}

Polygon shadowOn(const Surface &caster, Plane receiver) {
    const auto &p = caster.vertices;
    if (std::none_of(p.cbegin(), p.cend(), [&](auto v){ return receiver.distance(v) > epsilon; }))
        return {};
    auto projected = clipped(p, receiver);
    const auto ray = sunlight / QVector3D::dotProduct(receiver.n, sunlight);
    for (auto &v : projected) v -= ray*receiver.distance(v);
    return projected;
}

void setupStream(QDataStream &s) {
    s.setByteOrder(QDataStream::LittleEndian);
    s.setFloatingPointPrecision(QDataStream::SinglePrecision);
}

struct Batch { int owner, caster; QByteArray mesh; };

void appendFace(QVector<Batch> &batches, const Surface &face) {
    if (batches.isEmpty() || batches.last().owner != face.owner || batches.last().caster != face.caster)
        batches.append({face.owner, face.caster, {}});
    QDataStream out(&batches.last().mesh, QIODevice::Append);
    setupStream(out);
    writePolygon(out, face);
}

QJsonArray pack(const QVector<Batch> &batches) {
    // Keep each inflate window within 1 KiB on a fragmented PicoCalc heap.
    // A packed face is nine floats and one RGB565 color.
    constexpr int faceBytes = 9 * 4 + 2;
    constexpr int chunkBytes = (1024 / faceBytes) * faceBytes;
    QJsonArray rows;
    for (const auto &batch : batches)
        for (qsizetype offset = 0; offset < batch.mesh.size(); offset += chunkBytes)
            rows.append(QJsonArray{batch.owner, batch.caster,
                                   encodePlayMesh(batch.mesh.mid(offset, chunkBytes))});
    return rows;
}

struct Node {
    Plane plane;
    QVector<Batch> batches;
    int front = -1, back = -1;
};

int side(const Polygon &p, Plane plane) {
    int sides = 0;
    for (auto v : p) {
        const auto d = plane.distance(v);
        if (d > epsilon) sides |= 1;
        if (d < -epsilon) sides |= 2;
    }
    return sides;
}

Plane partition(const QVector<Surface> &faces) {
    // Sample splitters. Prefer fewer fragments, then a balanced traversal.
    int best = std::numeric_limits<int>::max();
    auto chosen = faces.first().plane;
    const auto stride = std::max<qsizetype>(1, faces.size()/12);
    for (qsizetype i = 0; i < faces.size(); i += stride) {
        const auto plane = faces[i].plane;
        int front = 0, back = 0, split = 0;
        for (const auto &f : faces) {
            const int s = side(f.vertices, plane);
            front += s == 1;
            back += s == 2;
            split += s == 3;
        }
        const int score = 4*split + std::abs(front-back);
        if (score < best) { best = score; chosen = plane; }
    }
    return chosen;
}

Surface surface(const PlayFace &f) {
    const auto &[a,b,c] = f.points;
    return {{a,b,c}, through(QVector3D::crossProduct(b-a,c-a), a), f.color, f.owner};
}

void castOnto(const Surface &caster, const Surface &receiver, int index, QVector<ShadowPatch> &result) {
    if (QVector3D::dotProduct(receiver.plane.n, sunlight) <= epsilon) return;
    auto patch = shadowOn(caster, receiver.plane);
    for (int i = 0; i < 3 && patch.size() >= 3; ++i) {
        const auto a = receiver.vertices[i], b = receiver.vertices[(i+1)%3];
        patch = clipped(patch, through(QVector3D::crossProduct(receiver.plane.n, b-a), a));
    }
    triangles(patch, receiver.plane.n, [&](auto a, auto b, auto c) {
        result.append({{{a,b,c}, shaded(receiver.color)}, caster.owner, index});
    });
}
} // namespace

QString encodePlayMesh(const QByteArray &bytes) {
    // Keep Qt's length prefix so the PicoCalc can size its inflate window per batch.
    return QString::fromLatin1(qCompress(bytes, 9).toBase64());
}

QVector<ShadowPatch> meshShadows(const QVector<PlayFace> &faces) {
    QVector<ShadowPatch> result;
    // In the sunlight's projection two triangles can interact only where their
    // 2D bounds overlap. Sweep along X before clipping individual silhouettes.
    struct Caster { Surface face; int index; float left, right, top, bottom; };
    QVector<Caster> casters;
    const Plane floor{{0,1,0},0};
    for (int i = 0; i < faces.size(); ++i) {
        const auto &f = faces[i];
        const auto face = surface(f);
        if (face.plane.n.isNull()) continue;
        triangles(shadowOn(face, floor), floor.n, [&](auto a, auto b, auto c) {
            result.append({{{a,b,c}, shaded(0xBDF7)}, face.owner, -1});
        });
        float left = INFINITY, right = -INFINITY, top = INFINITY, bottom = -INFINITY;
        for (auto v : f.points) {
            const auto p = v - sunlight*v.y();
            left = std::min(left,p.x()); right = std::max(right,p.x());
            top = std::min(top,p.z()); bottom = std::max(bottom,p.z());
        }
        casters.append({face, i, left, right, top, bottom});
    }
    std::sort(casters.begin(), casters.end(), [](const auto &a, const auto &b){ return a.left < b.left; });
    for (int i = 0; i < casters.size(); ++i) {
        const auto &a = casters[i];
        for (int j = i+1; j < casters.size() && casters[j].left <= a.right; ++j) {
            const auto &b = casters[j];
            if (a.bottom < b.top || a.top > b.bottom) continue;
            castOnto(a.face, b.face, b.index, result);
            castOnto(b.face, a.face, a.index, result);
        }
    }
    return result;
}

void writePlayGeometry(QTextStream &out, const QVector<PlayFace> &faces, bool shadows) {
    QVector<Surface> surfaces;
    QVector<Batch> ground;
    for (const auto &face : faces) {
        auto s = surface(face);
        if (!s.plane.n.isNull()) surfaces.append(s);
    }
    if (shadows) {
        for (const auto &patch : meshShadows(faces)) {
            auto s = surface(patch.face);
            s.caster = patch.caster;
            if (patch.receiver < 0) {
                s.plane = {{0,1,0},0};
                appendFace(ground, s);
            } else {
                // Use the receiver plane even on tiny clipped slivers.
                s.owner = faces[patch.receiver].owner;
                s.plane = surface(faces[patch.receiver]).plane;
                surfaces.append(s);
            }
        }
    }

    QVector<Node> nodes;
    QVector<QVector<Surface>> pending;
    if (!surfaces.isEmpty()) pending.append(std::move(surfaces));
    for (qsizetype i = 0; i < pending.size(); ++i) {
        auto batch = std::move(pending[i]);
        Node node{partition(batch), {}};
        QVector<Surface> front, back;
        for (const auto &face : batch) {
            // The generating face is coplanar even at the limits of float precision.
            const int which = face.plane.n == node.plane.n && face.plane.offset == node.plane.offset
                              ? 0 : side(face.vertices, node.plane);
            if (which == 0) appendFace(node.batches, face);
            else if (which == 1) front.append(face);
            else if (which == 2) back.append(face);
            else {
                front.append({clipped(face.vertices, node.plane), face.plane, face.color, face.owner, face.caster});
                back.append({clipped(face.vertices, {-node.plane.n,-node.plane.offset}), face.plane, face.color, face.owner, face.caster});
            }
        }
        if (!front.isEmpty()) { node.front = pending.size(); pending.append(std::move(front)); }
        if (!back.isEmpty()) { node.back = pending.size(); pending.append(std::move(back)); }
        nodes.append(std::move(node));
    }
    auto record = [&](const char *name, const QJsonArray &row) {
        out << "#@" << name << ' ' << QJsonDocument(row).toJson(QJsonDocument::Compact) << '\n';
    };
    record("nodes", {qint64(nodes.size())});
    record("ground", pack(ground));
    for (const auto &n : nodes)
        record("node", {n.plane.n.x(), n.plane.n.y(), n.plane.n.z(), n.plane.offset,
                        n.front, n.back, pack(n.batches)});
}
