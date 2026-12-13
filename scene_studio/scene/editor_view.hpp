#pragma once
#include "document.hpp"
#include "play_geometry.hpp"
#include <QBitArray>
#include "scene_shadows.hpp"
#include <QImage>
#include <QLineF>
#include <QSet>

#include "viewport_shading.hpp"

class GpuRaster;
struct ArenaRound;

struct EditorCamera {
    QVector3D eye, right, up, forward;
    QSize size;
    float span; // Vertical span at the orbit pivot (orthographic), or depth multiplier (perspective).
    bool orthographic;
    float nearDepth = .05f;
    QVector3D toView(QVector3D point) const;
    QPointF project(QVector3D view) const;
    float unitsPerPixel(float depth) const;
    QVector3D offsetAt(QPointF pixel, float depth) const;
};

class EditorView : public pico_studio::ShadowLevel {
  public:
    using ShadowLevel::ShadowLevel;
    void update(Game *game) override;
    QSet<int> hiddenObjects;
    void invalidateShadows() { shadowsDirty = true; }
    void drawScene(Game &game, const Scene &scene, const Library &library, const EditorCamera &camera,
                   const QSet<int> &selected, bool playing, bool gridVisible,
                   ViewportShading shading = ViewportShading::Textured);
    const QImage &image() const { return color; }
    void drawArena(const ArenaRound &round, const Library &library);
    // A separate raster surface for the authored X/Z layout keeps the 3D pick buffer intact.
    void beginLayout(const EditorCamera &view, ViewportShading mode);
    void beginAsset(const EditorCamera &view, ViewportShading mode, float gridUnit);
    void assetFace(int id, QVector3D a, QVector3D b, QVector3D c, const float *uv,
                   quint16 color, const QImage &texture, bool selected);
    void layoutMesh(int index, const Object &object, const Asset &asset, bool selected);
    void finishWireframe(const QColor &ink = QColor("#b1c9cd"));
    int pick(QPoint pixel) const;
    float depthAt(QPoint pixel) const;

  private:
    struct Vertex {
        QVector3D view;
        QPointF uv;
    };
    struct Surface {
        QRgb tint = qRgb(255, 255, 255);
        const quint16 *texture = nullptr;
        quint16 width = 0, height = 0;
        const quint8 *sprite = nullptr;
        int object = -1;
        bool shadow = false;
        bool receiverShadow = false;
        bool selected = false;
    };
    struct FaceEdges { bool ab = true, bc = true, ca = true; };
    void triangle(Vertex a, Vertex b, Vertex c, const Surface &surface) const;
    void wireEdge(QPointF a, QPointF b, bool selected) const;
    void raster(Vertex a, Vertex b, Vertex c, const Surface &surface, FaceEdges edges) const;
    void paint(Game *game, Polygon &poly) const override;
    bool roadTriangle(Game *game, const Sprite3D &mesh, int index, Triangle3D &face) const override;
    void grid(bool visible);
    void drawFace(QVector3D a, QVector3D b, QVector3D c, const float *uv, quint16 color, Surface &surface);
    void mesh(int index, const Sprite3D &sprite);
    void billboard(int index, const Object &object, const Asset &asset);
    void prepareRoomShadows(const Scene &scene, const Library &library);
    bool shadowsDirty = true;
    bool useRoomShadows = false;
    QVector<ShadowPatch> roomShadows;
    mutable QBitArray shadedPixels;
    EditorCamera camera;
    QSet<int> selection;
    GpuRaster *gpuFrame = nullptr;
    bool playCamera = false;
    ViewportShading shading = ViewportShading::Textured;
    mutable QVector<QLineF> wireLines, selectedLines;
    mutable QImage color;
    mutable QVector<float> depths;
    mutable QVector<int> ids;
};
