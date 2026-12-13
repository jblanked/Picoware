#include "terrain_panel.hpp"
#include "selection_view.hpp"
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QInputDialog>
#include <QKeyEvent>
#include <QLabel>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPushButton>
#include <QRandomGenerator>
#include <QScrollArea>
#include <QTabWidget>
#include <QVBoxLayout>

namespace {
QSpinBox *integer(QFormLayout *form, QString name, int min, int max, int value) {
    auto *box = new QSpinBox;
    box->setRange(min,max);
    box->setValue(value);
    box->setAccessibleName(name);
    box->setObjectName("Terrain"+name);
    form->addRow(name,box);
    return box;
}
QDoubleSpinBox *number(QFormLayout *form, QString name, double low, double high, double value) {
    auto *box = new QDoubleSpinBox;
    box->setRange(low,high);
    box->setSingleStep(.25);
    box->setValue(value);
    box->setAccessibleName(name);
    form->addRow(name,box);
    return box;
}
QComboBox *choice(QFormLayout *form, QString name, QStringList items) {
    auto *box = new QComboBox;
    box->setObjectName("Terrain"+name);
    box->setAccessibleName(name);
    box->addItems(items);
    form->addRow(name,box);
    return box;
}
QLabel *hint(QString text) {
    auto *label = new QLabel(text);
    label->setWordWrap(true);
    return label;
}
}

TerrainPanel::TerrainPanel(QWidget *parent, const Scene &scene, const Library &library)
    : QDockWidget("Terrain",parent), scene(scene), library(library) {
    setObjectName("TerrainPanel");
    auto *body = new QWidget;
    setWidget(body);
    auto *layout = new QVBoxLayout(body);
    layout->setContentsMargins(4,4,4,4);
    instances = new QComboBox;
    instances->setAccessibleName("Active terrain");
    instances->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    instances->setPlaceholderText("No editable terrain");
    layout->addWidget(instances);
    connect(instances,&QComboBox::activated,this,[this](int i) {
        select(instances->itemData(i).toInt());
    });
    tabs = new QTabWidget;
    tabs->setObjectName("TerrainTabs");
    layout->addWidget(tabs);
    auto page = [this](const QString &name) {
        auto *scroll = new QScrollArea;
        scroll->setWidgetResizable(true);
        scroll->setFrameShape(QFrame::NoFrame);
        auto *body = new QWidget;
        auto *form = new QFormLayout(body);
        form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
        form->setRowWrapPolicy(QFormLayout::WrapLongRows);
        form->setVerticalSpacing(5);
        scroll->setWidget(body);
        tabs->addTab(scroll,name);
        return form;
    };
    auto button = [this](QFormLayout *form, const QString &name, auto fn) {
        auto *b = new QPushButton(name);
        form->addRow(b);
        connect(b,&QPushButton::clicked,this,fn);
        return b;
    };
    auto *create = page("Generate");
    preset = choice(create,"Preset",Terrain::presets());
    seed = integer(create,"Seed",0,999999,42);
    button(create,"Randomize seed",[this] { seed->setValue((seed->value()+QRandomGenerator::global()->bounded(1,1000000))%1000000); });
    widthBox = integer(create,"Width",8,840,64);
    depthBox = integer(create,"Depth",8,840,64);
    resolution = choice(create,"Grid",{"8 × 8","16 × 16","32 × 32"});
    elevation = integer(create,"Elevation",1,16,6);
    roughness = integer(create,"Roughness %",0,100,45);
    frequency = integer(create,"Frequency",1,12,3);
    water = integer(create,"Water %",0,90,0);
    connect(preset,&QComboBox::activated,this,[this](int i) {
        water->setValue(i==3 ? 25 : 0);
        elevation->setValue(i==1 || i==5 ? 13 : 6);
        roughness->setValue(i==1 ? 75 : 45);
    });
    auto generate = [this] {
        Terrain t;
        t.cells=8<<resolution->currentIndex();
        t.seed=seed->value(); t.preset=preset->currentIndex();
        t.width=widthBox->value(); t.depth=depthBox->value();
        t.elevation=elevation->value(); t.roughness=roughness->value();
        t.frequency=frequency->value(); t.water=water->value();
        t.generate();
        return t;
    };
    button(create,"Generate Terrain",[this,generate] { add(generate()); })->setObjectName("play");
    regenerate=button(create,"Regenerate Active Terrain",[this,generate] {
        if (current()>=0) replace(generate(),false,true);
    });
    clear = button(create,"Remove Terrain…",[this] {
        if (current()>=0) replace({},false,true);
    });
    create->addRow(hint("Generate adds a new object at the origin. Regenerate replaces only the active surface and its paint."));
    auto *tools = page("Sculpt");
    brush = choice(tools,"Brush",{"Off","Raise","Lower","Smooth","Flatten","Paint","Crater stamp"});
    radius = number(tools,"Radius",.25,420,7);
    strength = number(tools,"Strength",.05,16,.5);
    target = number(tools,"Flat height",0,16,0);
    material = choice(tools,"Material",Terrain::materials());
    material->setCurrentIndex(1);
    connect(brush,&QComboBox::currentIndexChanged,this,[this](int tool){
        for (auto *view : views) {
            view->setMouseTracking(tool!=Terrain::Off);
            view->terrainCursor.reset();
            view->update();
        }
        target->setEnabled(tool==Terrain::Flatten);
        material->setEnabled(tool==Terrain::Paint);
        strength->setEnabled(tool!=Terrain::Flatten && tool!=Terrain::Paint);
    });
    target->setEnabled(false);
    material->setEnabled(false);
    tools->addRow(hint("Left-drag in the layout or 3D view. Esc stops brushing. The outer edge stays flat."));
    button(tools,"Snap Selection",[this]{ snap(false); });
    button(tools,"Align to Slope",[this]{ snap(true); });
    tools->addRow(hint("Save a static 8 × 8 section. Column and row start at 0 in the top left of the unrotated terrain."));
    column = integer(tools,"Column",0,0,0);
    row = integer(tools,"Row",0,0,0);
    button(tools,"Bake Chunk to Library…",[this] {
        auto name=QInputDialog::getText(this,"Bake Chunk to Library","Asset name",QLineEdit::Normal,
            QString("Terrain %1-%2-%3").arg(this->scene.objects.at(current()).terrain->seed).arg(column->value()).arg(row->value())).trimmed();
        if (!name.isEmpty()) bake(column->value(),row->value(),name);
    });
    auto *props = page("Scatter");
    props->addRow(hint("Choose an asset in the Asset Library. Scatter copies of it or mix models from its category."));
    source=choice(props,"Source",{"Selected asset","Same category"});
    scatterSeed=integer(props,"Seed",0,999999,42);
    count=integer(props,"Count",1,256,12);
    minimum=number(props,"Min height",0,heightLimit,0);
    maximum=number(props,"Max height",0,heightLimit,heightLimit);
    slope=integer(props,"Max slope °",0,90,35);
    button(props,"Scatter Assets",[this] {
        scatter(source->currentIndex()==1,scatterSeed->value(),count->value(),minimum->value(),maximum->value(),slope->value());
    });
    props->addRow(hint("Only dry cells within these limits are used. Undo removes the entire group."));
    store=new QPushButton("Save Terrain to Library…");
    layout->addWidget(store);
    connect(store,&QPushButton::clicked,this,&TerrainPanel::promptSave);
    stats=hint({});
    layout->addWidget(stats);
    connect(tabs,&QTabWidget::currentChanged,this,[this]{ stopBrush(); });
    connect(this,&QDockWidget::visibilityChanged,this,[this](bool visible){ if (!visible) stopBrush(); });
    sync();
}

int TerrainPanel::current() const {
    if (instances->currentIndex()<0) return -1;
    int i=instances->currentData().toInt();
    if (i<0 || i>=scene.objects.size()) return -1;
    const auto &obj=scene.objects[i];
    return obj.terrain && obj.selectable() && obj.editor==active.lock() ? i : -1;
}

void TerrainPanel::choose(int index) {
    if (index>=0 && scene.objects.at(index).terrain && current()!=index) sync(index);
}

void TerrainPanel::promptSave() {
    int i=current();
    if (i<0) return;
    auto &land=*scene.objects.at(i).terrain;
    auto name=QInputDialog::getText(this,"Save Terrain to Library","Asset name",QLineEdit::Normal,
        QString("%1 %2").arg(Terrain::presets().at(land.preset)).arg(land.seed)).trimmed();
    if (!name.isEmpty() && current()==i) saveAsset(name);
}

void TerrainPanel::sync(int selected) {
    QSignalBlocker block(instances);
    instances->clear();
    int index=-1;
    auto prior=active.lock();
    for (int i=0;i<scene.objects.size();++i) {
        const auto &obj=scene.objects[i];
        if (!obj.terrain || !obj.selectable()) continue;
        const auto name=obj.asset=="terrain" ? Terrain::presets().at(obj.terrain->preset)
                                            : library.value(obj.asset).name;
        instances->addItem(QString("%1  #%2").arg(name).arg(i+1),i);
        if (index<0 || obj.editor==prior) index=i;
    }
    if (instances->findData(selected)>=0) index=selected;
    instances->setCurrentIndex(instances->findData(index));
    instances->setEnabled(index>=0);
    if (index<0 || scene.objects[index].editor!=prior) stopBrush();
    active=index<0 ? std::shared_ptr<Object::EditorState>{} : scene.objects[index].editor;
    const Terrain empty;
    const auto &land=index>=0 ? *scene.objects[index].terrain : empty;
    store->setEnabled(land.active());
    regenerate->setEnabled(land.active());
    tabs->setTabEnabled(1,land.active());
    tabs->setTabEnabled(2,land.active());
    clear->setEnabled(land.active());
    preset->setCurrentIndex(land.preset);
    seed->setValue(land.seed);
    widthBox->setValue(land.width); depthBox->setValue(land.depth);
    resolution->setCurrentIndex(land.cells==8 ? 0 : land.cells==16 ? 1 : 2);
    roughness->setValue(land.roughness); elevation->setValue(land.elevation);
    frequency->setValue(land.frequency); water->setValue(land.water);
    column->setMaximum(land.cells/Terrain::chunkCells-1);
    row->setMaximum(column->maximum());
    stats->setText(land.active() ? QString("%1 chunks · %2 triangles\n%3 bytes of height data")
        .arg(land.chunks.size()).arg(land.cells*land.cells*2).arg(land.heights.size()*2)
        : "Generate terrain to sculpt and scatter.");
}

void TerrainPanel::watch(SelectionView *view) {
    views.append(view);
    view->installEventFilter(this);
}
void TerrainPanel::stopBrush() {
    if (stroke) stroke->editingGesture(false);
    stroke=nullptr;
    brush->setCurrentIndex(Terrain::Off);
}
bool TerrainPanel::eventFilter(QObject *watched, QEvent *event) {
    if (!isVisible() || !isEnabled() || current()<0 || tabs->currentIndex()!=1 ||
        brush->currentIndex()==Terrain::Off) return false;
    if (event->type()==QEvent::KeyPress && static_cast<QKeyEvent *>(event)->key()==Qt::Key_Escape) {
        stopBrush();
        return true;
    }
    auto *view=dynamic_cast<SelectionView *>(watched);
    if (!view) return false;
    if (event->type()==QEvent::Leave) {
        view->terrainCursor.reset();
        view->update();
    }
    if (event->type()!=QEvent::MouseButtonPress && event->type()!=QEvent::MouseButtonRelease &&
        event->type()!=QEvent::MouseMove) return false;
    auto *e=static_cast<QMouseEvent *>(event);
    if (e->type()==QEvent::MouseButtonPress && e->button()==Qt::LeftButton) {
        view->setFocus();
        view->editingGesture(true);
        stroke=view;
        started=false;
    }
    if (e->type()==QEvent::MouseMove) {
        if (auto hit=view->groundAt(e->position()))
            view->terrainCursor=SelectionView::BrushCursor{{hit->x(),hit->z()},radius->value()};
        else view->terrainCursor.reset();
        view->update();
    }
    if (stroke!=view) return false;
    if (e->type()==QEvent::MouseButtonRelease && e->button()==Qt::LeftButton) {
        stroke=nullptr;
        view->editingGesture(false);
        return true;
    }
    if (auto hit=view->groundAt(e->position())) {
        QPointF p(hit->x(),hit->z());
        auto tool=Terrain::Brush(brush->currentIndex());
        if (started && (tool==Terrain::Stamp || QLineF(p,last).length()<radius->value()*.18)) return true;
        const auto &obj=scene.objects.at(current());
        Terrain next=*obj.terrain;
        const QPointF local=obj.terrainTransform().inverted().map(p);
        if (std::abs(local.x())>next.width*.5 || std::abs(local.y())>next.depth*.5) return true;
        if (next.sculpt(local,tool,radius->value(),strength->value(),target->value(),material->currentIndex(),obj.scale[0],obj.scale[2])) {
            replace(std::move(next),true,false);
            last=p;
            started=true;
        }
    }
    return true;
}
