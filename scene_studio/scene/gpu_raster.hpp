#pragma once
#include <QHash>
#include <QImage>
#include <QOffscreenSurface>
#include <QOpenGLContext>
#include <QOpenGLExtraFunctions>
#include <array>
#include "gpu_device.hpp"

// One GUI-thread context serves all desktop 3D panes, including detached Play.
class GpuRaster
#ifndef STUDIO_EGL
    : private QOpenGLExtraFunctions
#endif
{
public:
    static GpuRaster &instance();
    static bool enabled();
    static QString deviceId();
    static void setDeviceId(const QString &id);
    static void setEnabled(bool value);
    QString status() const;
    bool begin(QSize size);

    // std430 layout shared with raster.comp. Bounds use exclusive right/bottom.
    struct alignas(32) Triangle {
        std::array<double, 4> screen, basis;
        std::array<float, 4> depth, uv01, uv2;
        std::array<qint32, 4> material, texture, bounds;
    };
    void append(const Triangle &triangle, int left, int top, int right, int bottom);
    int textureOffset(const quint16 *mesh, const quint8 *sprite, int width, int height);
    bool finish(QImage &image, QVector<int> &ids, QVector<float> &depths, bool orthographic);

private:
    bool initialize();
    bool fail(const QString &reason);
    QOffscreenSurface surface;
    QOpenGLContext context;
    std::unique_ptr<DeviceContext> device;
    GLuint program = 0;
    std::array<GLuint, 5> buffers{};
    GLint64 bufferLimit = 0;
    QString driver, failure;
    QSize size;
    int columns = 0;
    QVector<Triangle> triangles;
    QVector<QVector<quint32>> tiles;
    QVector<quint32> pixels, offsets, indices;
    QHash<const void *, int> textures;
    qsizetype entries = 0;
};
