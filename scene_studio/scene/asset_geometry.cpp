#include "asset_document.hpp"
#include <QtMath>
#include <map>
#include <set>
#include <tuple>

namespace author {
namespace {
struct Less {
    bool operator()(V a, V b) const { return std::tuple(a.x(), a.y(), a.z()) < std::tuple(b.x(), b.y(), b.z()); }
};
using Points = std::set<V, Less>;
struct Edge {
    V a, b;
    Edge(V x, V y) : a(x), b(y) {
        if (Less()(b, a)) std::swap(a, b);
    }
    bool operator<(const Edge &o) const { return a == o.a ? Less()(b, o.b) : Less()(a, o.a); }
};
Edge edge(const Mesh &m, int k) {
    auto &t = m[k / 3];
    return {t.v[k % 3].p, t.v[(k + 1) % 3].p};
}
using Links = std::map<Edge, QList<int>>;
Links adjacency(const Mesh &m, const QSet<int> &faces) {
    Links links;
    for (int i : faces)
        for (int j = 0; j < 3; j++)
            links[edge(m, 3 * i + j)] << 3 * i + j;
    return links;
}
void append(Mesh &m, Corner a, Corner b, Corner c, quint16 color) {
    require(m.size() < 2048, "Operation exceeds the 2,048 triangle limit.");
    m.append(Triangle{{a, b, c}, color});
}
void quad(Mesh &m, Corner a, Corner b, Corner c, Corner d, quint16 color) {
    int i = m.size();
    append(m, a, b, c, color);
    append(m, a, c, d, color);
    m[i].mate = i + 1;
    m[i + 1].mate = i;
}
void copyFaces(Mesh &out, const Mesh &m, const QSet<int> &take) {
    QMap<int, int> map;
    for (int i = 0; i < m.size(); i++)
        if (take.contains(i)) {
            map[i] = out.size();
            out << m[i];
        }
    for (int idx : map)
        out[idx].mate = map.value(out[idx].mate, -1);
}
QSet<int> every(const Mesh &m) {
    QSet<int> s;
    for (int i = 0; i < m.size(); i++)
        s.insert(i);
    return s;
}
bool share(const Triangle &a, const Triangle &b) {
    if (a.normal().isNull() || b.normal().isNull()) return false;
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++)
            if (a.v[i].p == b.v[(j + 1) % 3].p && a.v[(i + 1) % 3].p == b.v[j].p &&
                a.v[(i + 2) % 3].p != b.v[(j + 2) % 3].p)
                return true;
    return false;
}
} // namespace
void inferPairs(Mesh &m) {
    // Prefer rectangular pairs. Never infer over an explicit (even empty) S3QE list.
    std::vector<std::tuple<float, int, int>> candidates;
    for (const auto &[e, uses] : adjacency(m, every(m))) {
        if (uses.size() != 2) continue;
        int i = uses[0] / 3, j = uses[1] / 3;
        const auto &a = m[i], &b = m[j];
        if (i == j || a.color != b.color || a.wire != b.wire || !share(a, b) ||
            V::dotProduct(a.normal(), b.normal()) < .99999f)
            continue;
        V loop[] = {a.v[(uses[0] + 2) % 3].p, a.v[uses[0] % 3].p, b.v[(uses[1] + 2) % 3].p, a.v[(uses[0] + 1) % 3].p};
        float score = 0;
        for (int k = 0; k < 4; k++) {
            V left = loop[(k + 3) % 4] - loop[k], right = loop[(k + 1) % 4] - loop[k];
            if (V::dotProduct(V::crossProduct(right, left), a.normal()) <= 0) {
                score = 5;
                break;
            }
            score += qAbs(V::dotProduct(left.normalized(), right.normalized()));
        }
        if (score < 5) candidates.emplace_back(score, i, j);
    }
    std::sort(candidates.begin(), candidates.end());
    for (auto [score, i, j] : candidates)
        if (m[i].mate < 0 && m[j].mate < 0) {
            m[i].mate = j;
            m[j].mate = i;
        }
}
void repairPairs(Mesh &m) {
    for (int i = 0; i < m.size(); i++) {
        auto &a = m[i];
        int j = a.mate;
        if (j >= 0 && (j >= m.size() || m[j].mate != i || !share(a, m[j]))) a.mate = -1;
    }
}
QSet<int> Pick::faces(const Mesh &m) const {
    QSet<int> ids;
    for (int k : items) {
        int i = mode >= Edges ? k / 3 : k;
        if (i >= 0 && i < m.size()) ids.insert(i);
    }
    return ids;
}
QSet<int> Pick::corners(const Mesh &m, bool linked) const {
    QSet<int> ids;
    if (mode < Edges) {
        for (int i : faces(m))
            for (int j = 0; j < 3; j++)
                ids.insert(i * 3 + j);
    } else
        for (int k : items)
            if (k >= 0 && k < m.size() * 3) {
                ids.insert(k);
                if (mode == Edges) ids.insert(k / 3 * 3 + (k + 1) % 3);
            }
    if (linked) {
        Points points;
        for (int k : ids)
            points.insert(m[k / 3].v[k % 3].p);
        for (int k = 0; k < m.size() * 3; k++)
            if (points.count(m[k / 3].v[k % 3].p)) ids.insert(k);
    }
    return ids;
}
void Pick::all(const Mesh &m) {
    items.clear();
    for (int i = 0; i < m.size() * (mode >= Edges ? 3 : 1); i++)
        items.insert(i);
}
void Pick::select(const Mesh &m, int face, int corner, bool toggle) {
    if (!toggle) items.clear();
    if (face < 0 || face >= m.size()) return;
    QSet<int> group{face};
    if (mode == Model) group = every(m);
    if (mode == Quads && m[face].mate >= 0) group.insert(m[face].mate);
    if (mode == Islands) {
        auto links = adjacency(m, every(m));
        QList<int> pending{face};
        while (!pending.isEmpty()) {
            int i = pending.takeLast();
            for (int j = 0; j < 3; j++)
                for (int k : links[edge(m, i * 3 + j)])
                    if (!group.contains(k / 3)) {
                        group.insert(k / 3);
                        pending << k / 3;
                    }
        }
    }
    if (mode >= Edges) {
        int key = face * 3 + corner;
        group = {key};
        for (int k = 0; k < m.size() * 3; k++) {
            if (mode == Vertices && m[k / 3].v[k % 3].p == m[face].v[corner].p) group.insert(k);
            if (mode == Edges && !(edge(m, k) < edge(m, key)) && !(edge(m, key) < edge(m, k))) group.insert(k);
        }
    }
    if (toggle && items.contains(*group.begin()))
        items.subtract(group);
    else
        items.unite(group);
}
V Pick::center(const Mesh &m) const {
    auto ids = corners(m, false);
    if (ids.isEmpty()) return {};
    V lo(1e20, 1e20, 1e20), hi = -lo;
    for (int k : ids) {
        V p = m[k / 3].v[k % 3].p;
        for (int j = 0; j < 3; j++) {
            lo[j] = qMin(lo[j], p[j]);
            hi[j] = qMax(hi[j], p[j]);
        }
    }
    return (lo + hi) * .5;
}
void transform(Mesh &m, const Pick &pick, bool linked, V center, V offset, QQuaternion rotation, V scale) {
    for (int k : pick.corners(m, linked)) {
        auto &p = m[k / 3].v[k % 3].p;
        p = rotation.rotatedVector((p - center) * scale) + center + offset;
    }
    repairPairs(m);
}
void project(Mesh &m, const QSet<int> &faces, int axis) {
    V lo(1e20, 1e20, 1e20), hi = -lo;
    for (int i : faces)
        for (auto &v : m[i].v)
            for (int j = 0; j < 3; j++) {
                lo[j] = qMin(lo[j], v.p[j]);
                hi[j] = qMax(hi[j], v.p[j]);
            }
    for (int i : faces) {
        auto &t = m[i];
        V n = t.normal();
        int a = axis;
        if (a < 0) {
            a = 0;
            for (int j = 1; j < 3; j++)
                if (qAbs(n[j]) > qAbs(n[a])) a = j;
        }
        for (auto &v : t.v) {
            auto u = [&](int j) { return hi[j] == lo[j] ? .5f : (v.p[j] - lo[j]) / (hi[j] - lo[j]); };
            v.uv = {u(a == 0 ? 2 : 0), 1 - u(a == 1 ? 2 : 1)};
        }
    }
}
QString checkUVs(const Mesh &mesh) {
    // Strict interior intersection: touching at a shared seam is not overlap.
    auto side = [](UV a, UV b, UV p) {
        return (double(b.x()) - a.x()) * (double(p.y()) - a.y()) -
               (double(b.y()) - a.y()) * (double(p.x()) - a.x());
    };
    auto separated = [&](const Triangle &a, const Triangle &b) {
        for (int i = 0; i < 3; ++i) {
            UV p = a.v[i].uv, q = a.v[(i + 1) % 3].uv;
            const double sign = side(p, q, a.v[(i + 2) % 3].uv) > 0 ? 1 : -1;
            if (std::none_of(std::begin(b.v), std::end(b.v),
                             [&](const Corner &v) { return sign * side(p, q, v.uv) > 1e-12; }))
                return true;
        }
        return false;
    };
    struct Face { const Triangle *t; QRectF box; };
    QVector<Face> faces;
    int collapsed = 0, outside = 0;
    bool overlap = false;
    for (const auto &t : mesh) {
        UV lo = t.v[0].uv, hi = lo;
        for (auto &v : t.v)
            for (int i = 0; i < 2; ++i) {
                lo[i] = qMin(lo[i], v.uv[i]);
                hi[i] = qMax(hi[i], v.uv[i]);
            }
        if (lo.x() < -1e-6 || lo.y() < -1e-6 || hi.x() > 1.000001 || hi.y() > 1.000001) ++outside;
        if (qAbs(side(t.v[0].uv, t.v[1].uv, t.v[2].uv)) <= 1e-12) {
            ++collapsed;
        } else if (!overlap) {
            QRectF box(lo.toPointF(), hi.toPointF());
            for (const auto &other : faces)
                if (box.intersects(other.box) && !separated(t, *other.t) && !separated(*other.t, t)) {
                    overlap = true;
                    break;
                }
            faces.append(Face{&t, box});
        }
    }
    QStringList issues;
    if (collapsed) issues << QString("%1 collapsed").arg(collapsed);
    if (outside) issues << QString("%1 outside image").arg(outside);
    if (overlap) issues << "overlap (normal for Box)";
    return issues.isEmpty() ? "UV check passed." : "UV check · " + issues.join(" · ");
}

void colorsFromTexture(Mesh &m, const QImage &texture) {
    require(!texture.isNull(), "Create a texture first.");
    for (auto &t : m) {
        int r = 0, g = 0, b = 0, k = 0;
        auto tint = unpack565(t.color);
        for (int i = 0; i < 16; i++)
            for (int j = 0; j < 16 - i; j++) {
                float u = (i + 1.f / 3) / 16, v = (j + 1.f / 3) / 16;
                auto p = t.v[0].uv * (1 - u - v) + t.v[1].uv * u + t.v[2].uv * v;
                QRgb c = texture.pixel(qBound(0, int(p.x() * texture.width()), texture.width() - 1),
                                       qBound(0, int(p.y() * texture.height()), texture.height() - 1));
                r += qRed(c);
                g += qGreen(c);
                b += qBlue(c);
                k++;
            }
        t.color = pack565(qRgb(r * qRed(tint) / k / 255, g * qGreen(tint) / k / 255, b * qBlue(tint) / k / 255));
    }
}
void primitive(Mesh &m, const QString &kind, double size, V o, quint16 color) {
    require(size > 0, "Use a positive size.");
    float h = size / 2, s = size;
    int start = m.size();
    auto face = [&](QVector<V> p) {
        auto v = [&](int i) { return Corner{p[i] + o, {}}; };
        if (p.size() == 4)
            quad(m, v(0), v(1), v(2), v(3), color);
        else
            for (int i = 1; i + 1 < p.size(); i++)
                append(m, v(0), v(i), v(i + 1), color);
    };
    V a(-h, 0, -h), b(h, 0, -h), c(h, 0, h), d(-h, 0, h), y(0, s, 0);
    if (kind == "Triangle")
        face({{-h, 0, 0}, {h, 0, 0}, y});
    else if (kind == "Plane")
        face({a, d, c, b});
    else if (kind == "Box" || kind == "Pyramid" || kind == "Wedge") {
        QVector<V> base{a, b, c, d};
        face(base);
        if (kind == "Pyramid")
            for (int i = 0; i < 4; i++)
                face({base[i], y, base[(i + 1) % 4]});
        else if (kind == "Wedge") {
            face({b, a, a + y, b + y});
            face({d, c, b + y, a + y});
            face({a, d, a + y});
            face({b, b + y, c});
        } else {
            for (int i = 0; i < 4; i++) {
                V l = base[i], r = base[(i + 1) % 4];
                face({l, l + y, r + y, r});
            }
            face({a + y, d + y, c + y, b + y});
        }
    } else {
        QVector<QPointF> profile;
        int steps = kind == "Octahedron" ? 4 : 8;
        if (kind == "Cone" || kind == "Cylinder") profile = {{h, 0}, {kind == "Cone" ? 0 : h, s}};
        if (kind == "Octahedron") profile = {{0, 0}, {h, h}, {0, s}};
        if (kind == "Sphere" || kind == "Capsule") {
            float r = kind == "Sphere" ? h : h / 2;
            profile << QPointF(0, 0);
            for (int i = -2; i <= 2; i++) {
                double angle = M_PI * i / 6;
                profile << QPointF(r * cos(angle), (i > 0 ? s - r : r) + r * sin(angle));
                if (!i && r < h) profile << QPointF(r, s - r);
            }
            profile << QPointF(0, s);
        }
        if (kind == "Torus") {
            for (int i = 0; i < 6; i++)
                profile << QPointF(s / 3 + s / 6 * cos(M_PI * i / 3), s / 6 + s / 6 * sin(M_PI * i / 3));
            profile << profile.first();
        }
        QVector<V> previous, first;
        for (auto pt : profile) {
            QVector<V> ring;
            for (int i = 0; i < steps; i++)
                ring << V(pt.x() * cos(2 * M_PI * i / steps), pt.y(), pt.x() * sin(2 * M_PI * i / steps));
            if (previous.isEmpty())
                first = ring;
            else
                for (int i = 0; i < steps; i++) {
                    int j = (i + 1) % steps;
                    if (previous[i] == previous[j])
                        face({previous[i], ring[i], ring[j]});
                    else if (ring[i] == ring[j])
                        face({previous[i], ring[i], previous[j]});
                    else
                        face({previous[i], ring[i], ring[j], previous[j]});
                }
            previous = ring;
        }
        if (kind == "Cylinder" || kind == "Cone") face(first);
        if (kind == "Cylinder") {
            std::reverse(previous.begin(), previous.end());
            face(previous);
        }
    }
    QSet<int> created;
    for (int i = start; i < m.size(); i++)
        created.insert(i);
    project(m, created);
}

namespace {
Corner mix(Corner a, Corner b, float amount = .5f) {
    return {a.p + (b.p - a.p) * amount, a.uv + (b.uv - a.uv) * amount};
}
void clean(Mesh &m, bool duplicates) {
    QSet<int> keep;
    for (int i = 0; i < m.size(); i++) {
        auto &t = m[i];
        if (t.normal().isNull()) continue;
        bool found = false;
        if (duplicates)
            for (int j : keep) {
                bool same = true;
                for (auto v : t.v)
                    if (std::none_of(std::begin(m[j].v), std::end(m[j].v), [&](Corner p) { return p.p == v.p; }))
                        same = false;
                if (same) {
                    found = true;
                    break;
                }
            }
        if (!found) keep.insert(i);
    }
    Mesh result;
    copyFaces(result, m, keep);
    m = result;
}
void orient(Mesh &m, const QSet<int> &ids) {
    auto links = adjacency(m, ids);
    auto remaining = ids;
    while (!remaining.isEmpty()) {
        QList<int> group{*remaining.begin()};
        remaining.remove(group.first());
        QSet<int> flipped;
        double volume = 0;
        for (int i = 0; i < group.size(); i++) {
            int face = group[i];
            auto &t = m[face];
            volume +=
                (flipped.contains(face) ? -1 : 1) * V::dotProduct(t.v[0].p, V::crossProduct(t.v[1].p, t.v[2].p));
            for (int j = 0; j < 3; j++)
                for (int k : links[edge(m, face * 3 + j)])
                    if (remaining.remove(k / 3)) {
                        if ((t.v[j].p == m[k / 3].v[k % 3].p) != flipped.contains(face)) flipped.insert(k / 3);
                        group << k / 3;
                    }
        }
        for (int face : group)
            if (flipped.contains(face) != (volume < 0)) m[face].flip();
    }
}
void boundaries(Mesh &m, const Pick &pick, bool bridge, quint16 color) {
    auto links = adjacency(m, every(m));
    std::map<V, Corner, Less> next;
    for (int k : pick.items) {
        require(links[edge(m, k)].size() == 1, "Select open boundary edges.");
        const auto &t = m[k / 3];
        next[t.v[(k + 1) % 3].p] = t.v[k % 3];
    }
    QVector<QVector<Corner>> loops;
    while (!next.empty()) {
        QVector<Corner> loop;
        V start = next.begin()->first, p = start;
        do {
            require(next.count(p), "Select complete boundary loops.");
            auto v = next[p];
            next.erase(p);
            loop << v;
            p = v.p;
        } while (p != start);
        require(loop.size() >= 3, "Invalid boundary.");
        loops.append(loop);
    }
    require(loops.size() == (bridge ? 2 : 1), "Select one loop for Fill Hole or two equal loops for Bridge.");
    auto a = loops[0];
    if (!bridge) {
        V normal;
        for (int i = 0; i < a.size(); i++)
            normal += V::crossProduct(a[i].p, a[(i + 1) % a.size()].p);
        while (a.size() > 2) {
            bool cut = false;
            for (int i = 0; i < a.size(); i++) {
                auto l = a[(i + a.size() - 1) % a.size()], p = a[i], r = a[(i + 1) % a.size()];
                auto side = [&](V x, V y, V z) { return V::dotProduct(normal, V::crossProduct(y - x, z - x)); };
                if (side(l.p, p.p, r.p) <= 0) continue;
                bool inside = false;
                for (auto v : a)
                    if (v.p != l.p && v.p != p.p && v.p != r.p && side(l.p, p.p, v.p) >= 0 &&
                        side(p.p, r.p, v.p) >= 0 && side(r.p, l.p, v.p) >= 0)
                        inside = true;
                if (inside) continue;
                append(m, l, p, r, color);
                a.removeAt(i);
                cut = true;
                break;
            }
            require(cut, "Cannot triangulate this boundary.");
        }
    } else {
        auto b = loops[1];
        int n = a.size();
        require(n == b.size(), "Bridge needs equal edge counts.");
        int start = 0;
        for (int i = 1; i < n; i++)
            if ((a[0].p - b[i].p).lengthSquared() < (a[0].p - b[start].p).lengthSquared()) start = i;
        for (int i = 0; i < n; i++)
            quad(m, a[i], a[(i + 1) % n], b[(start + n - i - 1) % n], b[(start + n - i) % n], color);
    }
}
void bevel(Mesh &m, const Pick &pick, float amount) {
    auto links = adjacency(m, every(m));
    std::set<Edge> selected;
    for (int k : pick.items)
        selected.insert(edge(m, k));
    require(selected.size() == 1, "Select one shared edge to bevel.");
    auto e = *selected.begin();
    auto adjacent = links[e];
    require(adjacent.size() == 2 && amount > 0, "Bevel needs two adjacent faces and a positive width.");
    // Cut each incident triangle at both ends and close the ends of the chamfer.
    Corner l[2], r[2], a, b;
    for (int i = 0; i < 2; i++) {
        int k = adjacent[i];
        auto t = m[k / 3];
        auto p = t.v[k % 3], q = t.v[(k + 1) % 3], h = t.v[(k + 2) % 3];
        float f = amount / ((h.p - p.p).distanceToLine({}, (q.p - p.p).normalized()));
        require(f > 0 && f < 1, "Reduce bevel width.");
        if (!i) {
            a = p;
            b = q;
        } else
            require(a.p == q.p && b.p == p.p, "Fix face winding before beveling.");
        l[i] = mix(i ? q : p, h, f);
        r[i] = mix(i ? p : q, h, f);
        m[k / 3].v[k % 3] = i ? r[i] : l[i];
        m[k / 3].v[(k + 1) % 3] = i ? l[i] : r[i];
    }
    quint16 c = m[adjacent.first() / 3].color;
    quad(m, r[0], l[0], l[1], r[1], c);
    append(m, a, l[1], l[0], c);
    append(m, b, r[0], r[1], c);
}
void decimate(Mesh &m, QSet<int> ids, float percent) {
    require(percent > 0 && percent < 100, "Enter the percentage to keep (1–99).");
    int target = qMax(1, qRound(ids.size() * percent / 100));
    auto links = adjacency(m, ids);
    std::vector<std::pair<float, Edge>> edges;
    Points fixed;
    for (int i : every(m) - ids)
        for (auto v : m[i].v)
            fixed.insert(v.p);
    for (auto &[e, neighbours] : links) {
        if (neighbours.size() != 2) {
            fixed.insert(e.a);
            fixed.insert(e.b);
        } else
            edges.emplace_back((e.a - e.b).lengthSquared(), e);
    }
    std::sort(edges.begin(), edges.end());
    int left = ids.size();
    for (auto &[cost, e] : edges) {
        if (left <= target) break;
        if (fixed.count(e.a) || fixed.count(e.b)) continue;
        V mid = (e.a + e.b) * .5;
        bool valid = true;
        QList<int> removed;
        for (int i : ids) {
            auto t = m[i];
            int count = 0;
            for (auto &v : t.v)
                if (v.p == e.a || v.p == e.b) {
                    v.p = mid;
                    count++;
                }
            if (count == 2)
                removed << i;
            else if (count == 1 && V::dotProduct(t.normal(), m[i].normal()) <= 0)
                valid = false;
        }
        if (!valid || removed.size() != 2 || left <= 2) continue;
        for (int i : ids)
            for (auto &v : m[i].v)
                if (v.p == e.a || v.p == e.b) v.p = mid;
        for (int i : removed)
            ids.remove(i);
        left -= 2;
        fixed.insert(e.a);
        fixed.insert(e.b);
    }
    int old = m.size();
    clean(m, true);
    require(m.size() < old, "No safe edge collapse. Select more faces.");
}
} // namespace
void modelTool(Document &doc, Pick &pick, const QString &op, double amount, int axis, quint16 color) {
    Mesh &m = doc.mesh;
    auto ids = pick.faces(m);
    require(!ids.isEmpty(), "Select geometry first.");
    if (op == "Paint faces" || op == "Wireframe" || op == "Flip winding" || op == "Recalculate normals") {
        if (op == "Recalculate normals")
            orient(m, ids);
        else
            for (int i : ids) {
                if (op == "Paint faces") m[i].color = color;
                if (op == "Wireframe") m[i].wire = !m[i].wire;
                if (op == "Flip winding") m[i].flip();
            }
        repairPairs(m);
        return;
    }
    require(!doc.clip.active(), "Clear parts and poses before changing topology.");
    if (op == "Join as Quad" || op == "Split into Triangles") {
        if (op == "Join as Quad") {
            require(ids.size() == 2, "Select two triangles.");
            auto v = ids.values();
            auto &a = m[v[0]], &b = m[v[1]];
            require(a.mate < 0 && b.mate < 0 && share(a, b) && V::dotProduct(a.normal(), b.normal()) > .99999f,
                    "Select two unpaired coplanar triangles sharing an edge.");
            a.mate = v[1];
            b.mate = v[0];
        } else
            for (int i : ids)
                if (m[i].mate >= 0) {
                    m[m[i].mate].mate = -1;
                    m[i].mate = -1;
                }
        return;
    }
    auto rest = every(m) - ids;
    Mesh out;
    if (op == "Delete") {
        copyFaces(out, m, rest);
        m = out;
        pick.items.clear();
        return;
    }
    if (op == "Duplicate" || op == "Mirror") {
        int start = m.size();
        copyFaces(out, m, ids);
        for (auto &f : out) {
            if (f.mate >= 0) f.mate += start;
            for (auto &v : f.v)
                if (op == "Duplicate")
                    v.p[axis] += amount;
                else
                    v.p[axis] = 2 * amount - v.p[axis];
            if (op == "Mirror") f.flip();
        }
        m += out;
        require(m.size() <= 2048, "Too many triangles.");
        pick.mode = Triangles;
        pick.items = every(m);
        for (int i = 0; i < start; i++)
            pick.items.remove(i);
        return;
    }
    if (op == "Union" || op == "Difference" || op == "Intersection")
        m = booleanMesh(m, ids, op);
    else if (op == "Cleanup")
        clean(m, true);
    else if (op == "Decimate")
        decimate(m, ids, amount);
    else if (op == "Face from vertices" || op == "Merge Vertices") {
        require(pick.mode == Vertices, "Use Vertices selection.");
        QVector<Corner> pts;
        Points seen;
        auto keys = pick.items.values();
        std::sort(keys.begin(), keys.end());
        for (int k : keys) {
            auto v = m[k / 3].v[k % 3];
            if (seen.insert(v.p).second) pts << v;
        }
        if (op == "Face from vertices") {
            require(pts.size() == 3 && !V::normal(pts[0].p, pts[1].p, pts[2].p).isNull(),
                    "Select three non-collinear vertices.");
            append(m, pts[0], pts[1], pts[2], color);
        } else {
            require(pts.size() >= 2, "Select at least two vertices.");
            V p;
            for (auto v : pts)
                p += v.p;
            for (int k : pick.corners(m, true))
                m[k / 3].v[k % 3].p = p / pts.size();
            clean(m, false);
        }
    } else if (op == "Fill Hole" || op == "Bridge" || op == "Bevel") {
        require(pick.mode == Edges, "Use Edges selection.");
        if (op == "Bevel")
            bevel(m, pick, amount);
        else
            boundaries(m, pick, op == "Bridge", color);
    } else if (op == "Subdivide") {
        copyFaces(out, m, rest);
        for (int i : ids) {
            auto &t = m[i];
            auto a = t.v[0], b = t.v[1], c = t.v[2], x = mix(a, b), y = mix(b, c), z = mix(c, a);
            for (auto tri : {Triangle{{a, x, z}}, Triangle{{x, b, y}}, Triangle{{z, y, c}}, Triangle{{x, y, z}}}) {
                tri.color = t.color;
                tri.wire = t.wire;
                out << tri;
            }
        }
        m = out;
    } else if (op == "Extrude" || op == "Inset") {
        require(amount != 0, "Enter an amount.");
        auto links = adjacency(m, ids);
        V n = m[*ids.begin()].normal(), p = pick.center(m);
        for (int i : ids)
            require(V::dotProduct(n, m[i].normal()) > .9999, "Select a flat region with consistent winding.");
        float radius = 1e20;
        for (auto &[e, list] : links)
            if (list.size() == 1) radius = qMin(radius, p.distanceToLine(e.a, (e.b - e.a).normalized()));
        require(radius < 1e20 && (op != "Inset" || (amount > 0 && amount < radius)),
                "Select a region with a boundary and use a smaller positive inset.");
        auto moved = [&](Corner v) {
            v.p += op == "Extrude" ? n * amount : (p - v.p) * (amount / radius);
            return v;
        };
        for (auto &[e, list] : links)
            if (list.size() == 1) {
                int k = list.first();
                auto t = m[k / 3];
                auto a = t.v[k % 3], b = t.v[(k + 1) % 3], c = moved(b), d = moved(a);
                a.uv = {0, 1};
                b.uv = {1, 1};
                c.uv = {1, 0};
                d.uv = {0, 0};
                quad(m, a, b, c, d, t.color);
            }
        for (int i : ids)
            for (auto &v : m[i].v)
                v = moved(v);
        repairPairs(m);
        return;
    } else
        require(false, "Unknown operation.");
    require(m.size() <= 2048, "Operation exceeds 2,048 triangles.");
    repairPairs(m);
    pick.items.clear();
}
} // namespace author
