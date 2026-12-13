#include "document.hpp"
#include "asset_document.hpp"
#include <QDataStream>
#include <QIODevice>
#include <QJsonArray>
#include <QJsonDocument>
#include <QCryptographicHash>
#include <QtMath>

QStringList Terrain::presets() {
    return {"Rolling hills", "Mountains", "Dunes", "Island", "Valley", "Volcano", "Plains"};
}
QStringList Terrain::materials() { return {"Automatic", "Grass", "Sand", "Stone", "Snow", "Water"}; }

namespace {
double sample(int seed, int x, int z) {
    quint32 h = quint32(seed) ^ (quint32(x) * 73856093u) ^ (quint32(z) * 19349663u);
    h ^= h >> 16;
    h *= 0x7feb352du;
    h ^= h >> 15;
    h *= 0x846ca68bu;
    h ^= h >> 16;
    return h / 4294967295.;
}
double blend(double a, double b, double t) { return a + (b-a)*t*t*(3-2*t); }
double noise(int seed, double x, double z) {
    int i = int(x), j = int(z);
    return blend(blend(sample(seed,i,j),sample(seed,i+1,j),x-i),
                 blend(sample(seed,i,j+1),sample(seed,i+1,j+1),x-i),z-j);
}
}

void Terrain::generate() {
    heights.fill(0, (cells+1)*(cells+1));
    paint.fill(0, cells*cells);
    for (int j = 1; j < cells; ++j) {
        for (int i = 1; i < cells; ++i) {
            double u = double(i)/cells, v = double(j)/cells;
            double x = 2*u-1, z = 2*v-1, radius = std::hypot(x,z);
            double f = frequency, amplitude = 1, total = 0, n = 0;
            for (int octave = 0; octave < 4; ++octave) {
                n += noise(seed + octave*101, u*f, v*f) * amplitude;
                total += amplitude;
                amplitude *= roughness * .01;
                f *= 2;
            }
            n /= total;
            double value = n;
            switch (preset) {
            case 1: value = (1-std::abs(2*n-1))*(.4+.6*n); break;
            case 2: value = .48 + .32*std::sin(frequency*M_PI*(x+.24*n)) + .2*n; break;
            case 3: value = 1-radius+.45*(n-.5); break;
            case 4: value = std::abs(x+.16*std::sin(z*4))*(.5+.6*n); break;
            case 5: value = 1-1.6*std::abs(radius-.28)+.24*(n-.5); break;
            case 6: value = 0; break;
            }
            const double coast = water * .01;
            value = qBound(0., (value-coast)/(1-coast), 1.);
            value *= qMin(1., (1-qMax(std::abs(x),std::abs(z)))*2);
            heights[index(i,j)] = qRound(elevation*100*value);
        }
    }
    rebuild();
}

// Use the same diagonal as the triangles, including on non-planar quads.
float Terrain::height(QPointF p) const {
    if (!active()) return 0;
    double x = (p.x()/width+.5)*cells, z = (p.y()/depth+.5)*cells;
    if (x < 0 || z < 0 || x >= cells || z >= cells) return 0;
    int i = int(x), j = int(z);
    x -= i; z -= j;
    if (x+z <= 1) return y(i,j)*(1-x-z)+y(i+1,j)*x+y(i,j+1)*z;
    return y(i+1,j+1)*(x+z-1)+y(i+1,j)*(1-z)+y(i,j+1)*(1-x);
}
QVector3D Terrain::normal(QPointF p) const {
    const QPointF dx(.01,0), dz(0,.01);
    return QVector3D(height(p-dx)-height(p+dx), .02f, height(p-dz)-height(p+dz)).normalized();
}

void Terrain::rebuild() {
    chunks.clear();
    if (!active()) return;
    int across = cells/chunkCells;
    chunks.resize(across*across);
    const QRgb palette[] = {0, 0x729e50, 0xe7bf79, 0x898581, 0xf2f6f7, 0x408eb2};
    auto vertex = [&](int i, int j) {
        return QVector3D((float(i)/cells-.5f)*width, y(i,j), (float(j)/cells-.5f)*depth);
    };
    for (int j=0; j<cells; ++j) for (int i=0; i<cells; ++i) {
        auto a=vertex(i,j), b=vertex(i,j+1), c=vertex(i+1,j), d=vertex(i+1,j+1);
        auto &chunk=chunks[j/chunkCells*across + i/chunkCells];
        auto add = [&](QVector3D p, QVector3D q, QVector3D r) {
            auto up = QVector3D::normal(p,q,r);
            const float h = (p.y()+q.y()+r.y())/(3*elevation);
            int color = paint[j*cells+i];
            if (!color) {
                if (water && h==0) color=5;
                else if (preset==2 || (water && h<.09)) color=2;
                else if (h>.78 && preset!=5) color=4;
                else if (up.y()<.85 || h>.61 || preset==5) color=3;
                else color=1;
            }
            double light = qBound(.48, .62 + .42*QVector3D::dotProduct(up, QVector3D(-.48,.76,-.44)) + h*.09, 1.04);
            QRgb rgb = palette[color];
            auto channel = [light](int v){return qMin(255,qRound(v*light));};
            auto tint = author::pack565(qRgb(channel(qRed(rgb)),channel(qGreen(rgb)),channel(qBlue(rgb))));
            chunk.append({{p.x(),p.y(),p.z(),q.x(),q.y(),q.z(),r.x(),r.y(),r.z()},tint});
        };
        add(a,b,c);
        add(d,c,b);
    }
}

std::optional<QVector3D> Terrain::intersect(QVector3D origin, QVector3D direction, float nearDepth) const {
    // Brush picking is independent of props and also works from orthographic cameras.
    float nearest = INFINITY;
    for (const auto &chunk : chunks) for (const auto &face : chunk) {
        auto v = [&](int n){return QVector3D(face.v[n],face.v[n+1],face.v[n+2]);};
        auto a=v(0), b=v(3)-a, c=v(6)-a;
        auto h=QVector3D::crossProduct(direction,c);
        float det=QVector3D::dotProduct(b,h);
        if (std::abs(det)<1e-8f) continue;
        auto s=origin-a;
        float u=QVector3D::dotProduct(s,h)/det;
        if (u<0 || u>1) continue;
        auto q=QVector3D::crossProduct(s,b);
        float w=QVector3D::dotProduct(direction,q)/det;
        if (w<0 || w+u>1) continue;
        float t=QVector3D::dotProduct(c,q)/det;
        if (t>=nearDepth && t<nearest) nearest=t;
    }
    if (!std::isfinite(nearest)) return {};
    return origin+direction*nearest;
}

bool Terrain::sculpt(QPointF p, Brush tool, double radius, double strength, double target, int material, double sx, double sz) {
    if (!active() || tool==Off || radius<=0 || material<0 || material>=materials().size()) return false;
    bool changed=false;
    const auto source=heights;
    const bool painting=tool==Paint;
    int first=painting?0:1;
    for (int j=first;j<cells;++j) for (int i=first;i<cells;++i) {
        double x=((i+(painting?.5:0))/cells-.5)*width;
        double z=((j+(painting?.5:0))/cells-.5)*depth;
        double r=std::hypot((p.x()-x)*sx,(p.y()-z)*sz)/radius;
        if (r>=1) continue;
        if (painting) {
            auto &slot=paint[j*cells+i];
            changed |= slot!=material;
            slot=material;
            continue;
        }
        int k=index(i,j);
        double value=source[k];
        double weight=blend(1,0,r);
        if (tool==Flatten) value=target*100;
        else if (tool==Smooth) {
            double avg=(source[k-1]+source[k+1]+source[k-cells-1]+source[k+cells+1])*.25;
            value+=(avg-value)*weight*qMin(1.,strength);
        } else if (tool==Stamp) value+=strength*100*(.48*std::exp(-100*(r-.72)*(r-.72))-weight);
        else value+=(tool==Raise?1:-1)*strength*100*weight;
        int next=qBound(0,qRound(value),1600);
        if (next!=source[k]) { heights[k]=next; changed=true; }
    }
    if (changed) rebuild();
    return changed;
}

QJsonObject Terrain::json() const {
    QJsonArray grid, colors;
    for (int h : heights) grid.append(h);
    for (int c : paint) colors.append(c);
    return {{"cells",cells},{"width",width},{"depth",depth},{"elevation",elevation},{"water",water},
            {"frequency",frequency},{"roughness",roughness},{"preset",preset},{"seed",seed},
            {"heights",grid},{"paint",colors}};
}
bool Terrain::read(const QJsonObject &obj, Terrain &result) {
    Terrain t;
    auto read = [&](const char *key,int &out,int lo,int hi) {
        out=obj[key].toInt(-1);
        return out>=lo && out<=hi;
    };
    if (!read("cells",t.cells,8,32) || (t.cells!=8 && t.cells!=16 && t.cells!=32) ||
        !read("width",t.width,8,840) || !read("depth",t.depth,8,840) ||
        !read("elevation",t.elevation,1,16) || !read("water",t.water,0,90) ||
        !read("frequency",t.frequency,1,12) || !read("roughness",t.roughness,0,100) ||
        !read("seed",t.seed,0,999999) || !read("preset",t.preset,0,presets().size()-1)) return false;
    auto grid=obj["heights"].toArray(), colors=obj["paint"].toArray();
    if (grid.size()!=(t.cells+1)*(t.cells+1) || colors.size()!=t.cells*t.cells) return false;
    for (int i=0;i<grid.size();++i) {
        int h=grid[i].toInt(-1), x=i%(t.cells+1), z=i/(t.cells+1);
        if (h<0 || h>1600 || (h && (!x || !z || x==t.cells || z==t.cells))) return false;
        t.heights.append(h);
    }
    for (auto v : colors) {
        int c=v.toInt(-1);
        if (c<0 || c>=materials().size()) return false;
        t.paint.append(c);
    }
    t.rebuild();
    result=std::move(t);
    return true;
}
QByteArray Terrain::packed() const {
    QByteArray result;
    QDataStream out(&result,QIODevice::WriteOnly);
    out.setByteOrder(QDataStream::LittleEndian);
    for (auto h : heights) out<<h;
    for (const auto &chunk : chunks) for (const auto &face : chunk) out<<face.color;
    return result;
}

QVector<pico_studio::v3::Face> Terrain::faces() const {
    QVector<pico_studio::v3::Face> result;
    result.reserve(2*cells*cells);
    for (const auto &chunk : chunks) result += chunk;
    return result;
}

QTransform Object::terrainTransform() const {
    QTransform t;
    t.translate(position.x(),position.y());
    t.rotate(angle);
    return t.scale(scale[0],scale[2]);
}

bool Scene::hasTerrain() const {
    return std::any_of(objects.cbegin(),objects.cend(),[](const Object &obj){ return bool(obj.terrain); });
}

double Scene::ground(QPointF p) const {
    double top=0;
    for (const auto &o : objects) {
        if (!o.terrain) continue;
        const auto local=o.terrainTransform().inverted().map(p);
        if (std::abs(local.x())<=o.terrain->width*.5 && std::abs(local.y())<=o.terrain->depth*.5)
            top=std::max(top,o.height+o.terrain->height(local)*o.scale[1]);
    }
    return top;
}

QVector3D Scene::normal(QPointF p) const {
    const QPointF dx(.01,0), dz(0,.01);
    return QVector3D(ground(p-dx)-ground(p+dx),.02f,ground(p-dz)-ground(p+dz)).normalized();
}

std::optional<QVector3D> Scene::intersectGround(QVector3D origin, QVector3D direction, float nearDepth) const {
    float depth=INFINITY;
    for (const auto &o : objects) {
        if (!o.terrain || o.editor->hidden) continue;
        const auto inverse=o.terrainTransform().inverted();
        auto local=[&](QVector3D p) {
            auto xz=inverse.map(QPointF(p.x(),p.z()));
            return QVector3D(xz.x(),(p.y()-o.height)/o.scale[1],xz.y());
        };
        auto from=local(origin);
        auto ray=local(origin+direction)-from;
        if (auto hit=o.terrain->intersect(from,ray,nearDepth))
            depth=qMin(depth,QVector3D::dotProduct(*hit-from,ray)/ray.lengthSquared());
    }
    if (!std::isfinite(depth)) return {};
    return origin+direction*depth;
}

QJsonArray Object::terrainGrid() const {
    return {terrain->cells,terrain->width*scale[0],terrain->depth*scale[2],Terrain::chunkCells,scale[1]};
}

QByteArray Object::terrainGridKey() const {
    return QCryptographicHash::hash(QJsonDocument(terrainGrid()).toJson(QJsonDocument::Compact)
                                    + terrain->packed(),QCryptographicHash::Sha256);
}
