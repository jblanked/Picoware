#include "asset_generator.hpp"
#include <QtMath>
#include <random>

namespace author {
const QVector<Generator> &generators() {
    static const QVector<Generator> list{
        {"Tree", {{"shape", "Crown", 0, 0, 1, 0, {"Pine", "Rounded"}},
                  {"height", "Height", 4, .5, 50, 2},
                  {"width", "Spread", 2.4, .5, 40, 2},
                  {"trunk", "Trunk %", 12, 4, 35},
                  {"tiers", "Layers", 3, 1, 6},
                  {"variation", "Variation %", 55, 0, 100}}},
        {"Rock", {{"width", "Width", 2, .2, 50, 2},
                  {"depth", "Depth", 1.65, .2, 50, 2},
                  {"height", "Height", 1.3, .2, 50, 2},
                  {"sides", "Sides", 8, 4, 16},
                  {"variation", "Roughness %", 70, 0, 100},
                  {"stone", "Stone", 0, 0, 2, 0, {"Granite", "Sandstone", "Slate"}}}},
        {"Building", {{"roof", "Roof", 0, 0, 2, 0, {"Gable", "Hip", "Flat"}},
                      {"width", "Width", 5, 1, 50, 2},
                      {"depth", "Depth", 4, 1, 50, 2},
                      {"floors", "Floors", 2, 1, 8},
                      {"storey", "Floor height", 2.5, 1, 6, 2},
                      {"windows", "Window bays", 3, 1, 6}}}};
    return list;
}
QJsonObject Generator::defaults(int seed) const {
    QJsonObject result{{"version", 1}, {"kind", name}, {"seed", seed}, {"uv", true}};
    for (const auto &field : fields) result.insert(field.key, field.initial);
    return result;
}
const Generator *generatorFor(const QJsonObject &r) {
    // Recipes also arrive from imported projects. Unknown settings leave a usable static mesh.
    if (r["version"].toInt() != 1 || r["seed"].toInt(-1) < 0 || r["seed"].toInt() > 999999 ||
        !r["uv"].isBool()) return nullptr;
    for (const auto &g : generators()) {
        if (r["kind"].toString() != g.name || r.size() != g.fields.size() + 4) continue;
        for (const auto &field : g.fields) {
            const auto v = r[field.key];
            if (!v.isDouble() || v.toDouble() < field.minimum || v.toDouble() > field.maximum ||
                (!field.decimals && v.toInt(-1) == -1)) return nullptr;
        }
        return &g;
    }
    return nullptr;
}

namespace {
struct Builder {
    Mesh mesh;
    std::mt19937 rng;
    explicit Builder(int seed) : rng(seed) {}
    // Fixed conversion keeps the same sequence across standard library implementations.
    float noise() { return float(rng() >> 8) / 8388608.f - 1.f; }
    quint16 tint(QRgb color, float light) {
        auto channel = [light](int c) { return qBound(0, qRound(c * light), 255); };
        return pack565(qRgb(channel(qRed(color)), channel(qGreen(color)), channel(qBlue(color))));
    }
    void face(V a, V b, V c, quint16 color) {
        mesh.append(Triangle{{{a, {}}, {b, {}}, {c, {}}}, color});
    }
    void quad(V a, V b, V c, V d, quint16 color) {
        int i = mesh.size();
        face(a, b, c, color);
        face(a, c, d, color);
        mesh[i].mate = i + 1;
        mesh[i + 1].mate = i;
    }
    void solid(QString kind, V origin, V size, quint16 color) {
        int first = mesh.size();
        primitive(mesh, kind, 1, {}, color);
        for (int i = first; i < mesh.size(); ++i)
            for (auto &v : mesh[i].v) v.p = v.p * size + origin;
    }
    // A flat base, optional shoulder ring and a tip. Shared vertices keep each shell closed.
    void crown(V origin, V size, int sides, float roughness, QRgb color, bool rounded) {
        QVector<V> base, shoulder;
        float phase = noise() * roughness;
        auto point = [&](float angle, float radius, float height) {
            return origin + V(cos(angle) * radius, height, sin(angle) * radius) * size;
        };
        for (int i = 0; i < sides; ++i) {
            float angle = phase + 2 * M_PI * i / sides;
            base << point(angle, 1 + .23f * roughness * noise(), 0);
            if (rounded) {
                float radius = .78f + .27f * roughness * noise();
                shoulder << point(angle, radius, .70f + .26f * roughness * noise());
            }
        }
        V tip = point(phase, (rounded ? .38f : .15f) * roughness, 1);
        for (int i = 0; i < sides; ++i) {
            int j = (i + 1) % sides;
            face(origin, base[i], base[j], tint(color, .65f));
            auto shade = tint(color, .91f + .18f * roughness * noise());
            if (rounded) {
                face(base[i], shoulder[i], shoulder[j], shade);
                face(base[i], shoulder[j], base[j], tint(color, .8f + .2f * roughness * noise()));
                face(shoulder[i], tip, shoulder[j], tint(color, 1.16f + .15f * roughness * noise()));
            } else face(base[i], tip, base[j], shade);
        }
    }
    void tree(const QJsonObject &r) {
        float height = r["height"].toDouble(), width = r["width"].toDouble();
        float trunk = width * r["trunk"].toInt() / 100, variation = r["variation"].toInt() / 100.f;
        int layers = r["tiers"].toInt();
        bool round = r["shape"].toInt();
        solid("Cylinder", {}, {trunk, height * .48f, trunk}, tint(0x86502e, 1));
        for (int i = 0; i < layers; ++i) {
            float fraction = i / float(layers + 1);
            float bottom = .27f + .73f * fraction;
            float radius = width * .5f * (1 - fraction * (round ? .51f : .89f));
            QRgb green = round ? 0x79aa41 : 0x2d945b;
            float light = .74f + .6f * fraction + variation * .09f * noise();
            crown({0, height * bottom, 0}, {radius, height * 1.46f / (layers + 1), radius},
                  7, variation, unpack565(tint(green, light)), round);
        }
    }
    void rock(const QJsonObject &r) {
        static constexpr QRgb stones[] = {0x89919c, 0xcc8553, 0x4b6575};
        crown({}, {float(r["width"].toDouble() / 2), float(r["height"].toDouble()),
                   float(r["depth"].toDouble() / 2)}, r["sides"].toInt(),
              r["variation"].toInt() / 100.f, stones[r["stone"].toInt()], true);
    }
    void building(const QJsonObject &r) {
        float w = r["width"].toDouble(), d = r["depth"].toDouble(), step = r["storey"].toDouble();
        int floors = r["floors"].toInt(), bays = r["windows"].toInt(), roof = r["roof"].toInt();
        float h = floors * step, rise = qMin(w * .3f, step * .7f);
        static constexpr QRgb walls[] = {0xeed6aa, 0xd8956b, 0xc3cfb0, 0xa2becd, 0xe4c6b8};
        auto wall = tint(walls[rng() % 5], 1);
        auto tile = tint(roof == 2 ? 0x536273 : 0xa44130, 1.f + .22f * noise());
        solid("Box", {}, {w, h, d}, wall);
        if (roof == 2) solid("Box", {0,h,0}, {w * 1.06f, step * .09f, d * 1.06f}, tile);
        else if (roof == 1) solid("Pyramid", {0,h,0}, {w * 1.08f, rise, d * 1.08f}, tile);
        else {
            V a(-w/2,h,-d/2), b(w/2,h,-d/2), c(w/2,h,d/2), e(-w/2,h,d/2);
            V back(0,h+rise,-d/2), front(0,h+rise,d/2);
            face(b,a,back,wall);
            face(e,c,front,wall);
            V lip(0, 0, d * .045f);
            V left = (a - back) * .10f, right = (b - back) * .10f;
            quad(a + left - lip, e + left + lip, front + lip, back - lip, tile);
            quad(c + right + lip, b + right - lip, back - lip, front + lip, tile);
        }
        for (int side = 0; side < 4; ++side) {
            V normal = side == 0 ? V(0,0,1) : side == 1 ? V(1,0,0) : side == 2 ? V(0,0,-1) : V(-1,0,0);
            V right(normal.z(), 0, -normal.x());
            float pitch = (side % 2 ? d : w) / bays;
            for (int i = 0; i < floors; ++i) {
                for (int j = 0; j < bays; ++j) {
                    bool door = !side && !i && j == bays / 2;
                    V center = normal * ((side % 2 ? w : d) * .5f + .012f)
                             + right * ((j + .5f - bays * .5f) * pitch)
                             + V(0, (i + (door ? .39f : .54f)) * step, 0);
                    V x = right * (pitch * (door ? .32f : .24f)), y(0, step * (door ? .39f : .21f), 0);
                    auto glass = noise() > .38f ? 0xffd376 : 0x30516b;
                    quad(center-x-y, center+x-y, center+x+y, center-x+y, tint(door ? 0x623929 : glass, 1));
                }
            }
        }
    }
};
} // namespace

Document generate(const QJsonObject &r) {
    require(generatorFor(r), "Invalid procedural asset settings.");
    Builder b(r["seed"].toInt());
    if (r["kind"] == "Tree") b.tree(r);
    else if (r["kind"] == "Rock") b.rock(r);
    else b.building(r);
    Document doc;
    doc.mesh = std::move(b.mesh);
    doc.generator = r;
    doc.mapped = r["uv"].toBool();
    if (doc.mapped) {
        Pick all;
        all.all(doc.mesh);
        project(doc.mesh, all.items);
    }
    return doc;
}
} // namespace author
