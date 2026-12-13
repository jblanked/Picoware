#ifdef STUDIO_EGL
#define GL_GLEXT_PROTOTYPES
#endif
#include "gpu_raster.hpp"
#include <QCoreApplication>
#include <QFile>
#include <QSettings>
#include <cstring>
#include <algorithm>

namespace {
constexpr int tileSize = 8;

// Qt can render other windows on the same thread. Restore their context
// when leaving the offscreen pass, including on an allocation failure.
class RestoreContext {
    QOpenGLContext *previous = QOpenGLContext::currentContext();
    QSurface *surface = previous ? previous->surface() : nullptr;
    DeviceContext *bound = nullptr;
public:
    bool bind(DeviceContext *device) {
        if (previous) previous->doneCurrent();
        if (!device->makeCurrent()) return false;
        bound = device;
        return true;
    }
    ~RestoreContext() {
        if (bound) bound->doneCurrent();
        auto *current = QOpenGLContext::currentContext();
        if (previous && (current != previous || previous->surface() != surface))
            previous->makeCurrent(surface);
        else if (!previous && current)
            current->doneCurrent();
    }
};
bool &preference() {
    static bool gpu = QSettings("PicoGameEngine", "SceneStudio").value("display/gpu", false).toBool();
    return gpu;
}
}
GpuRaster &GpuRaster::instance() {
    // Destroy the context and its resources while the platform integration is alive.
    struct Owner : QObject {
        std::unique_ptr<GpuRaster> raster;
        QString id;
        using QObject::QObject;
    };
    static auto *owner = new Owner(QCoreApplication::instance());
    const QString id = deviceId();
    if (!owner->raster || owner->id != id) {
        owner->raster = std::make_unique<GpuRaster>();
        owner->id = id;
    }
    return *owner->raster;
}
namespace {
QString &preferredDevice() {
    static QString id = QSettings("PicoGameEngine", "SceneStudio").value("display/device").toString();
    return id;
}
}
QString GpuRaster::deviceId() { return preferredDevice(); }
void GpuRaster::setDeviceId(const QString &id) {
    preferredDevice() = id;
    QSettings("PicoGameEngine", "SceneStudio").setValue("display/device", id);
}
bool GpuRaster::enabled() {
#ifdef Q_OS_MACOS
    return false; // The compute shader needs OpenGL 4.3.
#else
    return preference();
#endif
}
void GpuRaster::setEnabled(bool value) {
    preference() = value;
    QSettings("PicoGameEngine", "SceneStudio").setValue("display/gpu", value);
    if (value) instance().failure.clear(); // Allow a retry after a transient allocation failure.
}
QString GpuRaster::status() const {
    if (!enabled()) return QStringLiteral("Active renderer: CPU");
    if (!failure.isEmpty()) return QStringLiteral("Active renderer: CPU (%1)").arg(failure);
    return driver.isEmpty() ? QStringLiteral("OpenGL initializes on the first 3D frame") :
                              QStringLiteral("Active renderer: OpenGL · %1").arg(driver);
}
bool GpuRaster::fail(const QString &reason) {
    failure = reason;
    return false;
}
bool GpuRaster::initialize() {
#ifdef Q_OS_MACOS
    return fail("OpenGL 4.3 unavailable");
#else
    RestoreContext restore;
    if (!deviceId().isEmpty()) {
        // Probe before opening a long-lived context. EGL shares displays per device.
        const auto adapters = DeviceContext::available();
        if (!device && std::any_of(adapters.begin(), adapters.end(), [](const GpuDevice &gpu) {
                return gpu.id == deviceId();
            })) device = DeviceContext::create(deviceId());
        if (!device || !restore.bind(device.get()))
            return fail("selected GPU unavailable, choose Automatic in Display settings");
    } else {
        if (!context.isValid()) {
            QSurfaceFormat fmt;
            fmt.setRenderableType(QSurfaceFormat::OpenGL);
            fmt.setVersion(4, 3);
            fmt.setProfile(QSurfaceFormat::CoreProfile);
            context.setFormat(fmt);
            if (!context.create()) return fail("OpenGL 4.3 unavailable");
            surface.setFormat(context.format());
            surface.create();
        }
        if (context.isOpenGLES() || context.format().version() < qMakePair(4, 3) ||
            !surface.isValid() || !context.makeCurrent(&surface)) return fail("OpenGL 4.3 unavailable");
#ifndef STUDIO_EGL
        initializeOpenGLFunctions();
#endif
    }
    QFile source(":/scene/raster.comp");
    if (!source.open(QIODevice::ReadOnly)) return fail("raster shader unavailable");
    const QByteArray code = source.readAll();
    const char *ptr = code.constData();
    const GLuint shader = glCreateShader(GL_COMPUTE_SHADER);
    glShaderSource(shader, 1, &ptr, nullptr);
    glCompileShader(shader);
    const GLuint candidate = glCreateProgram();
    glAttachShader(candidate, shader);
    glLinkProgram(candidate);
    GLint linked = 0;
    glGetProgramiv(candidate, GL_LINK_STATUS, &linked);
    if (!linked) {
        char log[2048]{};
        glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
        qWarning("Scene raster shader: %s", log);
        glDeleteProgram(candidate);
    }
    glDeleteShader(shader);
    if (!linked) return fail("OpenGL shader initialization failed");
    program = candidate;
    driver = QString::fromLatin1(reinterpret_cast<const char *>(glGetString(GL_RENDERER)));
    glGetInteger64v(GL_MAX_SHADER_STORAGE_BLOCK_SIZE, &bufferLimit);
    glGenBuffers(buffers.size(), buffers.data());
    return true;
#endif
}
bool GpuRaster::begin(QSize frameSize) {
    if (!failure.isEmpty()) return false;
    if (!program && !initialize()) return false;
    size = frameSize;
    columns = (size.width() + tileSize - 1) / tileSize;
    tiles.resize(columns * ((size.height() + tileSize - 1) / tileSize));
    for (auto &tile : tiles) tile.clear();
    triangles.clear();
    pixels.clear();
    textures.clear();
    entries = 0;
    return true;
}
void GpuRaster::append(const Triangle &triangle, int left, int top, int right, int bottom) {
    if (!failure.isEmpty() || left >= right || top >= bottom) return;
    const int first = left / tileSize, last = (right - 1) / tileSize;
    entries += qsizetype(last - first + 1) * ((bottom - 1) / tileSize - top / tileSize + 1);
    if (entries * qint64(sizeof(quint32)) > bufferLimit ||
        (triangles.size() + 1) * qint64(sizeof(Triangle)) > bufferLimit) {
        fail("scene exceeds the OpenGL buffer limit");
        return;
    }
    for (int y = top / tileSize; y <= (bottom - 1) / tileSize; ++y)
        for (int x = first; x <= last; ++x)
            tiles[y * columns + x].append(triangles.size());
    triangles.append(triangle);
}
int GpuRaster::textureOffset(const quint16 *mesh, const quint8 *sprite, int width, int height) {
    if ((!mesh && !sprite) || !failure.isEmpty()) return -1;
    const void *key = mesh ? static_cast<const void *>(mesh) : sprite;
    const auto found = textures.constFind(key);
    if (found != textures.cend()) return found.value();
    const int base = pixels.size(), count = width * height;
    if ((qint64(base) + count) * 4 > bufferLimit) {
        fail("textures exceed the OpenGL buffer limit");
        return -1;
    }
    textures.insert(key, base);
    pixels.resize(base + count);
    for (int i = 0; i < count; ++i) {
        if (mesh) {
            const quint16 v = mesh[i];
            pixels[base+i] = qRgb((v >> 11)*255/31, ((v>>5)&63)*255/63, (v&31)*255/31);
        } else {
            const quint8 v = sprite[i];
            pixels[base+i] = (sprite[count+i/8] & (128 >> (i%8))) ?
                qRgb((v>>5)*255/7, ((v>>2)&7)*255/7, (v&3)*85) : 0;
        }
    }
    return base;
}

bool GpuRaster::finish(QImage &image, QVector<int> &ids, QVector<float> &depths, bool orthographic) {
#ifdef Q_OS_MACOS
    return false;
#else
    static_assert(sizeof(Triangle) == 160);
    const qsizetype plane = ids.size() * 4;
    if (!failure.isEmpty()) return false;
    if (plane * 3 > bufferLimit) return fail("frame exceeds the OpenGL buffer limit");
    RestoreContext restore;
    if (!(device ? restore.bind(device.get()) : context.makeCurrent(&surface))) return fail("OpenGL context unavailable");
    offsets.clear(); indices.clear();
    offsets.reserve(tiles.size()+1); indices.reserve(entries);
    for (const auto &tile : std::as_const(tiles)) {
        offsets.append(indices.size());
        indices.append(tile);
    }
    offsets.append(indices.size());
    auto upload = [&](int binding, const void *data, qsizetype bytes) {
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, binding, buffers[binding]);
        glBufferData(GL_SHADER_STORAGE_BUFFER, std::max<qsizetype>(bytes, 4), bytes ? data : nullptr, GL_STREAM_DRAW);
    };
    upload(0, triangles.constData(), triangles.size()*sizeof(Triangle));
    upload(1, offsets.constData(), offsets.size()*4);
    upload(2, indices.constData(), indices.size()*4);
    upload(3, pixels.constData(), pixels.size()*4);
    upload(4, nullptr, plane*3);
    glBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, plane, image.constBits());
    glBufferSubData(GL_SHADER_STORAGE_BUFFER, plane*2, plane, depths.constData());
    if (glGetError() != GL_NO_ERROR) return fail("OpenGL buffer upload failed");
    glUseProgram(program);
    glUniform2i(0, size.width(), size.height());
    glUniform1i(1, orthographic);
    glDispatchCompute(columns, (size.height()+tileSize-1)/tileSize, 1);
    glMemoryBarrier(GL_BUFFER_UPDATE_BARRIER_BIT);
    const auto *out = static_cast<const char *>(glMapBufferRange(GL_SHADER_STORAGE_BUFFER, 0, plane*3, GL_MAP_READ_BIT));
    if (!out) {
        glGetError();
        return fail("OpenGL frame readback failed");
    }
    std::memcpy(image.bits(), out, plane);
    std::memcpy(ids.data(), out+plane, plane);
    std::memcpy(depths.data(), out+plane*2, plane);
    if (!glUnmapBuffer(GL_SHADER_STORAGE_BUFFER)) return fail("OpenGL frame data lost");
    return true;
#endif
}
