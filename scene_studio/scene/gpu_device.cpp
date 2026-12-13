#include "gpu_device.hpp"
#include <QFileInfo>
#include <QOpenGLContext>
#include <QSurface>

#ifdef STUDIO_EGL
#include <EGL/egl.h>
#include <EGL/eglext.h>

namespace {
struct Adapter {
    EGLDeviceEXT handle;
    QString id;
};

QList<Adapter> enumerateAdapters() {
    auto query = reinterpret_cast<PFNEGLQUERYDEVICESEXTPROC>(eglGetProcAddress("eglQueryDevicesEXT"));
    auto info = reinterpret_cast<PFNEGLQUERYDEVICESTRINGEXTPROC>(eglGetProcAddress("eglQueryDeviceStringEXT"));
    auto binary = reinterpret_cast<PFNEGLQUERYDEVICEBINARYEXTPROC>(eglGetProcAddress("eglQueryDeviceBinaryEXT"));
    EGLint count = 0;
    if (!query || !info || !query(0, nullptr, &count) || count <= 0) return {};
    QList<EGLDeviceEXT> devices(count);
    if (!query(count, devices.data(), &count)) return {};
    QList<Adapter> result;
    for (int i = 0; i < count; ++i) {
        const auto device = devices[i];
        const QByteArray extensions(info(device, EGL_EXTENSIONS));
        if (extensions.contains("EGL_MESA_device_software")) continue;
        QString id;
        if (binary && extensions.contains("EGL_EXT_device_persistent_id")) {
            char uuid[16];
            EGLint length = 0;
            if (binary(device, EGL_DEVICE_UUID_EXT, sizeof(uuid), uuid, &length) && length == sizeof(uuid))
                id = QString::fromLatin1(QByteArray(uuid, length).toHex());
        }
        // Render node numbers and enumeration order can change across reboots.
        if (id.isEmpty() && extensions.contains("EGL_EXT_device_drm")) {
            const QString node = QFileInfo(QString::fromLocal8Bit(info(device, EGL_DRM_DEVICE_FILE_EXT))).fileName();
            if (!node.isEmpty()) id = QFileInfo("/sys/class/drm/" + node + "/device").canonicalFilePath();
        }
        if (!id.isEmpty()) result.append({device, id});
    }
    return result;
}

const QList<Adapter> &adapters() {
    static const auto list = enumerateAdapters();
    return list;
}
}

std::unique_ptr<DeviceContext> DeviceContext::create(const QString &id) {
    auto platform = reinterpret_cast<PFNEGLGETPLATFORMDISPLAYEXTPROC>(eglGetProcAddress("eglGetPlatformDisplayEXT"));
    if (!platform) return {};
    for (const auto &adapter : adapters()) {
        if (adapter.id != id) continue;
        auto display = platform(EGL_PLATFORM_DEVICE_EXT, adapter.handle, nullptr);
        if (!display || !eglInitialize(display, nullptr, nullptr)) continue;
        std::unique_ptr<DeviceContext> result(new DeviceContext);
        result->display = display;
        const auto oldApi = eglQueryAPI();
        if (!eglBindAPI(EGL_OPENGL_API)) continue;
        const EGLint configAttrs[] = {EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_BIT, EGL_NONE};
        EGLConfig config;
        EGLint count = 0;
        if (eglChooseConfig(display, configAttrs, &config, 1, &count) && count) {
            const EGLint attrs[] = {EGL_CONTEXT_MAJOR_VERSION, 4, EGL_CONTEXT_MINOR_VERSION, 3,
                                    EGL_CONTEXT_OPENGL_PROFILE_MASK, EGL_CONTEXT_OPENGL_CORE_PROFILE_BIT, EGL_NONE};
            result->context = eglCreateContext(display, config, EGL_NO_CONTEXT, attrs);
        }
        eglBindAPI(oldApi);
        if (result->context) return result;
    }
    return {};
}

DeviceContext::~DeviceContext() {
    if (context) eglDestroyContext(display, context);
    if (display) eglTerminate(display);
}

bool DeviceContext::makeCurrent() {
    previousApi = eglQueryAPI();
    if (!eglBindAPI(EGL_OPENGL_API)) return false;
    if (eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, context)) return true;
    eglBindAPI(previousApi);
    return false;
}
void DeviceContext::doneCurrent() {
    eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    eglBindAPI(previousApi);
}

static QList<GpuDevice> probeDevices() {
    auto *previous = QOpenGLContext::currentContext();
    auto *surface = previous ? previous->surface() : nullptr;
    if (previous) previous->doneCurrent();
    QList<GpuDevice> result;
    for (const auto &adapter : adapters()) {
        auto probe = DeviceContext::create(adapter.id);
        if (!probe || !probe->makeCurrent()) continue;
        const auto *renderer = reinterpret_cast<const char *>(glGetString(GL_RENDERER));
        const QString name = QString::fromLatin1(renderer).section('/', 0, 0);
        probe->doneCurrent();
        if (!name.isEmpty()) result.append({adapter.id, name});
    }
    if (previous) previous->makeCurrent(surface);
    return result;
}
QList<GpuDevice> DeviceContext::available() {
    static const auto devices = probeDevices();
    return devices;
}
#else
QList<GpuDevice> DeviceContext::available() { return {}; }
std::unique_ptr<DeviceContext> DeviceContext::create(const QString &) { return {}; }
DeviceContext::~DeviceContext() = default;
bool DeviceContext::makeCurrent() { return false; }
void DeviceContext::doneCurrent() {}
#endif
