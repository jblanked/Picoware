#pragma once
#include "events.hpp"
#include "gameplay.hpp"
#include <QJsonValue>
#include <QTreeWidget>
#include <functional>

class QLabel;
class QLineEdit;
class QToolButton;
class QHBoxLayout;

namespace studio_nodes {

struct Preset {
    QString name, category, description;
    QJsonValue data;
    bool available=true;
    bool destination=false;
    bool object() const { return data.isObject(); }
    bool saved() const { return category=="My Presets"; }
    QString key() const { return QString(object() ? "object/" : "scene/")+(saved() ? "saved/" : "builtin/")+name; }
};

QList<Preset> objectPresets();
QList<Preset> scenePresets(GameKind kind);
bool builtinName(const QString &name,bool object);
bool chooseEvent(QWidget *parent,const Preset &preset,const QString &manifest,ObjectEvent &next);

class GroupLibrary final : public QTreeWidget {
  public:
    Qt::DropActions supportedDropActions() const override { return Qt::CopyAction; }
};

// Both views use the same preferences, with separate identities for props and rules.
// The game receives only ordinary events and rule rows.
class PresetBrowser final : public QWidget {
  public:
    PresetBrowser();
    void setEntries(QList<Preset> entries);
    void resetFilter();
    void used(const Preset &preset);
    void forget(const Preset &preset);
    const Preset *entry(const QTreeWidgetItem *item) const;
    const Preset *current() const { return entry(list->currentItem()); }
    GroupLibrary *list=new GroupLibrary;
    QLineEdit *search;
    QHBoxLayout *buttons;
    std::function<void(const Preset *)> selectionChanged;

  private:
    QSet<QString> expanded;
    QList<Preset> entries;
    QStringList favorites,recent;
    QToolButton *star;
    QLabel *empty;
    void refresh();
    void updateSelection();
    void savePreferences();
    void loadPreferences();
};
}
