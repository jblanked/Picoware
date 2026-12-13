#include <cmath>
#include "flow_editor.hpp"
#include "pie_menu.hpp"
#include <QContextMenuEvent>
#include "game_flow.hpp"
#include "selection_view.hpp"
#include <QListWidget>
#include <QTabWidget>
#include "studio_tools.hpp"
#include <QBoxLayout>
#include <QCheckBox>
#include <QComboBox>
#include <QDragEnterEvent>
#include <QFileDialog>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QSpinBox>
#include <QToolButton>
#include <QTimer>

namespace {
using namespace flow;
const QColor mint("#77dfba"), gold("#f1c06c"), blue("#86bcff");
constexpr int widthNode=178;
QPointF position(const QJsonObject &node) {
    return {node["x"].toDouble(),node["y"].toDouble()};
}
QString subtitle(const QJsonObject &node) {
    if (node["kind"]=="level") return QFileInfo(node["scene"].toString()).completeBaseName();
    return node["title"].toString().section('\n',0,0);
}
QString caption(const QJsonObject &node) {
    const auto text=subtitle(node);
    return name(node["kind"].toString())+(text.isEmpty()?QString():" · "+text);
}
QPointF input(const QJsonObject &n) { return position(n)+QPointF(0,18); }
QPointF output(const QJsonObject &n,int port) { return position(n)+QPointF(widthNode,61+port*23); }
QRectF bounds(const QJsonObject &n) { return {position(n),QSizeF(widthNode,51+23*outputs(n).size())}; }

class FlowCanvas final : public QWidget {
  public:
    QJsonObject graph;
    QMap<QString,QStringList> doors;
    QString current="start";
    std::function<void()> inspect,erase,open;
    std::function<void(int,QString)> edit;
    std::function<void(QPoint,QPointF)> menu;
    std::function<void(QString,QPointF,bool)> drop;
    std::function<void(QJsonObject)> commit;
    QPointF offset{30,35};
    double zoom=1;
    QPointF origin, mouse, start, pan;
    bool moving=false, panning=false;
    int wire=-1;
    FlowCanvas() {
        setObjectName("GameFlowCanvas");
        setFocusPolicy(Qt::StrongFocus);
        setAcceptDrops(true);
        setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Ignored);
        setToolTip("Drag an output to a node. Right-click a pin to disconnect. Right-click for a pie. Double-click to edit. Drag empty space to pan. Home frames all.");
    }
    QPointF world(QPointF p) const {return (p-offset)/zoom;}
    void frame() {
        QRectF box;
        for (auto v:graph) box|=bounds(v.toObject());
        if (box.isEmpty()) return;
        box.adjust(-36,0,36,68);
        zoom=qBound(.15,qMin((width()-44)/box.width(),(height()-36)/box.height()),1.2);
        offset=QPointF(width()/2.,height()/2.)-box.center()*zoom;
        update();
    }
    void showEvent(QShowEvent *) override { QTimer::singleShot(0,this,[this]{frame();}); }
    QString hit(QPointF point) const {
        for (auto i=graph.begin();i!=graph.end();++i)
            if (bounds(i.value().toObject()).adjusted(-10,-5,10,5).contains(point)) return i.key();
        return {};
    }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.fillRect(rect(),QColor("#121d24"));
        p.setPen(QColor("#2b393e"));
        const double step=zoom*(zoom<.5 ? 80:40);
        for (double x=std::fmod(offset.x(),step);x<width();x+=step)
            for (double y=std::fmod(offset.y(),step);y<height();y+=step) p.drawPoint(QPointF(x,y));
        p.translate(offset);
        p.scale(zoom,zoom);
        p.setRenderHint(QPainter::Antialiasing);
        auto drawWire=[&](QPointF a,QPointF b,QColor color,bool door=false){
            QPainterPath path(a);
            double bend=qMax(38.,qAbs(a.x()-b.x())*.45);
            if (b.x()>a.x() && b.y()-a.y()>140 && b.x()-a.x()<70) {
                path.cubicTo(a+QPointF(12,40),b-QPointF(44,0),b);
            } else if (b.x()<=a.x() && b.y()>a.y()+22) {
                const double x=a.x()+38;
                path.cubicTo({x,a.y()},{x,b.y()-38},{b.x()-27,b.y()-38});
                path.cubicTo(b-QPointF(55,38),b-QPointF(50,0),b);
            } else if (b.x()<=a.x()) {
                double y=qMax(a.y(),b.y()+62)+24;
                path.cubicTo(a+QPointF(66,0),{a.x()+44,y},{a.x(),y});
                path.lineTo(b.x(),y);
                path.cubicTo({b.x()-44,y},b-QPointF(64,0),b);
            } else path.cubicTo(a+QPointF(bend,0),b-QPointF(bend,0),b);
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(color,2.1,door ? Qt::DashLine : Qt::SolidLine));
            p.drawPath(path);
            p.setBrush(color);p.setPen(Qt::NoPen);
            p.drawPolygon(QPolygonF{b-QPointF(6,0),b-QPointF(15,5),b-QPointF(15,-5)});
        };
        auto shown=graph;
        if (moving) {
            auto n=shown[current].toObject();
            const auto v=start+mouse-origin;
            n["x"]=v.x();n["y"]=v.y();
            shown[current]=n;
        }
        for (auto it=shown.cbegin();it!=shown.cend();++it) {
            auto n=it.value().toObject();
            for (int i=0;i<outputs(n).size();++i) {
                auto to=destination(n,i);
                if (it.key()==current && wire==i) drawWire(output(n,i),mouse,gold);
                else if (shown.contains(to)) drawWire(output(n,i),input(shown[to].toObject()),mint);
            }
            for (const auto &path:doors.value(n["scene"].toString())) {
                auto to=levelId(shown,path);
                if (!to.isEmpty()) drawWire(position(n)+QPointF(widthNode,36),input(shown[to].toObject()),blue,true);
            }
        }
        for (auto it=shown.cbegin();it!=shown.cend();++it) {
            const auto n=it.value().toObject();
            auto kind=n["kind"].toString();
            const auto accent=kind=="level" ? blue : kind=="start" ? mint :
                kind=="over" || kind=="exit" ? QColor("#f29189") : kind=="menu" ? gold : QColor("#cfadfc");
            p.save();
            p.translate(position(n));
            p.setBrush(QColor("#21313b"));
            p.setPen(QPen(it.key()==current ? mint : QColor("#536671"),it.key()==current ? 2.5:1));
            p.drawRoundedRect(bounds(n).translated(-position(n)),7,7);
            p.fillRect(6,8,3,14,accent);
            QFont f=font(); f.setPixelSize(13);f.setBold(true);p.setFont(f);
            p.setPen(accent);
            p.drawText(16,19,name(kind));
            f.setPixelSize(12);f.setBold(false);p.setFont(f);
            p.setPen(QColor("#c1d3dc"));
            p.drawText(15,39,p.fontMetrics().elidedText(subtitle(n),Qt::ElideRight,149));
            p.setPen(Qt::NoPen);p.setBrush(mint);
            if (kind!="start") p.drawEllipse(QPointF(0,18),5,5);
            if (kind=="level" && !doors.value(n["scene"].toString()).isEmpty()) {
                p.setBrush(blue);p.drawEllipse(QPointF(widthNode,36),4,4);
            }
            auto ports=outputs(n);
            for (int i=0;i<ports.size();++i) {
                const double y=61+i*23;
                p.setPen(QColor("#344955")); p.drawLine(1,y-12,widthNode-1,y-12);
                p.setPen(QColor("#edf4f6"));
                p.drawText(QRectF(8,y-11,155,22),Qt::AlignVCenter|Qt::AlignRight,
                           p.fontMetrics().elidedText(ports[i],Qt::ElideRight,151));
                p.setPen(QPen(mint,2));p.setBrush(destination(n,i).isEmpty()?QColor("#132027"):mint);
                p.drawEllipse(QPointF(widthNode,y),5,5);
            }
            p.restore();
        }
    }
    void wheelEvent(QWheelEvent *e) override {
        const auto anchor=world(e->position());
        zoom=qBound(.15,zoom*std::pow(1.13,e->angleDelta().y()/120.),2.5);
        offset=e->position()-anchor*zoom;update();
    }
    void mousePressEvent(QMouseEvent *e) override {
        setFocus();
        mouse=origin=world(e->position());
        auto id=hit(mouse);
        if (id.isEmpty() || e->button()==Qt::MiddleButton) {
            if (e->button()==Qt::RightButton) menu(e->globalPosition().toPoint(),mouse);
            else {panning=true;pan=e->position()-offset;}
            return;
        }
        current=id;
        auto n=graph[id].toObject();
        inspect();update();
        for (int i=0;i<outputs(n).size();++i) if (QLineF(output(n,i),mouse).length()<12) {
            if (e->button()==Qt::RightButton) edit(i,{});
            else wire=i;
            return;
        }
        if (e->button()==Qt::RightButton) {menu(e->globalPosition().toPoint(),mouse);return;}
        start=position(n);moving=true;
    }
    void mouseMoveEvent(QMouseEvent *e) override {
        if (panning) offset=e->position()-pan;
        mouse=world(e->position()); update();
    }
    void mouseReleaseEvent(QMouseEvent *e) override {
        mouse=world(e->position());
        const int from=wire;
        const bool drag=moving;
        moving=panning=false; wire=-1;
        if (from>=0) {
            const auto to=hit(mouse);
            if (!to.isEmpty() && to!="start") edit(from,to);
        } else if (drag && QLineF(mouse,origin).length()>2) {
            auto next=graph;
            auto n=next[current].toObject();
            auto v=start+mouse-origin;
            n["x"]=qRound(v.x());n["y"]=qRound(v.y());next[current]=n;
            commit(next);
        }
        update();
    }
    void mouseDoubleClickEvent(QMouseEvent *e) override {
        moving=false;
        if (!hit(world(e->position())).isEmpty()) open();
    }
    void contextMenuEvent(QContextMenuEvent *e) override {
        if (e->reason()==QContextMenuEvent::Keyboard) {
            const auto center=bounds(graph.value(current).toObject()).center();
            menu(mapToGlobal((offset+center*zoom).toPoint()),center);
        }
        e->accept();
    }
    void keyPressEvent(QKeyEvent *e) override {
        if (e->key()==Qt::Key_Home) frame();
        else if (e->key()==Qt::Key_Delete) erase();
        else if (e->key()==Qt::Key_Escape) {wire=-1;moving=panning=false;update();}
        else QWidget::keyPressEvent(e);
    }
    void dragEnterEvent(QDragEnterEvent *e) override {
        if (e->mimeData()->hasUrls() || e->mimeData()->hasFormat(sceneAssetMime)) e->acceptProposedAction();
    }
    void dropEvent(QDropEvent *e) override {
        auto urls=e->mimeData()->urls();
        if (e->mimeData()->hasFormat(sceneAssetMime))
            drop(QString::fromUtf8(e->mimeData()->data(sceneAssetMime)),world(e->position()),true);
        else if (!urls.isEmpty()) drop(urls.first().toLocalFile(),world(e->position()),false);
        e->acceptProposedAction();
    }
};
class SceneList final : public QListWidget {
    QMimeData *mimeData(const QList<QListWidgetItem *> &items) const override {
        auto *data=new QMimeData;
        if (!items.isEmpty()) data->setUrls({QUrl::fromLocalFile(items.first()->data(Qt::UserRole).toString())});
        return data;
    }
};

class FlowPanel final : public FlowEditor {
    QTabWidget *tabs=new QTabWidget;
    SceneList *scenes=new SceneList;
    FlowCanvas *canvas=new FlowCanvas;
    QScrollArea *side=new QScrollArea;
    QLabel *status=new QLabel;
    QToolButton *add=new QToolButton;
    QPushButton *save,*undo,*redo;
    QString manifest;
    QJsonObject initial;
    QList<QJsonObject> past,future;
    bool loaded=false;
    void message(const QString &s) {
        status->setText(s);status->setToolTip(s);
    }
    void sync() {
        canvas->update();
        undo->setEnabled(!past.isEmpty()); redo->setEnabled(!future.isEmpty());
        save->setEnabled(pending());
        message(pending()?"Unsaved flow":"Drag pins to connect · Dashed links are doors");
        if (changed) changed();
    }
    void updateDoors() {
        QStringList paths;
        for (auto v:canvas->graph) if (v.toObject()["kind"]=="level") paths<<v.toObject()["scene"].toString();
        if (doors) canvas->doors=doors(paths);
    }
    void change(const QJsonObject &graph,bool rebuild=true) {
        if (graph==canvas->graph) return;
        past.append(canvas->graph);
        if (past.size()>80) past.removeFirst();
        future.clear();
        canvas->graph=graph;
        if (rebuild) {updateDoors();inspect();}
        sync();
    }
    void history(QList<QJsonObject> &from,QList<QJsonObject> &to) {
        if (from.isEmpty()) return;
        to.append(canvas->graph);canvas->graph=from.takeLast();
        updateDoors();inspect();sync();
    }
    void field(const QString &key,QJsonValue value,bool rebuild=false) {
        auto graph=canvas->graph;
        auto node=graph[canvas->current].toObject();
        node[key]=value;
        graph[canvas->current]=node;
        change(graph,rebuild);
    }
    void link(int port,const QString &to) {
        auto outputs=canvas->graph[canvas->current].toObject()["to"].toArray();
        if (port<0 || port>=outputs.size()) return;
        outputs[port]=to;
        field("to",outputs,true);
    }
    void erase() {
        if (canvas->current=="start") {message("Game Start is required.");return;}
        auto graph=canvas->graph;
        graph.remove(canvas->current);
        for (auto it=graph.begin();it!=graph.end();++it) {
            auto n=it.value().toObject();
            auto links=n["to"].toArray();
            for (int i=0;i<links.size();++i) if (links[i]==canvas->current) links[i]="";
            n["to"]=links;it.value()=n;
        }
        canvas->current="start";
        change(graph);
    }
    QString insert(QJsonObject &graph,QString kind,QPointF pos,QString path={}) {
        int i=1;
        while (graph.contains("n"+QString::number(i))) ++i;
        const auto id="n"+QString::number(i);
        QJsonObject n{{"kind",kind},{"x",qRound(pos.x())},{"y",qRound(pos.y())}};
        if (kind=="level") n["scene"]=path;
        if (kind=="menu" || kind=="over") {
            n["title"]=kind=="over" ? "Game Over" : QFileInfo(manifest).completeBaseName().left(32);
            n["choices"]=kind=="over" ? QJsonArray{"Retry","Main Menu"} : QJsonArray{"New Game","Credits","Quit"};
        }
        if (kind=="splash" || kind=="fade" || kind=="credits") {
            n["title"]=kind=="credits" ? "Credits\nMade with Pico Scene Studio" : kind=="fade" ? "Get ready" : "Studio Logo";
            n["ms"]=kind=="credits" ? 6000 : kind=="fade" ? 1000 : 2000;
            n["skip"]=true;
        }
        QJsonArray links;
        for (int j=0;j<outputs(n).size();++j) links.append("");
        n["to"]=links;
        graph[id]=n;
        return id;
    }
    void titleMenu() {
        auto g=canvas->graph;
        auto start=g["start"].toObject();
        const auto first=destination(start,0);
        if (g[first].toObject()["kind"]!="level") {message("Connect Game Start directly to a Level first.");return;}
        auto base=position(g[first].toObject())-QPointF(690,0);
        start["x"]=base.x();start["y"]=base.y();
        g["start"]=start;
        const auto logo=insert(g,"splash",base+QPointF(230,0));
        const auto menu=insert(g,"menu",base+QPointF(460,0));
        const auto credits=insert(g,"credits",base+QPointF(690,154));
        const auto exit=insert(g,"exit",base+QPointF(690,296));
        auto to=[&](QString id,QJsonArray links){auto n=g[id].toObject();n["to"]=links;g[id]=n;};
        to("start",{logo});to(logo,{menu});to(menu,{first,credits,exit});to(credits,{menu});
        canvas->current=menu;
        change(g);canvas->frame();
    }
    void addNode(QString kind,QPointF pos,QString path={}) {
        auto g=canvas->graph;
        if (kind=="level" && path.isEmpty()) {
            for (auto &candidate:projectScenes(manifest)) if (levelId(g,candidate).isEmpty()) {path=candidate;break;}
            if (path.isEmpty()) {message("Save another scene in this project first.");return;}
        }
        if (kind=="level" && !levelId(g,path).isEmpty()) {
            canvas->current=levelId(g,path);inspect();canvas->frame();return;
        }
        auto overlaps=[&]{
            for (auto v:g) if (bounds(v.toObject()).intersects(QRectF(pos,QSizeF(widthNode,124)))) return true;
            return false;
        };
        while (overlaps()) pos+=QPointF(0,148);
        canvas->current=insert(g,kind,pos,path);
        change(g);canvas->frame();
    }
    void loadImage(const QString &path) {
        if (path.isEmpty()) return;
        const auto art=encodePicture(QImage(path));
        if (art.isEmpty()) {message("Cannot read this image.");return;}
        field("art",art,true);
    }
    void populate(QMenu *menu,QPointF pos) {
        menu->addAction("Title Menu Setup",this,[this]{titleMenu();});
        menu->addSeparator();
        for (QString kind:{"splash","menu","level","fade","over","credits","exit"})
            menu->addAction(name(kind),this,[=]{addNode(kind,pos);});
    }
    QString editLabel(const QString &kind) const {
        if (kind=="level") return "Open Level";
        if (kind=="splash") return "Edit Logo";
        if (kind=="menu" || kind=="over") return "Edit Menu";
        if (kind=="fade") return "Edit Transition";
        if (kind=="credits") return "Edit Credits";
        return "Properties";
    }
    void pie(QPoint at,QPointF pos) {
        using C=PieCommand;
        const auto id=canvas->hit(pos);
        const auto node=canvas->graph.value(id).toObject();
        auto kind=node["kind"].toString();
        QMenu commands;
        QHash<C,QAction*> actions;
        actions[C::FlowAdd]=commands.addAction("Add Node",this,[=]{
            QMenu items;
            populate(&items,id.isEmpty()?pos:position(node)+QPointF(230,0));
            items.exec(at);
        });
        actions[C::FlowSetup]=commands.addAction("Title Menu Setup",this,[this]{titleMenu();});
        actions[C::FlowSave]=commands.addAction("Save Flow",this,[this]{apply();});
        actions[C::FlowSave]->setEnabled(pending());
        actions[C::FlowCheck]=commands.addAction("Check",this,[this]{checkFlow();});
        actions[C::FlowScenes]=commands.addAction("Scenes",this,[this]{tabs->setCurrentIndex(1);});
        actions[C::FrameAll]=commands.addAction("Frame All",canvas,&FlowCanvas::frame);
        actions[C::FlowPlay]=commands.addAction("Play Game",this,[this]{if (playGame) playGame();});
        if (!id.isEmpty()) {
            actions[C::FlowEdit]=commands.addAction(editLabel(kind),this,[this]{canvas->open();});
            actions[C::Frame]=commands.addAction("Frame",this,[this,node]{
                canvas->zoom=1.2;
                canvas->offset=QPointF(canvas->rect().center())-bounds(node).center()*canvas->zoom;
                canvas->update();
            });
            actions[C::Delete]=commands.addAction("Delete",this,[this]{erase();});
            actions[C::Delete]->setEnabled(kind!="start");
            actions[C::FlowLinks]=commands.addAction("Connect",this,[this,at,node]{
                QMenu ports;
                const auto labels=outputs(node);
                for (int i=0;i<labels.size();++i) {
                    auto *menu=ports.addMenu(labels[i]);
                    menu->addAction("Disconnect",this,[this,i]{link(i,{});});
                    const auto &graph=canvas->graph;
                    for (auto it=graph.begin();it!=graph.end();++it) {
                        auto key=it.key();
                        if (key!="start") menu->addAction(caption(it.value().toObject()),this,[this,i,key]{link(i,key);});
                    }
                }
                ports.exec(at);
            });
            actions[C::FlowLinks]->setEnabled(!outputs(node).isEmpty());
        }
        showPieMenu(canvas,at,id.isEmpty()?PieContext::FlowGraph:PieContext::FlowNode,actions);
    }
    void checkFlow() {
        const auto issue=check(canvas->graph,false);
        message(issue.isEmpty()?"Game Flow is valid":issue);
    }
    void inspect() {
        tabs->setCurrentIndex(0);
        if (!canvas->graph.contains(canvas->current)) canvas->current="start";
        const auto node=canvas->graph[canvas->current].toObject();
        const auto kind=node["kind"].toString();
        if (auto *old=side->takeWidget()) {old->hide();old->deleteLater();}
        auto *panel=new QWidget;
        auto *layout=new QVBoxLayout(panel);
        layout->setContentsMargins(6,4,6,6);layout->setSpacing(4);
        auto label=[&](QString text) {
            auto *l=new QLabel(text);
            l->setTextFormat(Qt::PlainText);l->setWordWrap(true);layout->addWidget(l);return l;
        };
        auto button=[&](QString text,auto fn) {
            auto *b=new QPushButton(text);layout->addWidget(b);
            connect(b,&QPushButton::clicked,b,fn);
        };
        label(name(kind))->setObjectName("PanelHeading");
        auto combo=[&]{
            auto *box=new QComboBox;
            box->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);
            layout->addWidget(box);return box;
        };
        if (kind=="level") {
            auto *scene=combo();
            scene->setAccessibleName("Scene");
            for (auto &path:projectScenes(manifest)) scene->addItem(path);
            scene->setCurrentIndex(scene->findText(node["scene"].toString()));
            connect(scene,&QComboBox::activated,scene,[this,scene]{field("scene",scene->currentText(),true);});
            button("Open Level",[this]{canvas->open();});
            label("End game → Completed\nFail level → Failed\nUnwired outcomes restart this level.");
            for (auto path:canvas->doors.value(node["scene"].toString())) label("Door → "+path);
        }
        if (kind!="level" && kind!="start" && kind!="exit")
            button(editLabel(kind)+"…",[this]{canvas->open();});
        if (kind=="credits") {
            label("Credits · one line per entry");
            auto *text=new QPlainTextEdit(node["title"].toString());
            text->setFixedHeight(92);layout->addWidget(text);
            connect(text,&QPlainTextEdit::textChanged,text,[this,text]{field("title",text->toPlainText());});
        } else if (node.contains("title")) {
            auto *title=new QLineEdit(node["title"].toString());title->setMaxLength(32);
            title->setPlaceholderText("Title");title->setAccessibleName("Title");layout->addWidget(title);
            connect(title,&QLineEdit::textEdited,title,[this](QString s){field("title",s);});
        }
        if (kind=="menu" || kind=="over" || kind=="splash") {
            if (node.contains("art")) {
                auto *image=label({});
                image->setPixmap(QPixmap::fromImage(picture(node)).scaledToWidth(92));image->setAlignment(Qt::AlignCenter);
                button("Remove Image",[this]{field("art",QJsonValue::Undefined,true);});
            }
            button("Choose Image…",[this]{
                loadImage(QFileDialog::getOpenFileName(this,"Choose Image",{},"Images (*.png *.jpg *.jpeg *.bmp)"));
            });
        }
        if (node.contains("ms")) {
            auto *time=new QSpinBox;time->setRange(100,60000);time->setSingleStep(100);time->setSuffix(" ms");
            time->setAccessibleName("Duration");time->setValue(node["ms"].toInt());layout->addWidget(time);
            connect(time,&QSpinBox::valueChanged,time,[this](int value){field("ms",value);});
            auto *skip=new QCheckBox("Allow skip");skip->setChecked(node["skip"].toBool(true));layout->addWidget(skip);
            connect(skip,&QCheckBox::toggled,skip,[this](bool on){field("skip",on);});
        }
        auto labels=outputs(node);
        for (int i=0;i<labels.size();++i) {
            if (node.contains("choices")) {
                auto *line=new QLineEdit(labels[i]);line->setMaxLength(26);
                line->setAccessibleName("Button "+QString::number(i+1));
                layout->addWidget(line);
                connect(line,&QLineEdit::textEdited,line,[this,i](QString text){
                    auto a=canvas->graph[canvas->current].toObject()["choices"].toArray();
                    a[i]=text;field("choices",a);
                });
            } else label(labels[i]);
            auto *dest=combo();dest->setAccessibleName(labels[i]+" destination");
            dest->addItem(kind=="level" ? "Restart level" : "Connect…","");
            const auto &graph=canvas->graph;
            for (auto it=graph.cbegin();it!=graph.cend();++it)
                if (it.key()!="start") dest->addItem(caption(it.value().toObject()),it.key());
            dest->setCurrentIndex(dest->findData(destination(node,i)));
            connect(dest,&QComboBox::activated,dest,[this,dest,i]{link(i,dest->currentData().toString());});
        }
        if (node.contains("choices")) {
            auto resize=[this](bool more) {
                auto g=canvas->graph;
                auto n=g[canvas->current].toObject();
                auto a=n["choices"].toArray(),links=n["to"].toArray();
                if (more) {a.append("New button");links.append("");}
                else {a.removeLast();links.removeLast();}
                n["choices"]=a;n["to"]=links;g[canvas->current]=n;change(g);
            };
            if (labels.size()<6) button("Add Button",[=]{resize(true);});
            if (labels.size()>1) button("Remove Last Button",[=]{resize(false);});
        }
        if (kind=="start") button("Title Menu Setup",[this]{titleMenu();});
        if (kind=="exit") label("Close Play Game or return to Picoware.");
        layout->addStretch();
        side->setWidget(panel);
    }
  public:
    FlowPanel() {
        setObjectName("GameFlow");
        setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Ignored);
        setFocusProxy(canvas);
        auto *outer=new QVBoxLayout(this);
        outer->setContentsMargins(5,3,5,4);outer->setSpacing(4);
        auto row=[&] {auto *layout=new QHBoxLayout;layout->setSpacing(3);outer->addLayout(layout);return layout;};
        auto *bar=row();
        auto button=[this](QHBoxLayout *layout,QString text,auto fn) {
            auto *b=new QPushButton(text);
            b->setAutoDefault(false);layout->addWidget(b);
            connect(b,&QPushButton::clicked,this,fn);return b;
        };
        auto *popup=new QMenu(add);
        add->setMenu(popup);add->setText("Add Node");add->setPopupMode(QToolButton::InstantPopup);
        bar->addWidget(add);
        connect(popup,&QMenu::aboutToShow,this,[this,popup]{
            popup->clear();
            populate(popup,position(canvas->graph[canvas->current].toObject())+QPointF(230,0));
        });
        auto *tools=new QToolButton;auto *commands=new QMenu(tools);
        tools->setText("Edit");tools->setMenu(commands);tools->setPopupMode(QToolButton::InstantPopup);
        bar->addWidget(tools);
        commands->addAction("Delete Node",this,[this]{erase();});
        commands->addAction("Revert Flow",this,[this]{reset(manifest);refresh();});
        undo=button(bar,"Undo",[this]{history(past,future);});
        redo=button(bar,"Redo",[this]{history(future,past);});
        bar->addStretch();
        button(bar,"Frame All",[this]{canvas->frame();});
        auto *body=new QHBoxLayout;
        outer->addLayout(body,1);
        body->addWidget(canvas,1);
        side->setWidgetResizable(true);
        tabs->setSizePolicy(QSizePolicy::Preferred,QSizePolicy::Ignored);
        tabs->setMaximumWidth(234);tabs->setMinimumWidth(135);
        tabs->addTab(side,"Inspector");
        tabs->addTab(scenes,"Scenes");
        scenes->setDragDropMode(QAbstractItemView::DragOnly);
        scenes->setDefaultDropAction(Qt::CopyAction);
        scenes->setToolTip("Drag a project scene into the graph or double-click to add it.");
        connect(tabs,&QTabWidget::currentChanged,this,[this](int index){
            if (index!=1) return;
            scenes->clear();
            for (auto path:projectScenes(manifest)) {
                auto *item=new QListWidgetItem(path,scenes);
                item->setData(Qt::UserRole,QFileInfo(manifest).absoluteDir().filePath(path));
            }
        });
        connect(scenes,&QListWidget::itemDoubleClicked,this,[this](QListWidgetItem *item){
            addNode("level",position(canvas->graph[canvas->current].toObject())+QPointF(230,0),item->text());
        });
        side->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        body->addWidget(tabs);
        auto *bottom=row();
        status->setTextFormat(Qt::PlainText);
        status->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
        bottom->addWidget(status,1);
        button(bottom,"Check",[this]{checkFlow();});
        save=button(bottom,"Save Flow",[this]{apply();});
        button(bottom,"Play Game",[this]{if (playGame) playGame();});
        canvas->inspect=[this]{inspect();};
        canvas->erase=[this]{erase();};
        canvas->open=[this]{
            const auto id=canvas->current;
            auto n=canvas->graph.value(id).toObject();
            const auto kind=n["kind"].toString();
            if (kind=="level") {
                if (openLevel) openLevel(n["scene"].toString());
            } else if (kind=="start" || kind=="exit") inspect();
            else if (editScreen(this,n)) {
                auto g=canvas->graph;g[id]=n;change(g);
            }
        };
        canvas->commit=[this](QJsonObject graph){change(graph,false);};
        canvas->edit=[this](int port,QString target){link(port,target);};
        canvas->menu=[this](QPoint at,QPointF pos){pie(at,pos);};
        canvas->drop=[this](QString path,QPointF pos,bool asset){
            if (!asset && path.endsWith(".picoscene",Qt::CaseInsensitive)) {
                auto relative=relativeProjectScene(manifest,path);
                if (relative.isEmpty()) {message("Drop a scene inside this project.");return;}
                addNode("level",pos,relative);
            } else {
                const auto id=canvas->hit(pos);
                const auto kind=canvas->graph.value(id).toObject()["kind"].toString();
                if (kind!="menu" && kind!="splash" && kind!="over") {message("Drop an image onto a menu or splash.");return;}
                canvas->current=id;inspect();
                if (asset && assetImage) {
                    const auto art=encodePicture(assetImage(path));
                    if (art.isEmpty()) message("Choose a billboard or a textured model.");
                    else field("art",art,true);
                } else loadImage(path);
            }
        };
    }
    void reset(const QString &path) override {
        manifest=path;
        loaded=false;
        past.clear();future.clear();
        initial={};canvas->graph={};canvas->doors.clear();canvas->current="start";
        if (changed) changed();
        if (isVisible() && !path.isEmpty()) refresh();
    }
    void refresh() override {
        if (manifest.isEmpty()) return;
        if (loaded) {updateDoors();inspect();canvas->update();return;}
        loaded=true;
        QFile f(manifest);
        if (!f.open(QIODevice::ReadOnly) || f.size()>manifestLimit) {
            message("Cannot read project.");return;
        }
        const auto header=QJsonDocument::fromJson(f.readAll()).object();
        initial=header["flow"].toObject();
        if (initial.isEmpty()) {
            PlayWorld world;
            world.entry=header["openingScene"].toString();
            QStringList queue{world.entry};
            while (!queue.isEmpty() && world.rooms.size()<127) {
                auto path=queue.takeFirst();
                if (world.rooms.contains(path)) continue;
                world.rooms.insert(path,Scene{});
                if (doors) queue+=doors({path}).value(path);
            }
            initial=defaults(world);
        }
        canvas->graph=initial;
        updateDoors();inspect();sync();canvas->frame();
    }
    bool pending() const override { return loaded && canvas->graph!=initial; }
    bool apply() override {
        if (!pending()) return true;
        const auto issue=check(canvas->graph,true);
        if (!issue.isEmpty()) {message(issue);return false;}
        initial=canvas->graph;sync();message("Saved to project");return true;
    }
};
}
FlowEditor *FlowEditor::create() {return new FlowPanel;}
