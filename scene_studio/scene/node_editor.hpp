#pragma once
#include "flow_editor.hpp"
#include <QJsonArray>
#include <QWidget>
#include <functional>

struct Scene;
struct ObjectEvent;

// The panel owns its working graph. Only validated edits enter scene history.
class NodeEditor : public QWidget {
  public:
    static NodeEditor *create(const Scene &scene);
    virtual void target(int index, const QString &name, const QString &manifest, bool reveal=false) = 0;
    virtual void showLibrary() = 0;
    FlowEditor *flowEditor = nullptr;
    virtual void showFlow() = 0;
    virtual void showSceneRules() = 0;
    virtual void refreshObjects() = 0;
    virtual void reload() = 0;
    virtual void sync() = 0;
    virtual bool pending() const = 0;
    virtual bool apply() = 0;
    std::function<void(const QJsonArray &, const QJsonArray &)> commit;
    std::function<void()> pendingChanged;
    std::function<void(int,const ObjectEvent &,bool,bool)> commitObject;
    std::function<void()> frameTarget;
    std::function<void(int)> selectObject;
};
