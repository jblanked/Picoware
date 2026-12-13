#include "node_editor.hpp"
#include "event_dialog.hpp"
#include "node_graph.hpp"
#include "object_nodes.hpp"
#include <QStackedWidget>
#include <QTabBar>
#include "document.hpp"
#include <QComboBox>
#include <QResizeEvent>
#include <QTabWidget>
#include <QAction>
#include <QFormLayout>
#include <QInputDialog>
#include <QDialogButtonBox>
#include <QSpinBox>
#include <QScrollArea>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QShortcut>
#include <QToolButton>
#include <QVBoxLayout>
#include <algorithm>
#include <functional>
#include <utility>

#include "node_canvas.hpp"

namespace {
using namespace studio_nodes;

QPushButton *button(QString label, QBoxLayout *row, std::function<void()> fn) {
    auto *b=new QPushButton(label);
    b->setAutoDefault(false);
    row->addWidget(b);
    QObject::connect(b,&QPushButton::clicked,b,fn);
    return b;
}

class NodeWorkspace final : public NodeEditor {
    const Scene &scene;
    GameKind kind = GameKind::Room;
    QJsonArray initial, sourceRules, sourceLayout;
    QHBoxLayout *bar = new QHBoxLayout;
    QBoxLayout *bottom = new QHBoxLayout;
    QList<QToolButton *> tools;
    QToolButton *more = new QToolButton;
    QMenu *menu = new QMenu(this);
    QTabWidget *side = new QTabWidget;
    QBoxLayout *body = new QHBoxLayout;
    QPushButton *applyButton, *revertButton;
    QTabBar *scope = new QTabBar;
    QWidget *switcher = new QWidget;
    QStackedWidget *pages = new QStackedWidget;
    ObjectNodes *object;
    QPushButton *frameObject;
    bool dirty = false;
    bool editingArgument=false;
    bool standalone=true;
    Canvas *canvas = new Canvas;
    QLabel *status = new QLabel;
    PresetBrowser *presets=new PresetBrowser;
    QSettings settings{"PicoGameEngine","SceneStudio"};
    QJsonObject groups;
    static constexpr auto libraryKey="gameplay/nodeGroups";

    void refreshLibrary() {
        auto entries=scenePresets(kind);
        for (auto it=groups.begin();it!=groups.end();++it) {
            const auto part=decode(it.value().toArray());
            QJsonArray rows;
            const bool available=!part.isEmpty() && compile(part,kind,rows).isEmpty();
            entries.append({it.key(),"My Presets",available ? "Insert an independent copy of this group." :
                            "This group cannot run in the current game.",it.value(),available});
        }
        if (kind!=GameKind::Tiles) entries.append(object->libraryEntries());
        presets->setEntries(entries);
    }

    void insertGroup(const Preset *preset,bool configure=false) {
        if (!preset || !preset->available) return;
        if (preset->object()) {
            const auto copy=*preset;
            if (object->useOnProp(copy)) {
                presets->used(copy);
                scope->setCurrentIndex(1);
            }
            return;
        }
        auto part=decode(preset->data.toArray());
        if (configure && !configureGroup(*preset,part)) return;
        canvas->append(part,preset->name);
        presets->used(*preset);
    }

    bool configureGroup(const Preset &preset,Graph &part) {
        QDialog dialog(this);
        dialog.setWindowTitle("Configure · "+preset.name);
        auto *layout=new QVBoxLayout(&dialog);
        auto *hint=new QLabel(preset.description);
        hint->setWordWrap(true);
        layout->addWidget(hint);
        auto *scroll=new QScrollArea;
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->setWidgetResizable(true);
        auto *fields=new QWidget;
        auto *form=new QFormLayout(fields);
        form->setContentsMargins(0,0,0,0);
        scroll->setWidget(fields);
        layout->addWidget(scroll);
        auto usesItem=[](const QString &op){return op=="has" || op=="lacks" || op=="give" || op=="take";};
        for (auto &node:part) {
            if (!node.takesValue()) continue;
            const auto label=caption(node.op);
            if (node.op=="score" || node.op=="shield" || node.op=="heal") {
                auto *number=new QSpinBox;
                if (node.op=="heal") number->setRange(1,50);
                else number->setRange(0,400);
                number->setValue(node.value.toInt());
                form->addRow(label,number);
                connect(number,&QSpinBox::valueChanged,&dialog,[&node](int v){node.value=QString::number(v);});
            } else if (usesItem(node.op)) {
                auto *item=new QComboBox;
                itemChoices(*item,scene,node.value);
                for (const auto &other:std::as_const(canvas->graph)) {
                    if (usesItem(other.op) && item->findText(other.value)<0) item->addItem(other.value);
                }
                form->addRow(label,item);
                connect(item,&QComboBox::currentTextChanged,&dialog,[&node](const QString &text){node.value=text.trimmed();});
            } else {
                auto *value=new QLineEdit(node.value);
                value->setMaxLength(36);
                form->addRow(label,value);
                connect(value,&QLineEdit::textChanged,&dialog,[&node](const QString &text){node.value=text.trimmed();});
            }
        }
        auto *buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);
        buttons->button(QDialogButtonBox::Ok)->setText("Insert Group");
        layout->addWidget(buttons);
        connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
        connect(buttons,&QDialogButtonBox::accepted,&dialog,[&]{
            QJsonArray rows;
            const auto issue=compile(part,kind,rows);
            if (issue.isEmpty()) dialog.accept();
            else hint->setText(issue);
        });
        dialog.resize(400,qBound(170,form->sizeHint().height()+120,480));
        return dialog.exec()==QDialog::Accepted;
    }

    void saveGroup() {
        const auto part=selectedRules(canvas->graph,canvas->selected);
        QJsonArray rows;
        if (part.isEmpty()) {status->setText("Select a connected rule to save.");return;}
        auto issue=compile(part,kind,rows);
        if (!issue.isEmpty()) {status->setText(issue);return;}
        bool ok=false;
        auto name=QInputDialog::getText(this,"Save Group","Name for this local group",QLineEdit::Normal,{},&ok).trimmed();
        if (!ok || name.isEmpty()) return;
        if (name.size()>48 || builtinName(name,false)) {
            status->setText("Choose a unique name of up to 48 characters."); return;
        }
        if (groups.contains(name) && QMessageBox::question(this,"Save Group","Replace the saved group “"+name+"”?")!=QMessageBox::Yes) return;
        auto next=groups;
        next.insert(name,encode(part));
        store(next);
    }
    void removeGroup() {
        const auto *item=presets->current();
        if (!item || !item->saved()) return;
        const auto name=item->name;
        if (item->object()) {
            if (ObjectNodes::removePreset(this,name)) {
                presets->forget(*item);
                refreshLibrary();
            }
            return;
        }
        if (QMessageBox::question(this,"Remove Group","Remove “"+name+"” from this computer? Existing copies will stay in their scenes.")!=QMessageBox::Yes) return;
        auto next=groups;
        next.remove(name);
        const auto removed=*item;
        store(next);
        if (!groups.contains(name)) presets->forget(removed);
    }
    void store(const QJsonObject &next) {
        settings.setValue(libraryKey,QJsonDocument(next).toJson(QJsonDocument::Compact));
        settings.sync();
        if (settings.status()!=QSettings::NoError) {status->setText("Cannot save the node library.");return;}
        groups=next;
        refreshLibrary();
        presets->resetFilter();
        status->setText("Local library updated. Existing copies are unchanged.");
    }
    const QJsonArray &rules() const { return scene.tiles ? scene.tiles->rules : scene.rules; }

    QString checkRules() const {
        QJsonArray rows;
        auto issue=compile(canvas->graph,kind,rows);
        if (issue.isEmpty()) issue=itemWarning(scene,rows,standalone);
        return issue.isEmpty() ? QString("Rules checked · %1").arg(rows.size()) : issue;
    }

    void describeRules() {
        const auto &graph=canvas->graph;
        QJsonArray rows;
        const auto issue=compile(graph,kind,rows);
        QString text;
        if (!issue.isEmpty()) text=issue;
        else if (graph.isEmpty()) text="Add a rule or drag in a library group.";
        else {
            const auto &selected=canvas->selected;
            for (int i=0;i<graph.size();++i) {
                const auto &n=graph[i];
                if (n.type!=Action) continue;
                const auto &source=graph[n.input];
                const int trigger=source.type==Trigger ? n.input : source.input;
                if (!selected.isEmpty() && !selected.contains(i) &&
                    !selected.contains(n.input) && !selected.contains(trigger)) continue;
                auto label=[](const Node &node) {
                    if (node.op=="message" || node.op=="finish")
                        return caption(node.op)+" “"+node.value+"”";
                    return caption(node.op)+(node.takesValue() ? " "+node.value : QString());
                };
                text=caption(graph[trigger].op)+"  →  ";
                if (source.type==Condition && source.op!="always") text+=label(source)+"  →  ";
                text+=label(n);
                break;
            }
            if (rows.size()>1) text=QString("%1 rules   ·   ").arg(rows.size())+text;
        }
        if (issue.isEmpty()) {
            const auto warning=itemWarning(scene,rows,standalone);
            if (!warning.isEmpty()) text=warning;
            if (dirty) text+="   ·   Unapplied changes";
        }
        status->setText(text);
        status->setToolTip(text);
    }

    void updatePending() {
        const bool edited = encode(canvas->graph)!=initial;
        if (dirty==edited) return;
        dirty=edited;
        scope->setTabText(0,dirty ? "Scene rules *" : "Scene rules");
        applyButton->setEnabled(dirty);
        revertButton->setEnabled(dirty);
        if (pendingChanged) pendingChanged();
    }

    void layoutCommands(int width) {
        // Keep Add Rule and Add Node visible. All other actions also work
        // through a named menu when this panel sits in a narrow side dock.
        const int room=width-10;
        int available=room;
        for (auto *tool:tools) available-=tool->sizeHint().width()+bar->spacing();
        const bool compact=available+bar->spacing()<0;
        more->setVisible(compact);
        int remaining=room-(compact ? more->sizeHint().width()+bar->spacing() : 0);
        for (auto *tool:tools) {
            remaining-=tool->sizeHint().width();
            tool->setVisible(remaining>=0 || tool==tools.first() || !tool->defaultAction());
            remaining-=bar->spacing();
        }
    }

    void resizeEvent(QResizeEvent *event) override {
        layoutCommands(event->size().width());
        bottom->setDirection(event->size().width()<550 ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
        const bool stacked=event->size().width()<580 && event->size().height()>=345;
        body->setDirection(stacked ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
        side->setMaximumSize(stacked ? QWIDGETSIZE_MAX : 244,stacked ? qBound(182,height()*2/5,305) : QWIDGETSIZE_MAX);
        QWidget::resizeEvent(event);
    }

  public:
    explicit NodeWorkspace(const Scene &source) : scene(source) {
        // The scroll area must let us shrink before the compact layout can take over.
        setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Ignored);
        setMinimumSize(310,242);
        setFocusProxy(canvas);
        groups=QJsonDocument::fromJson(settings.value(libraryKey).toByteArray()).object();
        auto *layout=new QVBoxLayout(this);
        layout->setContentsMargins(0,0,0,0);
        layout->setSpacing(1);
        auto *header=new QHBoxLayout(switcher);
        header->setContentsMargins(4,0,5,0);
        scope->setObjectName("CommandTabs");
        scope->setExpanding(false);
        scope->setElideMode(Qt::ElideRight);
        scope->addTab("Scene rules");
        scope->addTab("Object");
        scope->addTab("Game Flow");
        scope->setTabEnabled(2,false);
        scope->setTabToolTip(2,"Open a project to edit its Game Flow.");
        scope->setTabEnabled(1,false);
        header->addWidget(scope,1);
        frameObject=button("Frame",header,[this]{if (frameTarget) frameTarget();});
        frameObject->setToolTip("Frame this object in the editor views");
        frameObject->hide();
        layout->addWidget(switcher);
        layout->addWidget(pages,1);
        auto *scenePage=new QWidget;
        scenePage->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Ignored);
        pages->addWidget(scenePage);
        object=new ObjectNodes(source);
        object->checkRules=[this]{return checkRules();};
        object->frameObject=[this]{frameObject->click();};
        object->selectObject=[this](int i){if (selectObject) selectObject(i);};
        object->commit=[this](int i,const ObjectEvent &event,bool typing,bool rename){
            if (commitObject) commitObject(i,event,typing,rename);
        };
        pages->addWidget(object);
        flowEditor=FlowEditor::create();
        pages->addWidget(flowEditor);
        flowEditor->changed=[this]{
            scope->setTabText(2,flowEditor->pending()?"Game Flow *":"Game Flow");
            if (pendingChanged) pendingChanged();
        };
        connect(scope,&QTabBar::currentChanged,this,[this](int i){
            pages->setCurrentIndex(i);
            if (i==0) { describeRules(); refreshLibrary(); }
            frameObject->setVisible(i==1);
            if (i==2) flowEditor->refresh();
            setFocusProxy(i==2 ? static_cast<QWidget*>(flowEditor) : i==1 ? static_cast<QWidget*>(object) : canvas);
        });
        auto *outer=new QVBoxLayout(scenePage);
        outer->setContentsMargins(5,3,5,4);
        outer->setSpacing(4);
        bar->setSpacing(3);
        outer->addLayout(bar);
        auto *overflow=new QMenu(more);
        more->setText("More");
        more->setMenu(overflow);
        more->setPopupMode(QToolButton::InstantPopup);
        auto command=[this,overflow](const QString &label,auto fn) {
            auto *action=new QAction(label,this);
            connect(action,&QAction::triggered,this,fn);
            auto *tool=new QToolButton;
            tool->setDefaultAction(action);
            tools.append(tool);
            bar->addWidget(tool);
            if (tools.size()>1) overflow->addAction(action);
            return action;
        };
        auto *addRule=command("Add Rule",[this]{
            canvas->append(fromRules(QJsonArray{QJsonArray{"start","always","","message","Ready!"}}));
        });
        connect(canvas->start,&QPushButton::clicked,addRule,&QAction::trigger);
        auto *add=new QToolButton;
        add->setText("Add Node");add->setPopupMode(QToolButton::InstantPopup);
        add->setMenu(menu);bar->addWidget(add);
        tools.append(add);
        auto *save=command("Save Group…",[this]{saveGroup();});
        save->setToolTip("Save the selected rules to the local library. Clear the selection to save all rules.");
        auto *erase=command("Delete",[this]{canvas->erase();});
        auto *undo=command("Undo",[this]{canvas->history(true);});
        auto *redo=command("Redo",[this]{canvas->history(false);});
        command("Frame All",[this]{canvas->frame();});
        bar->addWidget(more);
        bar->addStretch();
        outer->addLayout(body,1);
        body->addWidget(canvas,1);
        body->addWidget(side);
        auto *properties=new QWidget;
        side->addTab(presets,"Node Library");
        side->addTab(properties,"Properties");
        canvas->library=presets;
        presets->list->setDragEnabled(true);
        presets->list->setDefaultDropAction(Qt::CopyAction);
        auto *insert=button("Insert Group",presets->buttons,[this]{insertGroup(presets->current());});
        auto *configure=button("Configure…",presets->buttons,[this]{insertGroup(presets->current(),true);});
        presets->buttons->setSpacing(2);
        auto *remove=new QToolButton;
        remove->setText("−");
        remove->setAccessibleName("Remove");
        remove->setToolTip("Remove saved group");
        presets->buttons->addWidget(remove);
        connect(remove,&QToolButton::clicked,this,&NodeWorkspace::removeGroup);
        presets->selectionChanged=[=](const Preset *p) {
            insert->setText(p && p->object() ? "Use on prop…" : "Insert Group");
            insert->setVisible(p);
            insert->setEnabled(p && p->available);
            configure->setVisible(p && !p->object());
            remove->setVisible(p && p->saved());
            const auto part=p ? decode(p->data.toArray()) : Graph{};
            configure->setEnabled(p && p->available && std::any_of(part.cbegin(),part.cend(),
                [](const Node &n){return n.takesValue();}));
        };
        connect(presets->list,&QTreeWidget::itemActivated,this,[this](QTreeWidgetItem *item){
            insertGroup(presets->entry(item));
        });
        auto *panel=new QVBoxLayout(properties);
        auto *title=new QLabel("Node Properties");
        title->setObjectName("PanelHeading");
        panel->addWidget(title);
        auto *operation=new QComboBox;
        auto *argument=new QLineEdit;
        auto *form=new QFormLayout;
        operation->setAccessibleName("Operation");
        argument->setAccessibleName("Value");
        form->addRow("Operation",operation);
        form->addRow("Value",argument);
        panel->addLayout(form);
        auto *order=new QHBoxLayout;
        panel->addLayout(order);
        auto *earlier=button("Earlier",order,[this]{canvas->reorder(-1);});
        auto *later=button("Later",order,[this]{canvas->reorder(1);});
        panel->addStretch();
        canvas->setToolTip("Click a field to edit. Double-click a header to zoom in. Home frames all.\n"
                           "Click + to add a node or drag to connect. Right-click a node or empty space for a pie. Right-click an input to disconnect.");
        status->setTextFormat(Qt::PlainText);
        status->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
        status->setWordWrap(false);
        status->setMinimumHeight(status->fontMetrics().height());
        outer->addLayout(bottom);
        bottom->setSpacing(3);
        bottom->addWidget(status,1);
        auto *actions=new QHBoxLayout;
        bottom->addLayout(actions);
        actions->addStretch();
        auto *check=button("Check rules",actions,[this]{
            status->setText(checkRules());
            status->setToolTip(status->text());
        });
        revertButton=button("Revert",actions,[this]{reload();});
        applyButton=button("Apply",actions,[this]{apply();});
        applyButton->setEnabled(false);
        revertButton->setEnabled(false);
        canvas->addPieCommands=[this,check,save](QMenu &menu,auto &actions,QPoint) {
            actions[PieCommand::SaveGroup]=save;
            actions[PieCommand::CheckRules]=menu.addAction("Check rules",check,&QPushButton::click);
            actions[PieCommand::Library]=menu.addAction("Node Library",this,[this]{
                showLibrary();
            });
        };
        canvas->report=[this](QString text){status->setText(text);};
        canvas->changed=[=]{
            editingArgument=false;
            updatePending();
            const int i=canvas->current();
            const auto count=canvas->selected.size();
            erase->setEnabled(count>0);
            undo->setEnabled(!canvas->undo.isEmpty());redo->setEnabled(!canvas->redo.isEmpty());
            save->setEnabled(!canvas->graph.isEmpty());
            earlier->setEnabled(canvas->neighbor(-1)>=0);
            later->setEnabled(canvas->neighbor(1)>=0);
            operation->clear();argument->clear();
            operation->setEnabled(i>=0);argument->setEnabled(false);
            title->setText(count>1 ? QString("%1 nodes selected").arg(count) : "Node Properties");
            describeRules();
            if (i<0) return;
            side->setCurrentWidget(properties);
            const auto &n=canvas->graph[i];
            title->setText(titles[n.type]+" properties");
            for (const auto &op:canvas->choices[n.type]) operation->addItem(caption(op),op);
            operation->setCurrentIndex(operation->findData(n.op));
            argument->setPlaceholderText(n.takesValue() ? valueHint(n) : QString());
            argument->setEnabled(n.takesValue());argument->setText(n.value);
        };
        connect(operation,&QComboBox::activated,this,[=]{
            canvas->changeOperation(canvas->current(),operation->currentData().toString());
        });
        connect(argument,&QLineEdit::textEdited,this,[=](const QString &text){
            int i=canvas->current();
            if (i<0) return;
            if (canvas->graph[i].value==text.trimmed()) return;
            if (!editingArgument) canvas->checkpoint();
            editingArgument=true;
            canvas->graph[i].value=text.trimmed();
            undo->setEnabled(true);redo->setEnabled(false);
            updatePending();
            describeRules();
            canvas->update();
        });
        connect(argument,&QLineEdit::editingFinished,this,[this]{editingArgument=false;});
        auto shortcut=[this](QKeySequence seq,auto fn) {
            auto *key=new QShortcut(seq,canvas);
            key->setContext(Qt::WidgetShortcut);
            connect(key,&QShortcut::activated,this,fn);
        };
        shortcut(QKeySequence("Shift+A"),[add]{add->showMenu();});
        shortcut(QKeySequence("Ctrl+G"),[this]{saveGroup();});
        reload();
    }

    void target(int index,const QString &name,const QString &manifest,bool reveal) override {
        const bool projectChanged=standalone!=manifest.isEmpty();
        standalone=manifest.isEmpty();
        const bool available=index>=0 && !scene.tiles;
        switcher->setVisible(!scene.tiles || !standalone);
        scope->setTabVisible(1,!scene.tiles);
        scope->setTabEnabled(2,!standalone);
        scope->setTabToolTip(2,standalone?"Open a project to edit its Game Flow.":"Connect screens and levels.");
        const bool switched=object->setTarget(available ? index : -1,manifest);
        scope->setTabEnabled(1,available);
        scope->setTabText(1,available ? "Object · "+name : "Select one prop");
        scope->setTabToolTip(1,available ? name : "Select one free object in 3D, 2D Layout or Scene Objects.");
        if (scope->currentIndex()!=2 || reveal || standalone) {
            if (!available) scope->setCurrentIndex(0);
            else if (switched || reveal) scope->setCurrentIndex(1);
        }
        if (projectChanged) { describeRules(); refreshLibrary(); }
    }

    void showLibrary() override {
        showSceneRules();
        side->setCurrentWidget(presets);
        presets->search->setFocus();
        presets->search->selectAll();
    }

    void showFlow() override {
        if (scope->currentIndex()==2) flowEditor->refresh();
        else scope->setCurrentIndex(2);
    }
    void showSceneRules() override { scope->setCurrentIndex(0); }

    void refreshObjects() override {
        if (object->isVisible()) object->updateLinks();
    }

    bool pending() const override { return dirty || flowEditor->pending(); }

    void reload() override {
        kind=scene.tiles ? GameKind::Tiles : scene.arena ? GameKind::Arena : GameKind::Room;
        const RuleVocabulary vocabulary(kind);
        canvas->finishEdit(true);
        canvas->choices={vocabulary.triggers,vocabulary.tests,vocabulary.actions};
        menu->clear();
        for (int i=0;i<3;++i) {
            auto *sub=menu->addMenu(titles[i]);
            for (const auto &op:canvas->choices[i]) sub->addAction(caption(op),this,[this,i,op]{
                int source=canvas->current();
                auto pos=source>=0 ? canvas->graph[source].pos+QPointF(222,0) :
                    canvas->world(canvas->rect().center())-QPointF(widthNode/2,heightNode/2);
                canvas->addNode(Type(i),op,canvas->freePosition(pos),source);
            });
        }
        sourceRules=rules();
        sourceLayout=scene.nodeLayout;
        canvas->graph=decode(sourceLayout);
        QJsonArray check;
        if (!compile(canvas->graph,kind,check).isEmpty() || check!=sourceRules)
            canvas->graph=fromRules(sourceRules);
        initial=encode(canvas->graph);
        canvas->undo.clear();
        canvas->redo.clear();
        canvas->selected.clear();
        refreshLibrary();
        presets->resetFilter();
        side->setCurrentIndex(0);
        canvas->refresh();
        canvas->frame();
    }

    void sync() override {
        if (sourceRules==rules() && sourceLayout==scene.nodeLayout) return;
        if (!dirty) reload();
        else status->setText("Scene rules changed. Revert to reload.");
    }

    bool apply() override {
        object->finishEdit();
        canvas->finishEdit();
        if (!dirty) return true;
        QJsonArray rows;
        const auto issue=compile(canvas->graph,kind,rows);
        if (!issue.isEmpty()) {
            scope->setCurrentIndex(0);
            status->setText(issue);
            return false;
        }
        if ((sourceRules!=rules() || sourceLayout!=scene.nodeLayout) &&
            QMessageBox::question(this,"Node Editor","Scene rules changed. Replace them with the panel edits?",
                                  QMessageBox::Yes|QMessageBox::Cancel,QMessageBox::Cancel)!=QMessageBox::Yes)
            return false;
        initial=encode(canvas->graph);
        commit(rows,initial);
        sourceRules=rules();
        sourceLayout=scene.nodeLayout;
        canvas->undo.clear();
        canvas->redo.clear();
        canvas->refresh();
        const auto warning=itemWarning(scene,rows,standalone);
        status->setText(warning.isEmpty() ? "Applied to scene" : warning);
        return true;
    }
};
}

NodeEditor *NodeEditor::create(const Scene &scene) {
    return new NodeWorkspace(scene);
}
