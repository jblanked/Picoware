#include "asset_document.hpp"
#include <algorithm>
#include <memory>

namespace author {
namespace {
// Partition convex polygons against oriented face planes. Keep material seams by
// interpolating UVs independently on each side of an edge.
struct Polygon {
    QVector<Corner> vertices;
    V normal;
    quint16 color;
    quint8 wire;
    void reverse() {
        std::reverse(vertices.begin(), vertices.end());
        normal = -normal;
    }
};
using Polys = QVector<Polygon>;
struct Tree {
    V normal, point;
    Polys faces;
    std::unique_ptr<Tree> front, back;
    int &budget;
    explicit Tree(int &remaining) : budget(remaining) {}
    void split(const Polygon &poly, Polys &same, Polys &opposite, Polys &above, Polys &below) const {
        auto &v = poly.vertices;
        QVector<float> distances;
        bool pos = false, neg = false;
        for (auto &c : v) {
            float d = V::dotProduct(normal, c.p - point);
            if (qAbs(d) < 1e-5f) d = 0;
            distances << d;
            pos |= d > 0;
            neg |= d < 0;
        }
        if (!neg && !pos) {
            (V::dotProduct(normal, poly.normal) > 0 ? same : opposite) << poly;
            return;
        }
        if (!neg) {
            above << poly;
            return;
        }
        if (!pos) {
            below << poly;
            return;
        }
        require(--budget > 0, "Boolean too complex. Simplify the operands.");
        Polygon a = poly, b = poly;
        a.vertices.clear();
        b.vertices.clear();
        for (int i = 0; i < v.size(); i++) {
            int j = (i + 1) % v.size();
            float x = distances[i], y = distances[j];
            if (x >= 0) a.vertices << v[i];
            if (x <= 0) b.vertices << v[i];
            if (x * y < 0) {
                float t = x / (x - y);
                Corner c{v[i].p + (v[j].p - v[i].p) * t, v[i].uv + (v[j].uv - v[i].uv) * t};
                a.vertices << c;
                b.vertices << c;
            }
        }
        above << a;
        below << b;
    }
    void insert(const Polys &input, int depth = 0) {
        if (input.isEmpty()) return;
        require(depth < 512, "Boolean too deep. Simplify the operands.");
        if (faces.isEmpty()) {
            normal = input.first().normal;
            point = input.first().vertices.first().p;
        }
        Polys a, b;
        for (auto &p : input)
            split(p, faces, faces, a, b);
        auto add = [&](std::unique_ptr<Tree> &node, Polys &pieces) {
            if (pieces.isEmpty()) return;
            if (!node) node = std::make_unique<Tree>(budget);
            node->insert(pieces, depth + 1);
        };
        add(front, a);
        add(back, b);
    }
    void invert() {
        for (auto &f : faces)
            f.reverse();
        normal = -normal;
        if (front) front->invert();
        if (back) back->invert();
        front.swap(back);
    }
    Polys outside(const Polys &input) const {
        Polys a, b;
        for (auto &p : input)
            split(p, a, b, a, b);
        if (front && !a.isEmpty()) a = front->outside(a);
        if (back && !b.isEmpty()) a += back->outside(b);
        return a;
    }
    void trim(const Tree &other) {
        faces = other.outside(faces);
        if (front) front->trim(other);
        if (back) back->trim(other);
    }
    Polys gather() const {
        auto pieces = faces;
        if (front) pieces += front->gather();
        if (back) pieces += back->gather();
        return pieces;
    }
};
void closed(const Polys &p) {
    require(!p.isEmpty(), "Select one closed solid. The remaining faces form the second solid.");
    for (auto &f : p)
        for (int i = 0; i < 3; i++) {
            V a = f.vertices[i].p, b = f.vertices[(i + 1) % 3].p;
            int count = 0;
            for (auto &other : p)
                for (int k = 0; k < 3; k++)
                    count += other.vertices[k].p == b && other.vertices[(k + 1) % 3].p == a;
            require(count == 1, "Each operand must be a closed solid with consistent winding.");
        }
}
} // namespace
Mesh booleanMesh(const Mesh &mesh, const QSet<int> &selected, const QString &op) {
    Polys left, right;
    for (int i = 0; i < mesh.size(); i++) {
        auto &f = mesh[i];
        require(!f.normal().isNull(), "Clean degenerate faces first.");
        (selected.contains(i) ? left : right).append(Polygon{{f.v[0], f.v[1], f.v[2]}, f.normal(), f.color, f.wire});
    }
    closed(left);
    closed(right);
    int budget = 32768;
    Tree a(budget), b(budget);
    a.insert(left);
    b.insert(right);
    // Difference is the complement of the union of the complement of A with B.
    if (op != "Union") a.invert();
    if (op == "Intersection") {
        b.trim(a);
        b.invert();
        a.trim(b);
        b.trim(a);
    } else {
        a.trim(b);
        b.trim(a);
        b.invert();
        b.trim(a);
        b.invert();
    }
    auto result = a.gather() + b.gather();
    Mesh out;
    for (auto &p : result) {
        if (op != "Union") p.reverse();
        for (int j = 2; j < p.vertices.size(); j++) {
            Triangle t{{p.vertices[0], p.vertices[j - 1], p.vertices[j]}, p.color, p.wire};
            if (!t.normal().isNull()) out << t;
        }
    }
    require(!out.isEmpty(), "The boolean result is empty.");
    return out;
}
} // namespace author
