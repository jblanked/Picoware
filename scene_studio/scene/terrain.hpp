#pragma once
#include "scene_mesh.hpp"
#include <QJsonObject>
#include <QPointF>
#include <QVector>
#include <QVector3D>
#include <optional>

// Samples are shared by all adjacent cells. The outer ring joins the flat ground.
struct Terrain {
    enum Brush { Off, Raise, Lower, Smooth, Flatten, Paint, Stamp };
    static constexpr int chunkCells = 8;
    static QStringList presets();
    static QStringList materials();
    int cells = 16, width = 64, depth = 64, elevation = 6, roughness = 45, frequency = 3, water = 0;
    int seed = 42, preset = 0;
    QVector<quint16> heights; // centimetres, (cells + 1) squared
    QVector<quint8> paint; // one override per cell, zero for automatic coloring
    QVector<QVector<pico_studio::v3::Face>> chunks;
    QVector<pico_studio::v3::Face> faces() const;
    bool active() const { return !heights.isEmpty(); }
    int index(int x, int z) const { return z * (cells + 1) + x; }
    float y(int x, int z) const { return heights[index(x,z)] * .01f; }
    float height(QPointF p) const;
    QVector3D normal(QPointF p) const;
    std::optional<QVector3D> intersect(QVector3D origin, QVector3D direction, float nearDepth) const;
    void generate();
    bool sculpt(QPointF p, Brush tool, double radius, double strength, double target, int material, double sx=1, double sz=1);
    void rebuild();
    QJsonObject json() const;
    static bool read(const QJsonObject &obj, Terrain &result);
    QByteArray packed() const;
};
