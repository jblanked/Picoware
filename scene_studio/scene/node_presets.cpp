#include "node_presets.hpp"
#include "event_dialog.hpp"
#include "node_graph.hpp"
#include <QComboBox>
#include <QInputDialog>
#include <QLineEdit>
#include <QLabel>
#include <QSignalBlocker>
#include <QTimer>
#include <QHeaderView>
#include <algorithm>
#include <QMessageBox>
#include <QSettings>
#include <QToolButton>
#include <QVBoxLayout>

namespace studio_nodes {
QList<Preset> objectPresets() {
    QList<Preset> result;
    auto add=[&](QString name,QString category,QString description,ObjectEvent event,bool destination=false) {
        event.id="template";
        result.append({name,category,description,event.json(),true,destination});
    };
    auto interact=[](QString prompt,QString message) {
        ObjectEvent e;
        e.trigger="interact";
        e.prompt=prompt;
        e.message=message;
        return e;
    };
    auto pickup=[](QString item,QString message) {
        ObjectEvent e;
        e.trigger="touch";
        e.give=item;
        e.message=message;
        e.once=e.remove=e.sound=true;
        return e;
    };
    auto require=[](ObjectEvent e,QString item,QString hint) {
        e.required=item;
        e.otherwise=hint;
        return e;
    };
    const QString inventory="Inventory", travel="Doors & Travel", quest="Quests & Dialogue";
    add("Pickup",inventory,"Touch the key to collect it and remove the prop.",
        pickup("Brass Key","Picked up the brass key."));
    add("Locked door",travel,"Requires Brass Key. Set Go to scene to connect the door.",
        require(interact("Open",{}),"Brass Key","Find the brass key."));
    auto exit=interact("Finish","You found the exit!");
    exit.finish=exit.sound=true;
    add("Level exit","Game Flow","Interact to end the game.",exit);
    auto note=interact("Read","Look behind the crate.");
    note.give="Note";
    add("Readable note","Interaction","Show a message and give Note as proof for Hidden clue. Clear Give item for a message only.",note);
    add("NPC dialogue",quest,"Talk to a character to hear one line.",
        interact("Talk","The old gate leads to the grove."));
    auto giver=require(interact("Talk","Thank you for bringing the parcel!"),"Parcel","Bring me the parcel from the grove.");
    giver.give="Reward";
    giver.once=giver.sound=true;
    add("Quest giver",quest,"Ask for Parcel. Give Reward once when the player returns with it. The player keeps Parcel.",giver);
    auto chest=interact("Open","You found the treasure!");
    chest.give="Treasure";
    chest.once=chest.sound=true;
    add("Treasure chest",inventory,"Interact once to receive Treasure. The chest stays in the room.",chest);
    auto clue=require(interact("Inspect","The ledger points to the cellar."),"Note","Read the note first.");
    clue.give="Clue";
    add("Hidden clue",quest,"Require Note before revealing the message and granting Clue.",clue);
    add("Collectible",inventory,"Collect a named item on touch. Use distinct names for distinct collectibles.",
        pickup("Coin","Coin collected!"));
    add("Portal",travel,"Choose a project scene to visit when the player interacts.",interact("Travel",{}),true);
    add("Locked exit",travel,"Finish the game only when carrying Brass Key.",
        require(exit,"Brass Key","Find the brass key first."));
    auto objective=require(interact("Report","Objective complete!"),"Clue","Find the clue first.");
    objective.once=objective.sound=true;
    add("Objective complete","Objectives & Scoring","Show a message and play a chime once when the player reports with Clue.",objective);
    return result;
}

QList<Preset> scenePresets(GameKind kind) {
    using namespace logic;
    QList<Preset> result;
    auto add=[&](QString name,QString category,QString description,QJsonArray row,bool chime=false) {
        auto graph=fromRules(QJsonArray{row});
        if (chime) {
            graph[0].pos.setY(60);
            graph[1].pos.setY(60);
            graph.append(Node{Action,"chime",{},{444,120},1});
        }
        result.append({name,category,description,encode(graph)});
    };
    const QString flow="Game Flow", score="Objectives & Scoring", health="Player & Health";
    add("Welcome","Timers & Triggers","Game starts. Display a message at the start.",{"start","always","","message","Ready!"});
    add("Pickup sound","Inventory","Play a chime on each pickup.",{"pickup","always","","chime",""});
    if (kind==GameKind::Tiles)
        add("Two gems",score,"Finish the round at two gems.",{"pickup","score","2","finish","Two gems found"});
    if (kind==GameKind::Arena) {
        add("Shield boost",health,"Restore shield after the second rival leaves.",{"out","score","2","heal","2"});
        add("Low shield warning",health,"Warn on damage when the remaining shield equals the chosen value.",
            {"damage","shield","1","message","Low shield!"});
    }
    if (kind==GameKind::Room) {
        add("Victory condition",flow,"Finish on a pickup while carrying the chosen item.",
            {"pickup","has","Brass Key","finish","You win!"});
    } else {
        const QString trigger=kind==GameKind::Tiles ? "pickup" : "out";
        add("Score milestone",score,"Show a message at an exact score.",{trigger,"score","1","message","Milestone reached!"});
        add("Objective complete",score,"Play a chime and show a message at the chosen score.",
            {trigger,"score","1","message","Objective complete!"},true);
        add("Victory condition",flow,"Finish the game at an exact score.",{trigger,"score","2","finish","You win!"});
    }
    return result;
}

bool builtinName(const QString &name,bool object) {
    const auto presets=object ? objectPresets() :
        scenePresets(GameKind::Room)+scenePresets(GameKind::Tiles)+scenePresets(GameKind::Arena);
    return std::any_of(presets.cbegin(),presets.cend(),[&](const Preset &p){
        return p.name.compare(name,Qt::CaseInsensitive)==0;
    });
}

bool chooseEvent(QWidget *parent,const Preset &preset,const QString &manifest,ObjectEvent &next) {
    if (!preset.available || !ObjectEvent::read(preset.data.toObject(),next) || !next.destination.isEmpty()) return false;
    if (!preset.destination) return true;
    QComboBox scenes;
    sceneChoices(scenes,manifest,{});
    QStringList paths;
    for (int i=1;i<scenes.count();++i) paths << scenes.itemData(i).toString();
    if (paths.isEmpty()) {
        QMessageBox::information(parent,"Portal","Open a project with a saved destination scene first.");
        return false;
    }
    paths.sort(Qt::CaseInsensitive);
    bool accepted=false;
    next.destination=QInputDialog::getItem(parent,"Portal","Go to scene",paths,0,false,&accepted);
    return accepted && !next.destination.isEmpty();
}

PresetBrowser::PresetBrowser() {
    auto *layout=new QVBoxLayout(this);
    layout->setContentsMargins(4,4,4,4);
    layout->setSpacing(3);
    auto *row=new QHBoxLayout;
    layout->addLayout(row);
    search=new QLineEdit;
    search->setPlaceholderText("Search groups");
    search->setAccessibleName("Search presets");
    search->setClearButtonEnabled(true);
    row->addWidget(search,1);
    star=new QToolButton;
    star->setCheckable(true);
    row->addWidget(star);
    list->setMinimumHeight(36);
    list->setAccessibleName("Node groups");
    list->setObjectName("PresetTree");
    list->setColumnCount(2);
    list->setHeaderHidden(true);
    list->header()->setStretchLastSection(false);
    list->header()->setSectionResizeMode(0,QHeaderView::Stretch);
    list->header()->setSectionResizeMode(1,QHeaderView::ResizeToContents);
    list->setIndentation(14);
    list->setUniformRowHeights(true);
    list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    list->setExpandsOnDoubleClick(false);
    layout->addWidget(list,1);
    empty=new QLabel("No matching presets.");
    empty->setAlignment(Qt::AlignCenter);
    empty->hide();
    layout->addWidget(empty,1);
    buttons=new QHBoxLayout;
    layout->addLayout(buttons);
    connect(list,&QTreeWidget::currentItemChanged,this,[this]{updateSelection();});
    connect(list,&QTreeWidget::itemClicked,this,[](QTreeWidgetItem *item){
        if (!item->parent()) item->setExpanded(!item->isExpanded());
    });
    connect(list,&QTreeWidget::itemExpanded,this,[this](QTreeWidgetItem *item){
        if (search->text().trimmed().isEmpty()) expanded.insert(item->text(0));
    });
    connect(list,&QTreeWidget::itemCollapsed,this,[this](QTreeWidgetItem *item){
        if (search->text().trimmed().isEmpty()) expanded.remove(item->text(0));
        if (list->currentItem() && list->currentItem()->parent()==item) list->setCurrentItem(item);
    });
    connect(search,&QLineEdit::textChanged,this,[this]{refresh();});
    connect(search,&QLineEdit::returnPressed,this,[this]{
        if (current()) list->itemActivated(list->currentItem(),0);
    });
    connect(star,&QToolButton::clicked,this,[this](bool on){
        const auto *p=current();
        if (!p) return;
        if (on) favorites.append(p->key());
        else favorites.removeAll(p->key());
        savePreferences();
        refresh();
    });
    setFocusProxy(search);
}

static const QString settingsPath="gameplay/presets/";
void PresetBrowser::loadPreferences() {
    QSettings settings("PicoGameEngine","SceneStudio");
    auto read=[&](QString field) {
        const auto key=settingsPath+field;
        if (settings.contains(key)) return settings.value(key).toStringList();
        // Keep stars and recent items from the former separate pickers.
        QStringList merged;
        for (QString scope:{"object/","scene/"})
            for (const auto &name:settings.value(settingsPath+scope+field).toStringList())
                merged << scope+name;
        return merged;
    };
    favorites=read("favorites");
    recent=read("recent").mid(0,10);
}

void PresetBrowser::savePreferences() {
    QSettings settings("PicoGameEngine","SceneStudio");
    settings.setValue(settingsPath+"favorites",favorites);
    settings.setValue(settingsPath+"recent",recent);
}

void PresetBrowser::used(const Preset &preset) {
    recent.removeAll(preset.key());
    recent.prepend(preset.key());
    recent=recent.mid(0,10);
    savePreferences();
    // Let Qt finish activation or drop handling before rebuilding the tree.
    QTimer::singleShot(0,this,[this]{refresh();});
}

void PresetBrowser::forget(const Preset &preset) {
    favorites.removeAll(preset.key());
    recent.removeAll(preset.key());
    savePreferences();
}

const Preset *PresetBrowser::entry(const QTreeWidgetItem *item) const {
    if (!item || !item->data(0,Qt::UserRole).isValid()) return nullptr;
    return &entries.at(item->data(0,Qt::UserRole).toInt());
}

void PresetBrowser::setEntries(QList<Preset> data) {
    loadPreferences();
    { const QSignalBlocker guard(list); list->clear(); }
    entries=std::move(data);
    refresh();
}

void PresetBrowser::resetFilter() {
    const QSignalBlocker guard(search);
    search->clear();
    refresh();
}

void PresetBrowser::refresh() {
    const auto query=search->text().trimmed();
    const auto prior=current() ? current()->key() : QString();
    const auto parent=current() ? list->currentItem()->parent()->text(0) : QString();
    const QSignalBlocker guard(list);
    list->clear();
    const QStringList categories={"Favorites","Recently Used","Interaction","Inventory","Doors & Travel",
        "Quests & Dialogue","Objectives & Scoring","Timers & Triggers","Player & Health","Game Flow","My Presets"};
    const bool props=std::any_of(entries.cbegin(),entries.cend(),[](const auto &p){return p.object();});
    const bool rules=std::any_of(entries.cbegin(),entries.cend(),[](const auto &p){return !p.object();});
    QTreeWidgetItem *selected=nullptr;
    for (const auto &category:categories) {
        const bool starred=category=="Favorites", history=category=="Recently Used";
        if (!query.isEmpty() && (starred || history)) continue;
        QList<int> matches;
        for (int i=0;i<entries.size();++i) {
            const auto &p=entries.at(i);
            if (starred ? !favorites.contains(p.key()) : history ? !recent.contains(p.key()) : p.category!=category) continue;
            if (!(p.name+" "+p.category+" "+p.description).contains(query,Qt::CaseInsensitive)) continue;
            matches << i;
        }
        if (history)
            std::sort(matches.begin(),matches.end(),[&](int a,int b){return recent.indexOf(entries[a].key())<recent.indexOf(entries[b].key());});
        QString hint;
        if (matches.isEmpty()) {
            if (!query.isEmpty()) continue;
            if (starred) hint="Select a preset and click ☆.";
            else if (history) hint="Use a preset to see it here.";
            else if (category=="My Presets") hint="Use Save Group to add a preset.";
            else if (category=="Player & Health" && props && rules) hint="Available in arena games.";
            else continue;
        }
        auto *folder=new QTreeWidgetItem(list,{category,QString::number(matches.size())});
        folder->setFlags(Qt::ItemIsEnabled|Qt::ItemIsSelectable);
        auto font=list->font();
        font.setWeight(QFont::DemiBold);
        folder->setFont(0,font);
        folder->setTextAlignment(1,Qt::AlignRight|Qt::AlignVCenter);
        if (!hint.isEmpty()) {
            auto *note=new QTreeWidgetItem(folder,{hint});
            note->setFlags(Qt::NoItemFlags);
            note->setFirstColumnSpanned(true);
            note->setToolTip(0,hint);
        }
        for (int i:matches) {
            const auto &p=entries.at(i);
            const auto type=p.object() ? "Prop" : "Rule";
            auto *item=new QTreeWidgetItem(folder,{p.name+(p.available ? "" : " (unavailable)"),props && rules ? type : ""});
            item->setData(0,Qt::UserRole,i);
            item->setToolTip(0,p.name+" — "+p.description);
            item->setToolTip(1,p.description);
            auto flags=Qt::ItemIsEnabled|Qt::ItemIsSelectable;
            if (p.available && !p.object()) flags|=Qt::ItemIsDragEnabled;
            if (!p.available && !p.saved()) flags=Qt::NoItemFlags;
            item->setFlags(flags);
            if (p.key()==prior && category==parent) selected=item;
            if (!selected && !query.isEmpty() && p.available) selected=item;
        }
        folder->setExpanded(!query.isEmpty() || expanded.contains(category));
    }
    const bool any=list->topLevelItemCount()>0;
    list->setVisible(any);
    empty->setVisible(!any);
    if (selected && selected->parent()->isExpanded()) {
        list->setCurrentItem(selected);
        list->scrollToItem(selected);
    } else list->scrollToTop();
    updateSelection();
}

void PresetBrowser::updateSelection() {
    const auto *p=current();
    star->setEnabled(p && p->available);
    star->setChecked(p && favorites.contains(p->key()));
    star->setText(star->isChecked() ? "★" : "☆");
    star->setToolTip(star->isChecked() ? "Remove from Favorites" : "Add to Favorites");
    star->setAccessibleName(star->toolTip());
    if (selectionChanged) selectionChanged(p);
}
}
