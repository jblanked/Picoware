#include "object_nodes.hpp"
#include "event_dialog.hpp"
#include "node_canvas.hpp"
#include <QInputDialog>
#include <QMessageBox>
#include <QToolButton>
#include <QJsonDocument>
#include <QSettings>
#include <QScrollArea>
#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QPushButton>
#include <QResizeEvent>
#include <QUuid>
#include <QVBoxLayout>

using namespace studio_nodes;

QString itemWarning(const Scene &scene,const QJsonArray &rules,bool standalone) {
    QSet<QString> sources;
    for (const auto &obj:scene.objects)
        if (!obj.event.trigger.isEmpty()) sources.insert(obj.event.give);
    for (const auto &row:rules) {
        const auto r=row.toArray();
        if (r.at(3)=="give") sources.insert(r.at(4).toString());
    }
    for (int i=0;i<scene.objects.size();++i) {
        const auto &ev=scene.objects[i].event;
        if (standalone && !ev.destination.isEmpty())
            return QString("Standalone scene · clear Go to scene on %1 #%2").arg(scene.objects[i].asset).arg(i+1);
        if (!ev.trigger.isEmpty() && !ev.required.isEmpty() && !sources.contains(ev.required))
            return QString("No local source for “%1” · needed by %2 #%3").arg(ev.required,scene.objects[i].asset).arg(i+1);
    }
    for (int i=0;i<rules.size();++i) {
        const auto r=rules.at(i).toArray();
        if (r.at(1)=="has" && !sources.contains(r.at(2).toString()))
            return QString("No local source for “%1” · needed by rule %2").arg(r.at(2).toString()).arg(i+1);
    }
    return {};
}

namespace {
constexpr auto objectGroups="gameplay/objectGroups";
QJsonObject savedEvents() {
    QSettings settings("PicoGameEngine","SceneStudio");
    return QJsonDocument::fromJson(settings.value(objectGroups).toByteArray()).object();
}

class DestinationBox final : public QComboBox {
  public:
    const QString &manifest;
    explicit DestinationBox(const QString &project) : manifest(project) {}
    void showPopup() override {
        sceneChoices(*this,manifest,currentData().toString());
        QComboBox::showPopup();
    }
};
}

ObjectNodes::ObjectNodes(const Scene &source) : scene(source) {
    auto *outer=new QVBoxLayout(this);
    outer->setContentsMargins(5,2,5,4);
    outer->setSpacing(4);
    commands=new QHBoxLayout;
    outer->addLayout(commands);
    auto *preset=new QPushButton("Start from…");
    preset->setToolTip("Choose a behavior for this object");
    connect(preset,&QPushButton::clicked,this,&ObjectNodes::choosePreset);
    auto *templates=new QHBoxLayout;
    commands->addLayout(templates);
    templates->addWidget(preset);
    savePreset=new QPushButton("Save Group");
    templates->addWidget(savePreset);
    connect(savePreset,&QPushButton::clicked,this,&ObjectNodes::saveGroup);
    auto *reuse=new QHBoxLayout;
    commands->addLayout(reuse);
    copy=new QPushButton("Copy logic");
    paste=new QPushButton("Paste logic");
    reuse->addWidget(copy);
    reuse->addWidget(paste);
    auto *frame=new QPushButton("Frame All");
    reuse->addWidget(frame);
    commands->addStretch();
    body=new QHBoxLayout;
    outer->addLayout(body,1);
    canvas=new Canvas;
    body->addWidget(canvas,1);
    setFocusProxy(canvas);
    menu=new QMenu(this);
    canvas->start->setText("+ Add event");
    canvas->setToolTip("Click a field to edit it. Use + to add another action. Right-click for object commands. Double-click a header to zoom in.");
    canvas->eventTools=Canvas::EventTools{
        [this](int i,QPoint where){chooseNode(i,where);},
        [this](int i,QString text){editValue(i,text);},
        [this]{removeSelected();}
    };
    connect(canvas->start,&QPushButton::clicked,this,[this]{
        ObjectEvent next;
        next.trigger="interact";
        next.message="Ready!";
        replace(next);
    });
    connect(frame,&QPushButton::clicked,canvas,&Canvas::frame);
    properties=new QScrollArea;
    properties->setWidgetResizable(true);
    properties->setFrameShape(QFrame::NoFrame);
    auto *page=new QWidget;
    form=new QFormLayout(page);
    form->setContentsMargins(4,2,4,2);
    form->setVerticalSpacing(3);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    properties->setWidget(page);
    body->addWidget(properties);
    when=new QComboBox;
    when->addItems({"No event","Touch object","Interact"});
    form->addRow("Trigger",when);
    prompt=new QLineEdit;
    prompt->setMaxLength(24);
    form->addRow("Prompt",prompt);
    need=new QComboBox;
    give=new QComboBox;
    for (auto *box:{need,give}) {
        box->setEditable(true);
        box->setInsertPolicy(QComboBox::NoInsert);
        box->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        box->setMinimumContentsLength(5);
        box->lineEdit()->setMaxLength(28);
    }
    need->lineEdit()->setPlaceholderText("Always");
    form->addRow("Has item",need);
    otherwise=new QLineEdit;
    otherwise->setMaxLength(80);
    form->addRow("Otherwise",otherwise);
    form->addRow("Give item",give);
    message=new QLineEdit;
    message->setMaxLength(80);
    form->addRow("Message",message);
    dest=new DestinationBox(manifest);
    dest->setMinimumContentsLength(6);
    dest->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    form->addRow("Go to scene",dest);
    auto *flags=new QHBoxLayout;
    auto *moreFlags=new QHBoxLayout;
    once=new QCheckBox("Run once");
    remove=new QCheckBox("Remove object");
    sound=new QCheckBox("Play chime");
    finish=new QCheckBox("Finish game");
    flags->addWidget(once);
    flags->addWidget(remove);
    moreFlags->addWidget(sound);
    moreFlags->addWidget(finish);
    form->addRow(flags);
    form->addRow(moreFlags);
    footer=new QHBoxLayout;
    outer->addLayout(footer);
    summary=new QLabel;
    summary->setTextFormat(Qt::PlainText);
    summary->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
    footer->addWidget(summary,1);
    related=new QPushButton;
    auto *links=new QHBoxLayout;
    footer->addLayout(links);
    links->addWidget(related);
    connect(related,&QPushButton::clicked,this,[this]{
        if (linkedIndex>=0 && selectObject) selectObject(linkedIndex);
    });
    auto *check=new QPushButton("Check rules");
    links->addWidget(check);
    canvas->addPieCommands=[this,check,preset](QMenu &menu,auto &actions,QPoint global) {
        using C=PieCommand;
        auto button=[&](C cmd,QPushButton *source) {
            auto *action=menu.addAction(source->text(),source,&QPushButton::click);
            action->setEnabled(source->isEnabled());
            actions[cmd]=action;
        };
        button(C::Presets,preset);
        button(C::CopyLogic,copy);
        button(C::PasteLogic,paste);
        button(C::SaveGroup,savePreset);
        button(C::CheckRules,check);
        actions[C::FrameObject]=menu.addAction("Frame Object",this,[this]{if (frameObject) frameObject();});
        if (event.trigger.isEmpty()) {
            actions[C::AddAction]=menu.addAction("Add event",canvas->start,&QPushButton::click);
        } else {
            actions[C::AddAction]=menu.addAction("Add Action",this,[this,global]{chooseNode(-1,global);});
        }
    };
    canvas->report=[this](QString text){summary->setText(text);};
    canvas->changed=[this]{updateState();};
    connect(check,&QPushButton::clicked,this,[this]{
        summary->setText(checkRules());
        summary->setToolTip(summary->text());
    });
    connect(copy,&QPushButton::clicked,this,[this]{
        copied=event;
        copiedProject=manifest;
        updateState();
        summary->setText("Copied. Select another object and click Paste logic.");
    });
    connect(paste,&QPushButton::clicked,this,[this]{replace(copied);});
    for (auto *box:{when,need,give,dest})
        connect(box,&QComboBox::activated,this,[this,box]{save(nullptr,box==give);});
    for (auto *box:{once,remove,sound,finish})
        connect(box,&QCheckBox::clicked,this,[this]{save();});
    for (auto *input:{prompt,message,otherwise,need->lineEdit(),give->lineEdit()}) {
        connect(input,&QLineEdit::textEdited,this,[this,input]{save(input,input==give->lineEdit());});
        connect(input,&QLineEdit::editingFinished,this,[this]{typing=nullptr;});
    }
}

void ObjectNodes::resizeEvent(QResizeEvent *e) {
    const bool narrow=e->size().width()<665;
    body->setDirection(narrow ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
    commands->setDirection(e->size().width()<540 ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
    footer->setDirection(narrow ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
    properties->setMinimumWidth(narrow ? 0 : 295);
    properties->setMaximumSize(narrow ? QWIDGETSIZE_MAX : 295,narrow ? 228 : QWIDGETSIZE_MAX);
    QWidget::resizeEvent(e);
}

void ObjectNodes::finishEdit() {canvas->finishEdit();}

bool ObjectNodes::setTarget(int i,const QString &project) {
    const bool switched=i!=index || project!=manifest || i<0 || scene.objects.at(i).editor!=target.lock();
    if (switched) {
        canvas->finishEdit(true);
        menu->hide();
        canvas->graph.clear();
        canvas->selected.clear();
    }
    index=i;
    if (i<0) {
        manifest=project;
        target.reset();
        typing=nullptr;
        return false;
    }
    const auto &obj=scene.objects[i];
    if (!switched && event.json()==obj.event.json()) return false;
    target=obj.editor;
    event=obj.event;
    manifest=project;
    if (isVisible()) populate();
    return switched;
}

void ObjectNodes::showEvent(QShowEvent *e) {
    QWidget::showEvent(e);
    if (index>=0) populate();
}

// Item names are the actual runtime links. Do not equate similar names or
// assume that a missing producer is an error (inventory travels across rooms).
void ObjectNodes::updateLinks() {
    if (auto *old=related->menu()) {
        related->setMenu(nullptr);
        old->deleteLater();
    }
    linkedIndex=-1;
    auto *menu=new QMenu(related);
    for (int i=0;i<scene.objects.size();++i) {
        const auto &obj=scene.objects[i];
        if (i==index || !obj.selectable() || obj.event.trigger.isEmpty()) continue;
        const bool source=!event.required.isEmpty() && obj.event.give==event.required;
        const bool consumer=!event.give.isEmpty() && obj.event.required==event.give;
        if (!source && !consumer) continue;
        QString label=source ? "Given by " : "Used by ";
        label+=obj.asset+" #"+QString::number(i+1);
        menu->addAction(label,this,[this,i]{if (selectObject) selectObject(i);});
        linkedIndex=i;
    }
    const int count=menu->actions().size();
    related->setVisible(count>0);
    if (count>1) {
        linkedIndex=-1;
        related->setText(QString("Related objects (%1)").arg(count));
        related->setMenu(menu);
    } else {
        if (count) related->setText(menu->actions().first()->text());
        delete menu;
    }
}

void ObjectNodes::populate() {
    loading=true;
    typing=nullptr;
    when->setCurrentIndex(event.trigger=="touch" ? 1 : event.trigger=="interact" ? 2 : 0);
    prompt->setText(event.prompt);
    itemChoices(*need,scene,event.required);
    itemChoices(*give,scene,event.give);
    message->setText(event.message);
    otherwise->setText(event.otherwise);
    once->setChecked(event.once);
    remove->setChecked(event.remove);
    finish->setChecked(event.finish);
    sound->setChecked(event.sound);
    // Only enumerate the project when the user asks for a destination.
    dest->clear();
    dest->addItem("Stay here",QString());
    if (!event.destination.isEmpty()) {
        dest->addItem(event.destination,event.destination);
        dest->setCurrentIndex(1);
    }
    for (auto *input:{prompt,message,otherwise}) input->setCursorPosition(0);
    loading=false;
    refreshGraph();
    updateLinks();
    updateState();
}

void ObjectNodes::updateState() {
    const bool active=!event.trigger.isEmpty();
    copy->setEnabled(active);
    savePreset->setEnabled(active && event.destination.isEmpty());
    savePreset->setToolTip("Save reusable logic without a project-specific scene destination");
    paste->setEnabled(!copied.trigger.isEmpty() && (copied.destination.isEmpty() || copiedProject==manifest));
    paste->setToolTip(paste->isEnabled() ? "Replace this object's event with an independent copy" :
                      "Copy logic first. Scene links can only be pasted in the same project.");
    form->setRowVisible(prompt,event.trigger=="interact");
    form->setRowVisible(otherwise,active && !event.required.isEmpty());
    dest->setEnabled(active && !manifest.isEmpty() && !event.finish);
    for (auto *box:{need,give}) box->setEnabled(active);
    for (auto *box:{once,remove,sound,finish}) box->setEnabled(active);
    message->setEnabled(active);
    QString hint=itemWarning(scene,scene.rules,manifest.isEmpty());
    if (!event.destination.isEmpty() && manifest.isEmpty()) hint="Standalone scene · choose Stay here to remove the project link.";
    if (hint.isEmpty()) {
        if (!active) hint="Choose a preset or add an event.";
        else {
            QStringList effects;
            if (event.once) effects<<"Run once";
            if (event.remove) effects<<"Remove object";
            if (event.sound) effects<<"Play chime";
            hint=effects.isEmpty() ? "Object edits apply immediately." : effects.join("  ·  ");
        }
    }
    summary->setText(hint);
    summary->setToolTip(hint);
}

void ObjectNodes::replace(ObjectEvent next,bool rename) {
    next.id=event.id;
    event=next;
    populate();
    save(nullptr,rename);
}

void ObjectNodes::save(QLineEdit *field,bool rename) {
    if (loading || index<0 || index>=scene.objects.size() || scene.objects[index].editor!=target.lock()) return;
    const auto old=scene.objects.at(index).event;
    if (!when->currentIndex()) event={};
    else {
        event.trigger=when->currentIndex()==1 ? "touch" : "interact";
        if (event.id.isEmpty()) event.id=QUuid::createUuid().toString(QUuid::WithoutBraces);
        event.prompt=prompt->text().trimmed();
        event.required=need->currentText().trimmed();
        event.give=give->currentText().trimmed();
        event.message=message->text().trimmed();
        event.otherwise=otherwise->text().trimmed();
        event.once=once->isChecked();
        event.remove=remove->isChecked();
        event.finish=finish->isChecked();
        event.sound=sound->isChecked();
        event.destination=event.finish ? QString() : dest->currentData().toString();
    }
    const bool continuing=field && field==typing;
    if (commit && event.json()!=old.json()) {
        commit(index,event,continuing,rename);
        typing=field;
    }
    if (!when->currentIndex()) populate();
    else {
        refreshGraph();
        if (event.give!=old.give || event.required!=old.required) updateLinks();
        updateState();
    }
}

void ObjectNodes::refreshGraph(bool reset) {
    Graph next;
    if (!event.trigger.isEmpty()) {
        next.append(Node{Trigger,event.trigger=="touch" ? "touch" : "prompt",event.prompt,{0,0}});
        next.append(Node{Condition,event.required.isEmpty() ? "always" : "has",event.required,{222,0},0});
        auto add=[&](QString op,QString value) {
            next.append(Node{Action,op,value,{444.,double(next.size()-2)*112},1});
        };
        if (!event.give.isEmpty()) add("give",event.give);
        if (event.finish) add("finish",event.message);
        else if (!event.message.isEmpty()) add("message",event.message);
        if (!event.destination.isEmpty()) add("go",event.destination);
        if (next.size()==2) add("empty",{});
        const double middle=(next.size()-3)*56.;
        next[0].pos.setY(middle);
        next[1].pos.setY(middle);
    }
    reset=reset || next.size()!=canvas->graph.size();
    if (reset) canvas->selected.clear();
    else for (int i=0;i<next.size();++i) next[i].pos=canvas->graph[i].pos;
    canvas->graph=next;
    canvas->refresh();
    if (reset) canvas->frame();
}

void ObjectNodes::editValue(int i,const QString &text) {
    auto next=event;
    const auto op=canvas->graph[i].op;
    if (op=="prompt") next.prompt=text;
    else if (op=="has") next.required=text;
    else if (op=="give") next.give=text;
    else if (op=="message" || op=="finish") next.message=text;
    else return;
    replace(next,op=="give");
}

void ObjectNodes::chooseNode(int i,QPoint where) {
    menu->clear();
    const auto op=i<0 ? QString() : canvas->graph[i].op;
    auto option=[&](const QString &label,ObjectEvent next) {
        menu->addAction(label,this,[this,next]{replace(next);});
    };
    if (i==0) {
        auto next=event;
        next.trigger="touch";option("Touch object",next);
        next.trigger="interact";option("Interact",next);
        menu->addSeparator();
        option("No event",{});
    } else if (i==1) {
        auto next=event;
        next.required.clear();option("Always",next);
        QComboBox items;
        itemChoices(items,scene,event.required);
        for (int k=1;k<items.count();++k) {
            next.required=items.itemText(k);
            option("Has item · "+next.required,next);
        }
        next.required="Key";option("Has item",next);
    } else {
        auto base=event;
        if (op=="give") base.give.clear();
        if (op=="message") base.message.clear();
        if (op=="go") base.destination.clear();
        if (op=="finish") {base.finish=false;base.message.clear();}
        if (op=="go" || (!manifest.isEmpty() && !base.finish && base.destination.isEmpty())) {
            auto *scenes=op=="go" ? menu : menu->addMenu("Go to scene");
            QComboBox choices;
            sceneChoices(choices,manifest,base.destination);
            for (int k=op=="go" ? 0 : 1;k<choices.count();++k) {
                auto next=base;
                next.destination=choices.itemData(k).toString();
                scenes->addAction(choices.itemText(k),this,[this,next]{replace(next);});
            }
        }
        if (base.give.isEmpty() && op!="give") {
            auto next=base;
            next.give="Key";option("Give item",next);
        }
        if (!base.finish && base.message.isEmpty() && op!="message") {
            auto next=base;
            next.message="Ready!";option("Show message",next);
        }
        if (!base.finish && base.destination.isEmpty() && op!="finish") {
            auto next=base;
            next.finish=true;
            if (next.message.isEmpty()) next.message=event.message.isEmpty() ? "You win!" : event.message;
            option("End game",next);
        }
        if (i>=2 && op!="empty") {
            menu->addSeparator();
            option("Remove action",base);
        } else {
            auto next=event;
            next.sound=!event.sound;option(event.sound ? "Disable chime" : "Play chime",next);
            next=event;
            next.remove=!event.remove;option(event.remove ? "Keep object" : "Remove object",next);
        }
    }
    menu->popup(where);
}

void ObjectNodes::removeSelected() {
    if (canvas->selected.isEmpty()) return;
    auto next=event;
    for (int i:canvas->selected) {
        const auto &node=canvas->graph[i];
        if (node.type==Trigger) {next={};break;}
        if (node.type==Condition) next.required.clear();
        if (node.op=="give") next.give.clear();
        if (node.op=="message") next.message.clear();
        if (node.op=="go") next.destination.clear();
        if (node.op=="finish") {next.finish=false;next.message.clear();}
    }
    replace(next);
}

QList<Preset> ObjectNodes::libraryEntries() const {
    auto entries=objectPresets();
    for (auto &p:entries) {
        if (p.destination && manifest.isEmpty()) {
            p.available=false;
            p.description="Open a game project to choose a destination.";
        }
    }
    const auto saved=savedEvents();
    for (auto it=saved.begin();it!=saved.end();++it) {
        ObjectEvent next;
        const bool valid=ObjectEvent::read(it.value().toObject(),next) && next.destination.isEmpty();
        entries.append({it.key(),"My Presets","Saved object behavior. Insert an independent copy.",it.value(),valid});
    }
    return entries;
}

bool ObjectNodes::removePreset(QWidget *parent,const QString &name) {
    if (QMessageBox::question(parent,"Remove preset","Remove “"+name+"” from this computer? Existing copies will stay in their scenes.")!=QMessageBox::Yes) return false;
    auto groups=savedEvents();
    groups.remove(name);
    QSettings settings("PicoGameEngine","SceneStudio");
    settings.setValue(objectGroups,QJsonDocument(groups).toJson(QJsonDocument::Compact));
    settings.sync();
    if (settings.status()==QSettings::NoError) return true;
    QMessageBox::warning(parent,"Remove preset","Could not remove preset.");
    return false;
}

bool ObjectNodes::useOnProp(const Preset &preset) {
    QStringList choices;
    QList<int> targets;
    for (int i=0;i<scene.objects.size();++i) {
        const auto &obj=scene.objects.at(i);
        if (!obj.selectable() || obj.placement || obj.terrain || (scene.arena && obj.asset=="humanoid")) continue;
        QString label=obj.asset+" #"+QString::number(i+1);
        if (!obj.event.trigger.isEmpty()) label+="  (replace event)";
        choices << label;
        targets << i;
    }
    if (choices.isEmpty()) {
        QMessageBox::information(this,"Choose a prop","Add or unlock a free prop first.");
        return false;
    }
    bool accepted=false;
    const auto choice=QInputDialog::getItem(this,preset.name,preset.description+"\n\nUse on prop",
        choices,qMax(0,targets.indexOf(index)),false,&accepted);
    if (!accepted || !choices.contains(choice)) return false;
    ObjectEvent next;
    if (!chooseEvent(this,preset,manifest,next)) return false;
    const auto chosen=targets.at(choices.indexOf(choice));
    if (selectObject) selectObject(chosen);
    if (index!=chosen) return false;
    replace(next);
    return true;
}

void ObjectNodes::choosePreset() {
    QDialog dialog(this);
    dialog.setWindowTitle("Object presets");
    auto *layout=new QVBoxLayout(&dialog);
    auto *browser=new PresetBrowser;
    browser->search->setPlaceholderText("Search behaviors");
    layout->addWidget(browser);
    auto *description=new QLabel;
    description->setWordWrap(true);
    description->setMinimumHeight(44);
    description->setTextFormat(Qt::PlainText);
    layout->addWidget(description);
    auto *use=new QPushButton("Use preset");
    auto *removeSaved=new QPushButton("Remove");
    auto *cancel=new QPushButton("Cancel");
    for (auto *b:{use,removeSaved,cancel}) {
        b->setAutoDefault(false);
        browser->buttons->addWidget(b);
    }
    browser->selectionChanged=[=](const Preset *p) {
        description->setText(p ? p->description : "Choose a category or search for a behavior.");
        use->setEnabled(p && p->available);
        removeSaved->setVisible(p && p->saved());
    };
    browser->setEntries(libraryEntries());
    auto apply=[&] {
        const auto *selected=browser->current();
        if (!selected || !selected->available) return;
        ObjectEvent next;
        if (!chooseEvent(&dialog,*selected,manifest,next)) return;
        browser->used(*selected);
        dialog.accept();
        replace(next);
    };
    connect(use,&QPushButton::clicked,&dialog,apply);
    connect(browser->list,&QTreeWidget::itemActivated,&dialog,apply);
    connect(cancel,&QPushButton::clicked,&dialog,&QDialog::reject);
    connect(removeSaved,&QPushButton::clicked,&dialog,[&] {
        const auto *selected=browser->current();
        if (!selected || !selected->saved()) return;
        if (!removePreset(&dialog,selected->name)) return;
        browser->forget(*selected);
        browser->setEntries(libraryEntries());
    });
    browser->search->setFocus();
    dialog.resize(410,510);
    dialog.exec();
}

void ObjectNodes::saveGroup() {
    if (event.trigger.isEmpty() || !event.destination.isEmpty()) return;
    const auto name=QInputDialog::getText(this,"Save Group","Name for this object behavior").trimmed();
    if (name.isEmpty()) return;
    if (name.size()>48 || builtinName(name,true) || savedEvents().keys().contains(name,Qt::CaseInsensitive)) {
        summary->setText("Choose a unique name of up to 48 characters.");
        return;
    }
    auto groups=savedEvents();
    auto data=event.json();
    data["id"]="template";
    groups.insert(name,data);
    QSettings settings("PicoGameEngine","SceneStudio");
    settings.setValue(objectGroups,QJsonDocument(groups).toJson(QJsonDocument::Compact));
    settings.sync();
    if (settings.status()!=QSettings::NoError) {summary->setText("Could not save group.");return;}
    summary->setText("Saved in Start from…");
}
