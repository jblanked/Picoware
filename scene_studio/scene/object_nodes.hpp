#pragma once
#include "document.hpp"
#include <QWidget>
#include <functional>

class QBoxLayout;
class QCheckBox;
class QComboBox;
class QLineEdit;
class QPushButton;
class QLabel;
class QMenu;
class QScrollArea;
namespace studio_nodes { class Canvas; struct Preset; }

QString itemWarning(const Scene &scene,const QJsonArray &rules,bool standalone);

// One prop owns one event. The graph and the inspector edit that same record.
class ObjectNodes final : public QWidget {
  public:
    explicit ObjectNodes(const Scene &scene);
    void updateLinks();
    QList<studio_nodes::Preset> libraryEntries() const;
    bool useOnProp(const studio_nodes::Preset &preset);
    static bool removePreset(QWidget *parent,const QString &name);
    bool setTarget(int index, const QString &manifest);
    void finishEdit();
    std::function<void(int,const ObjectEvent &,bool,bool)> commit;
    std::function<void(int)> selectObject;
    std::function<QString()> checkRules;
    std::function<void()> frameObject;

  private:
    const Scene &scene;
    int index=-1;
    std::weak_ptr<Object::EditorState> target;
    QString manifest;
    ObjectEvent event, copied;
    QString copiedProject;
    bool loading=false;
    QLineEdit *typing=nullptr;
    QComboBox *when, *need, *give, *dest;
    QLineEdit *prompt, *message, *otherwise;
    QCheckBox *once, *remove, *finish, *sound;
    QPushButton *copy, *paste, *related, *savePreset;
    int linkedIndex=-1;
    QLabel *summary;
    QBoxLayout *body, *commands, *footer;
    QScrollArea *properties;
    class QFormLayout *form;
    studio_nodes::Canvas *canvas;
    QMenu *menu;
    void resizeEvent(QResizeEvent *) override;
    void showEvent(QShowEvent *) override;
    void populate();
    void updateState();
    void refreshGraph(bool reset=false);
    void chooseNode(int node,QPoint where);
    void editValue(int node,const QString &text);
    void removeSelected();
    void save(QLineEdit *field=nullptr,bool rename=false);
    void replace(ObjectEvent next,bool rename=false);
    void choosePreset();
    void saveGroup();
};
