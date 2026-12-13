#pragma once
#include <QString>
#include <QList>
#include <memory>

struct GpuDevice {
    QString id, name;
};

// A dedicated offscreen context can target a different adapter from the desktop.
class DeviceContext {
public:
    static QList<GpuDevice> available();
    static std::unique_ptr<DeviceContext> create(const QString &id);
    ~DeviceContext();
    bool makeCurrent();
    void doneCurrent();

private:
    DeviceContext() = default;
    void *display = nullptr;
    void *context = nullptr;
    unsigned previousApi = 0;
};
