#pragma once
#include "node_graph.hpp"
#include "node_presets.hpp"
#include "pie_menu.hpp"
#include <QContextMenuEvent>
#include <QApplication>
#include <QDragEnterEvent>
#include <QKeyEvent>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QResizeEvent>
#include <QVBoxLayout>
#include <algorithm>
#include <functional>

namespace studio_nodes {
using namespace logic;
inline constexpr int widthNode = 166, heightNode = 90;
inline const QStringList titles{"Trigger", "Condition", "Action"};
inline const QColor colors[]{"#63d6bd", "#f0bf74", "#a9afff"};

inline QString valueHint(const Node &n) {
    if (n.op=="prompt") return "Interaction prompt";
    if (n.op=="go") return "Choose scene";
    if (n.op=="message" || n.op=="finish" || n.op=="fail") return "Message";
    if (n.op=="score" || n.op=="shield") return "Number (0–400)";
    if (n.op=="heal") return "Amount (1–50)";
    return "Item name";
}

inline const QRectF valueBox(12,59,widthNode-24,25);
inline QRectF operationBox(const Node &n) {
    return QRectF(12,n.takesValue() ? 31 : 41,widthNode-24,n.takesValue() ? 25 : 32);
}

inline QRectF bounds(const Graph &graph) {
    QRectF box;
    for (const auto &n : graph) box |= QRectF(n.pos,QSizeF(widthNode,heightNode));
    return box;
}

class Canvas final : public QWidget {
  public:
    Graph graph;
    QSet<int> selected;
    std::function<void()> changed;
    std::function<void(QMenu &,QHash<PieCommand,QAction *> &,QPoint)> addPieCommands;
    std::function<void(QString)> report;
    // A prop is a projection of one ObjectEvent. Its host supplies the
    // legal operations and commits edits directly to scene history.
    struct EventTools {
        std::function<void(int,QPoint)> menu;
        std::function<void(int,QString)> value;
        std::function<void()> remove;
    };
    std::optional<EventTools> eventTools;
    PresetBrowser *library = nullptr;
    QVector<Graph> undo, redo;
    QList<QStringList> choices;
    QPushButton *start = new QPushButton("+ Add Rule",this);

    Canvas() {
        setMinimumSize(180,96);
        setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Expanding);
        setAccessibleName("Gameplay nodes");
        setFocusPolicy(Qt::StrongFocus);
        setMouseTracking(true);
        setAcceptDrops(true);
        auto *layout=new QVBoxLayout(this);
        layout->setContentsMargins(0,34,0,0);
        layout->addWidget(start,0,Qt::AlignCenter);
        edit->hide();
        edit->setAccessibleName("Node value");
        edit->installEventFilter(this);
        connect(edit,&QLineEdit::returnPressed,this,[this]{setFocus();});
        connect(edit,&QLineEdit::textEdited,this,[this](const QString &text){
            if (editing<0) return;
            if (eventTools) return;
            graph[editing].value=text.trimmed();
            changed();
            update();
        });
    }
    // Keep the draft live for Save and Play, but record a whole edit as one undo.
    void finishEdit(bool cancel=false) {
        if (editing<0) return;
        const int i=editing;
        editing=-1;
        if (eventTools) {
            const auto value=edit->text().trimmed();
            edit->hide();
            if (!cancel && graph[i].value!=value) eventTools->value(i,value);
            return;
        }
        if (cancel) graph=beforeEdit;
        else if (graph[i].value!=beforeEdit[i].value) checkpoint(beforeEdit);
        beforeEdit.clear();
        edit->hide();
        changed();
        update();
    }
    void changeOperation(int i,const QString &op) {
        if (i<0 || graph[i].op==op) return;
        checkpoint();
        auto &n=graph[i];
        const bool keep=n.takesValue() && valueHint(n)==valueHint(Node{n.type,op});
        n.op=op;
        if (!n.takesValue()) n.value.clear();
        else if (!keep) n.value=defaultValue(op);
        refresh();
    }
    int current() const { return selected.size()==1 ? *selected.begin() : -1; }
    void checkpoint() { if (!eventTools) checkpoint(graph); }
    void checkpoint(const Graph &before) {
        if (undo.size()>=60) undo.removeFirst();
        undo << before;
        redo.clear();
    }
    void history(bool back) {
        finishEdit();
        auto &from = back ? undo : redo;
        if (from.isEmpty()) return;
        (back ? redo : undo) << graph;
        graph = from.takeLast();
        selected.clear();
        refresh();
    }
    void refresh() {
        wiring=false;
        picker->hide();
        start->setVisible(graph.isEmpty());
        report({});
        changed();
        update();
    }
    void frame() {
        auto box=bounds(graph);
        for (const auto &group:groupFrames()) box|=group;
        box.adjust(-18,-10,18,10);
        zoom = std::clamp(std::min(width()/box.width(),height()/box.height()),.08,1.15);
        offset = rect().center() - box.center()*zoom;
        positionEdit();
        update();
    }
    void focusNode(int i) {
        if (i<0) return;
        zoom=std::min({1.45,width()/(widthNode+24.),height()/(heightNode+18.)});
        offset=rect().center()-(graph[i].pos+QPointF(widthNode/2,heightNode/2))*zoom;
        update();
    }
    void append(Graph part, const QString &name = {}, std::optional<QPointF> drop = {}) {
        if (part.isEmpty()) return;
        checkpoint();
        auto box = bounds(graph);
        const auto origin = graph.isEmpty() ? QPointF() : QPointF(box.left(),box.bottom()+74);
        const QPointF delta = drop ? *drop-bounds(part).center() : origin-bounds(part).topLeft();
        int base = graph.size();
        selected.clear();
        for (auto n : part) {
            n.pos += delta;
            if (n.input>=0) n.input+=base;
            n.group = name.isEmpty() ? 0 : base+1;
            n.name = name;
            selected.insert(graph.size());
            graph << n;
        }
        if (!drop) frame();
        refresh();
        setFocus();
    }
    void addNode(Type type, QString op, QPointF pos, int source, bool upstream=false) {
        checkpoint();
        Node n{type,op,{},pos};
        if (n.takesValue()) n.value = defaultValue(op);
        if (upstream) {
            // Dropping a condition onto a direct trigger-to-action link inserts it in the path.
            const int previous=graph[source].input;
            if (previous>=0 && accepts(graph[previous].type,type)) n.input=previous;
            graph[source].input=graph.size();
        }
        else if (source>=0 && accepts(graph[source].type,type)) n.input=source;
        selected = {int(graph.size())};
        graph << n;
        if (!rect().contains(QRectF(offset+pos*zoom,QSizeF(widthNode,heightNode)*zoom).toAlignedRect()))
            frame();
        refresh();
        setFocus();
    }
    static QString defaultValue(const QString &op) {
        if (op=="score" || op=="shield" || op=="heal") return "1";
        if (op=="message") return "Ready!";
        if (op=="fail") return "Game over";
        if (op=="finish") return "You win!";
        return "Key";
    }
    void erase() {
        if (selected.isEmpty()) return;
        if (eventTools) {eventTools->remove();return;}
        checkpoint();
        QList<int> order;
        for (int i=0;i<graph.size();++i) if (!selected.contains(i)) order << i;
        graph = subset(graph,order);
        selected.clear();
        refresh();
    }
    int neighbor(int step) const {
        int i = current();
        if (i<0 || graph[i].type!=Action) return -1;
        for (i+=step;i>=0 && i<graph.size();i+=step)
            if (graph[i].type==Action) return i;
        return -1;
    }
    void reorder(int step) {
        const int to=neighbor(step);
        if (to<0) return;
        checkpoint();
        QList<int> order;
        for (int i=0;i<graph.size();++i) order << i;
        order.swapItemsAt(current(),to);
        graph=subset(graph,order);
        selected={to};
        refresh();
    }
    QPointF world(QPointF p) const { return (p-offset)/zoom; }
    QPointF freePosition(QPointF p) const {
        while (std::any_of(graph.cbegin(),graph.cend(),[&](const Node &n) {
            return std::abs(n.pos.x()-p.x())<widthNode+14 && std::abs(n.pos.y()-p.y())<heightNode+14;
        })) p.ry()+=118;
        return p;
    }
  private:
    QMenu *picker = new QMenu(this);
    QLineEdit *edit = new QLineEdit(this);
    int editing=-1;
    Graph beforeEdit;
    bool eventFilter(QObject *obj,QEvent *event) override {
        if (obj==edit && editing>=0) {
            if (event->type()==QEvent::FocusOut &&
                static_cast<QFocusEvent*>(event)->reason()!=Qt::PopupFocusReason) finishEdit();
            if ((event->type()==QEvent::KeyPress || event->type()==QEvent::ShortcutOverride) &&
                static_cast<QKeyEvent*>(event)->key()==Qt::Key_Escape) {
                event->accept();
                if (event->type()==QEvent::KeyPress) {finishEdit(true);setFocus();}
                return true;
            }
        }
        return QWidget::eventFilter(obj,event);
    }
    void positionEdit() {
        if (editing<0) return;
        const auto center=offset+(graph[editing].pos+valueBox.center())*zoom;
        const int w=std::min(width(),std::max(172,int(valueBox.width()*zoom)));
        const int h=edit->sizeHint().height();
        edit->setGeometry(std::clamp(int(center.x())-w/2,0,width()-w),
                          std::clamp(int(center.y())-h/2,0,height()-h),w,h);
    }
    void editValue(int i) {
        if (eventTools && graph[i].op=="go") {
            eventTools->menu(i,mapToGlobal(last.toPoint()));
            return;
        }
        if (eventTools) edit->setMaxLength(graph[i].op=="prompt" ? 24 :
            graph[i].op=="has" || graph[i].op=="give" ? 28 : 80);
        else beforeEdit=graph;
        editing=i;
        edit->setText(graph[i].value);
        edit->setPlaceholderText(valueHint(graph[i]));
        positionEdit();
        edit->show();
        edit->setFocus();
        edit->selectAll();
    }
    double zoom=1.;
    QPointF offset, press, last;
    bool panning=false, moving=false, boxing=false, wiring=false, fromInput=false, pressedNode=false;
    int wire=-1;
    bool compatible(Type type) const {
        if (eventTools) return false;
        return fromInput ? accepts(type,graph[wire].type) : accepts(graph[wire].type,type);
    }
    int target(QPointF pt) const {
        const int socketIndex=port(pt,!fromInput);
        return socketIndex>=0 ? socketIndex : hit(pt);
    }
    void pickOperation(int i) {
        if (eventTools) {eventTools->menu(i,mapToGlobal(last.toPoint()));return;}
        picker->clear();
        const auto &n=graph[i];
        for (const auto &op:choices[n.type]) {
            auto *action=picker->addAction(caption(op),this,[this,i,op]{changeOperation(i,op);});
            action->setCheckable(true);
            action->setChecked(n.op==op);
        }
        picker->popup(mapToGlobal((offset+(n.pos+operationBox(n).bottomLeft())*zoom).toPoint()));
    }
    void extendWire(bool clicked,bool actionsOnly=false) {
        picker->clear();
        const int source=wire;
        const bool upstream=fromInput;
        const auto pos=freePosition(clicked ? graph[wire].pos+QPointF(upstream ? -222 : 222,0) :
                                    world(last)-QPointF(upstream ? widthNode : 0,54));
        for (Type type : {Trigger,Condition,Action}) {
            if (!compatible(type) || (actionsOnly && type!=Action)) continue;
            const bool replace=upstream && graph[source].input>=0 &&
                               !accepts(graph[graph[source].input].type,type);
            picker->addSection((replace ? "Replace input with " : "Add ")+titles[type]);
            for (const auto &op:choices[type])
                picker->addAction(caption(op),this,[=]{addNode(type,op,pos,source,upstream);});
        }
        picker->popup(mapToGlobal(last.toPoint()));
    }
    void finishWire() {
        const auto pt=world(last);
        const int dest=target(pt);
        const bool clicked=(last-press).manhattanLength()<QApplication::startDragDistance();
        if (eventTools) {
            refresh();
            if (clicked || dest<0) eventTools->menu(fromInput ? wire : -1,mapToGlobal(last.toPoint()));
            else report("All actions on this object share the same condition.");
            return;
        }
        if (clicked || (dest<0 && port(pt,fromInput)<0)) {
            refresh();
            extendWire(clicked);
        } else if (dest>=0 && compatible(graph[dest].type)) {
            const int from=fromInput ? dest : wire, to=fromInput ? wire : dest;
            if (graph[to].input!=from) {checkpoint();graph[to].input=from;}
            selected={to};
            refresh();
        } else {
            refresh();
            report("Use a highlighted node or drop on empty space to add one.");
        }
    }
    void dragEnterEvent(QDragEnterEvent *e) override {
        if (library && e->source()==library->list && library->current() && library->current()->available && !library->current()->object())
            e->acceptProposedAction();
    }
    void dropEvent(QDropEvent *e) override {
        if (!library || e->source()!=library->list) return;
        const auto *preset=library->current();
        if (!preset || !preset->available || preset->object()) return;
        append(decode(preset->data.toArray()),preset->name,world(e->position()));
        library->used(*preset);
        e->acceptProposedAction();
    }
    QMap<int,QRectF> groupFrames() const {
        QMap<int,QRectF> frames;
        for (const auto &n:graph)
            if (n.group) frames[n.group] |= QRectF(n.pos,QSizeF(widthNode,heightNode));
        for (auto &frame:frames) frame.adjust(-20,-36,20,16);
        return frames;
    }
    QPointF socket(int i,bool input) const {
        return graph[i].pos+QPointF(input ? 0 : widthNode,54);
    }
    int port(QPointF p,bool input) const {
        for (int i=graph.size()-1;i>=0;--i) {
            if (graph[i].type==(input ? Trigger : Action)) continue;
            if (QLineF(p,socket(i,input)).length()<=std::max(11.,6./zoom)) return i;
        }
        return -1;
    }
    int hit(QPointF p) const {
        for (int i=graph.size()-1;i>=0;--i)
            if (QRectF(graph[i].pos,QSizeF(widthNode,heightNode)).contains(p)) return i;
        return -1;
    }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.fillRect(rect(),QColor("#151c23"));
        p.setPen(QPen(QColor("#32404b"),1.7,Qt::SolidLine,Qt::RoundCap));
        double gap=20*zoom;
        while (gap<12) gap*=2;
        for (double x=std::fmod(offset.x(),gap);x<width();x+=gap)
            for (double y=std::fmod(offset.y(),gap);y<height();y+=gap) p.drawPoint(QPointF(x,y));
        if (graph.isEmpty()) {
            p.setPen(QColor("#e4eef0"));
            QFont f=font(); f.setBold(true); f.setPixelSize(18); p.setFont(f);
            p.drawText(rect().translated(0,-20),Qt::AlignCenter,eventTools ? "Add object logic" : width()<250 ? "First rule" : "Create your first rule");
            return;
        }
        p.setRenderHint(QPainter::Antialiasing);
        p.translate(offset); p.scale(zoom,zoom);
        const auto frames=groupFrames();
        QMap<int,QString> labels;
        for (const auto &n:graph) if (n.group) labels[n.group]=n.name;
        for (auto it=frames.cbegin();it!=frames.cend();++it) {
            const auto r=it.value();
            p.setBrush(QColor(87,118,144,36));p.setPen(QColor("#53697b"));
            p.drawRoundedRect(r,10,10);
            p.setPen(QColor("#c5d8e6"));
            p.drawText(int(r.left()+14),int(r.top()+23),
                       p.fontMetrics().elidedText(labels[it.key()],Qt::ElideRight,int(r.width()-24)));
        }
        auto link=[&](QPointF a,QPointF b,QColor color) {
            const QPointF tangent(std::max(35.,std::abs(a.x()-b.x())*.5),0);
            QPainterPath path(a);path.cubicTo(a+tangent,b-tangent,b);
            p.setBrush(Qt::NoBrush);p.setPen(QPen(color,2.4));p.drawPath(path);
        };
        const auto pt=world(last);
        const int dest=wiring ? target(pt) : -1;
        const bool snap=dest>=0 && compatible(graph[dest].type);
        const int hover=underMouse() && !wiring && !moving && !boxing ? hit(pt) : -1;
        QSet<int> connected;
        for (int i=0;i<graph.size();++i) {
            int from=graph[i].input;
            if (from<0) continue;
            connected.insert(from);
            auto color=colors[graph[from].type];
            if (wiring && (fromInput ? wire : dest)==i) color.setAlpha(70);
            link(socket(from,false),socket(i,true),color);
        }
        if (wiring) {
            const auto startPoint=socket(wire,fromInput);
            const auto end=snap ? socket(dest,!fromInput) : pt;
            link(fromInput ? end : startPoint,fromInput ? startPoint : end,
                 snap ? QColor("#83f3c1") : dest>=0 ? QColor("#ff8e86") : Qt::white);
        }
        int order=0;
        for (int i=0;i<graph.size();++i) {
            const auto &n=graph[i];
            const auto color=colors[n.type];
            const QRectF box(n.pos,QSizeF(widthNode,heightNode));
            const bool available=wiring && compatible(n.type);
            const bool active=wiring && dest==i;
            QColor outline=selected.contains(i) ? QColor("#ffcf83") : QColor("#4b5969");
            if (available) outline=QColor("#83f3c1");
            else if (active && i!=wire) outline=QColor("#ff8e86");
            p.setBrush(active && snap ? QColor("#25453f") : QColor("#252f3a"));
            p.setPen(QPen(outline,active ? 3. : available || selected.contains(i) ? 2. : 1.));
            p.drawRoundedRect(box,7,7);
            p.save();p.translate(n.pos);
            p.setPen(Qt::NoPen);p.setBrush(QColor(color.red(),color.green(),color.blue(),38));
            p.drawRoundedRect(QRectF(1,1,widthNode-2,27),6,6);
            QFont f=font();f.setPixelSize(12);f.setBold(true);p.setFont(f);
            p.setPen(color);p.drawText(13,19,titles[n.type].toUpper());
            if (n.type==Action && !eventTools) p.drawText(QRect(90,0,63,28),Qt::AlignRight|Qt::AlignVCenter,QString("#%1").arg(++order));
            auto field=[&](QRectF r,QString text,bool dropdown) {
                const bool hot=i==hover && r.contains(pt-n.pos);
                p.setPen(hot ? color : QColor("#3c4b5a"));
                p.setBrush(hot ? QColor("#334557") : QColor("#18222c"));
                p.drawRoundedRect(r,4,4);
                f.setBold(dropdown);f.setPixelSize(13);p.setFont(f);
                p.setPen(dropdown ? QColor("#f0f5ff") : QColor("#c6d9ec"));
                const auto label=r.adjusted(7,0,-22,0);
                p.drawText(label,Qt::AlignVCenter,p.fontMetrics().elidedText(text,Qt::ElideRight,int(label.width())));
                const QPointF icon(r.right()-12,r.center().y());
                p.setPen(QPen(color,1.8,Qt::SolidLine,Qt::RoundCap));
                if (dropdown) {
                    p.drawPolyline(QPolygonF{icon+QPointF(-4,-2),icon+QPointF(0,2),icon+QPointF(4,-2)});
                } else {
                    p.drawLine(icon+QPointF(-4,4),icon+QPointF(3,-3));
                    p.drawLine(icon+QPointF(3,-5),icon+QPointF(5,-3));
                }
            };
            field(operationBox(n),caption(n.op),true);
            if (n.takesValue()) field(valueBox,n.value.isEmpty() ? valueHint(n) : n.value,false);
            p.restore();
            auto drawSocket=[&](bool input,QColor fill,bool loose) {
                const auto center=socket(i,input);
                const bool hot=available && input!=fromInput;
                if (hot || (underMouse() && QLineF(pt,center).length()<11)) {
                    p.setBrush(Qt::NoBrush);
                    p.setPen(QPen(hot ? QColor("#83f3c1") : fill,2));
                    p.drawEllipse(center,11,11);
                }
                p.setPen(QPen(QColor("#101820"),1.8));
                p.setBrush(loose ? QColor("#ff958a") : fill);
                p.drawEllipse(center,8,8);
                if (!input || loose) {
                    p.drawLine(center-QPointF(3.5,0),center+QPointF(3.5,0));
                    p.drawLine(center-QPointF(0,3.5),center+QPointF(0,3.5));
                }
            };
            if (n.type!=Trigger) drawSocket(true,n.input<0 ? color : colors[graph[n.input].type],n.input<0);
            if (n.type!=Action) drawSocket(false,color,!connected.contains(i));
        }
        if (boxing) {
            p.setBrush(QColor(120,196,255,36));p.setPen(QPen(QColor("#91c8ff"),1,Qt::DashLine));
            p.drawRect(QRectF(world(press),world(last)).normalized());
        }
    }
    void resizeEvent(QResizeEvent *event) override {
        // A dock can change aspect ratio completely when moved to another edge.
        if (event->size()!=event->oldSize()) frame();
    }
    void wheelEvent(QWheelEvent *e) override {
        const auto anchor=world(e->position());
        zoom=std::clamp(zoom*std::pow(1.15,e->angleDelta().y()/120.),.08,2.5);
        offset=e->position()-anchor*zoom;
        positionEdit();
        update();
    }
    void duplicateNodes() {
        if (selected.isEmpty()) return;
        checkpoint();
        // Preserve action order. Shared inputs outside the selection stay connected.
        auto order=selected.values();
        std::sort(order.begin(),order.end());
        QHash<int,int> copies;
        const double top=bounds(graph).bottom()+74;
        double first=top;
        for (int i:order) {
            copies.insert(i,graph.size()+copies.size());
            first=std::min(first,graph[i].pos.y());
        }
        selected.clear();
        for (int i:order) {
            auto n=graph[i];
            n.pos.ry()+=top-first;
            n.input=copies.value(n.input,n.input);
            n.group=0;
            n.name.clear();
            selected.insert(graph.size());
            graph.append(n);
        }
        frame();
        refresh();
    }
    void addAt(Type type,QPointF point) {
        picker->clear();
        const auto pos=freePosition(world(point)-QPointF(widthNode/2,heightNode/2));
        for (const auto &op:choices[type])
            picker->addAction(caption(op),this,[=]{addNode(type,op,pos,-1);});
        picker->popup(mapToGlobal(point.toPoint()));
    }
    void addRuleAt(QPointF point) {
        auto rule=fromRules(QJsonArray{QJsonArray{"start","always","","message","Ready!"}});
        auto box=bounds(rule);
        box.moveCenter(world(point));
        for (const auto &n:graph)
            if (box.adjusted(-14,-14,14,14).intersects(QRectF(n.pos,QSizeF(widthNode,heightNode)))) {
                append(rule);
                return;
            }
        append(rule,{},box.center());
        if (!rect().contains(QRectF(offset+box.topLeft()*zoom,box.size()*zoom).toAlignedRect())) frame();
    }
    void openPie(int i,QPointF point) {
        if (wiring || panning || moving || boxing) return;
        last=point;
        if (i<0) selected.clear();
        else if (!selected.contains(i)) selected={i};
        refresh();
        using C=PieCommand;
        QMenu commands;
        QHash<C,QAction *> actions;
        actions[C::FrameAll]=commands.addAction("Frame All",this,&Canvas::frame);
        actions[C::FrameAll]->setEnabled(!graph.isEmpty());
        if (i>=0) {
            actions[C::Edit]=commands.addAction("Edit",this,[this,i]{
                if (graph[i].takesValue()) editValue(i);
                else pickOperation(i);
            });
            actions[C::Delete]=commands.addAction("Delete",this,&Canvas::erase);
        }
        if (!eventTools && i>=0) {
            actions[C::Frame]=commands.addAction("Frame",this,[this,i]{focusNode(i);});
            actions[C::Duplicate]=commands.addAction("Duplicate",this,&Canvas::duplicateNodes);
            actions[C::AddConnected]=commands.addAction("Add Connected",this,[this,i]{
                // An action has no output. Branch from its source or fill a missing input.
                const bool branch=graph[i].type==Action && graph[i].input>=0;
                wire=branch ? graph[i].input : i;
                fromInput=graph[wire].type==Action;
                extendWire(true,branch);
            });
        } else if (!eventTools) {
            actions[C::AddRule]=commands.addAction("Add Rule",this,[this,point]{addRuleAt(point);});
            actions[C::Trigger]=commands.addAction("Trigger",this,[this,point]{addAt(Trigger,point);});
            actions[C::Condition]=commands.addAction("Condition",this,[this,point]{addAt(Condition,point);});
            actions[C::Action]=commands.addAction("Action",this,[this,point]{addAt(Action,point);});
        }
        const auto global=mapToGlobal(point.toPoint());
        if (addPieCommands) addPieCommands(commands,actions,global);
        const auto context=eventTools ? PieContext::ObjectNode : i<0 ? PieContext::Graph : PieContext::SceneNode;
        showPieMenu(this,global,context,actions);
    }
    void keyboardPie() {
        int i=selected.isEmpty() ? -1 : *std::min_element(selected.begin(),selected.end());
        openPie(i,i<0 ? QPointF(rect().center()) : offset+(graph[i].pos+QPointF(widthNode/2,15))*zoom);
    }
    void contextMenuEvent(QContextMenuEvent *e) override {
        if (e->reason()==QContextMenuEvent::Keyboard) keyboardPie();
        e->accept();
    }
    void mousePressEvent(QMouseEvent *e) override {
        setFocus();
        pressedNode=false;
        press=last=e->position();
        auto pt=world(press);
        if (e->button()==Qt::MiddleButton) {panning=true;setCursor(Qt::ClosedHandCursor);return;}
        const int in=port(pt,true),out=port(pt,false);
        if (e->button()==Qt::RightButton) {
            if (wiring) {refresh();return;}
            if (in<0 && out<0) {openPie(hit(pt),last);return;}
            if (eventTools) {
                if (in>=0) eventTools->menu(in,mapToGlobal(last.toPoint()));
                return;
            }
            if (in>=0 && graph[in].input>=0) {
                checkpoint();graph[in].input=-1;refresh();
            }
            return;
        }
        if (e->button()!=Qt::LeftButton) return;
        if (in>=0 || out>=0) {
            wiring=true;
            fromInput=in>=0;
            wire=fromInput ? in : out;
            if (eventTools) report("Drop on empty space to add an action. Esc cancels.");
            else report("Drop on a highlighted node or empty space to add one. Esc cancels.");
            update();return;
        }
        const int index=hit(pt);
        if (index<0) {
            selected.clear();
            const auto frames=groupFrames();
            for (auto it=frames.cbegin();it!=frames.cend();++it) {
                if (!QRectF(it->topLeft(),QSizeF(it->width(),34)).contains(pt)) continue;
                for (int i=0;i<graph.size();++i)
                    if (graph[i].group==it.key()) selected.insert(i);
                break;
            }
            boxing=selected.isEmpty();
        } else if (e->modifiers() & (Qt::ShiftModifier|Qt::ControlModifier)) {
            if (selected.contains(index)) selected.remove(index);
            else selected.insert(index);
        } else if (!selected.contains(index)) selected={index};
        pressedNode=!selected.isEmpty();
        refresh();
    }
    void mouseMoveEvent(QMouseEvent *e) override {
        auto delta=e->position()-last;
        last=e->position();
        if (panning) offset+=delta;
        else if (pressedNode && (e->buttons() & Qt::LeftButton) && !selected.isEmpty()) {
            if (!moving) {
                if ((last-press).manhattanLength()<QApplication::startDragDistance()) return;
                checkpoint();
                delta=last-press;
                moving=true;
                setCursor(Qt::ClosedHandCursor);
            }
            for (int i:selected) graph[i].pos+=delta/zoom;
        } else if (!wiring && !boxing) {
            const auto pt=world(last);
            const int i=hit(pt);
            const bool field=i>=0 && (operationBox(graph[i]).contains(pt-graph[i].pos) ||
                (graph[i].takesValue() && valueBox.contains(pt-graph[i].pos)));
            setCursor(port(pt,true)>=0 || port(pt,false)>=0 ? Qt::CrossCursor :
                      field ? Qt::PointingHandCursor : i>=0 ? Qt::OpenHandCursor : Qt::ArrowCursor);
        }
        update();
    }
    void leaveEvent(QEvent *) override { update(); }
    void mouseDoubleClickEvent(QMouseEvent *e) override {
        const auto point=world(e->position());
        const int i=hit(point);
        if (e->button()==Qt::LeftButton && i>=0 && point.y()-graph[i].pos.y()<=28) {
            selected={i};
            refresh();
            focusNode(i);
        } else QWidget::mouseDoubleClickEvent(e);
    }
    void mouseReleaseEvent(QMouseEvent *e) override {
        last=e->position();
        if (panning) {panning=false;unsetCursor();return;}
        if (e->button()!=Qt::LeftButton) return;
        if (wiring) {finishWire();return;}
        if (boxing) {
            const auto box=QRectF(world(press),world(last)).normalized();
            for (int i=0;i<graph.size();++i)
                if (box.intersects(QRectF(graph[i].pos,QSizeF(widthNode,heightNode)))) selected.insert(i);
            boxing=false;
            refresh();
        }
        else if (pressedNode && !moving && !(e->modifiers() & (Qt::ShiftModifier|Qt::ControlModifier))) {
            const int i=hit(world(last));
            if (i>=0 && selected.contains(i) && hit(world(press))==i) {
                if (current()!=i) {selected={i};refresh();}
                const auto &n=graph[i];
                const auto pt=world(last)-n.pos;
                if (operationBox(n).contains(pt)) pickOperation(i);
                else if (n.takesValue() && valueBox.contains(pt)) editValue(i);
            }
        }
        if (moving) {moving=false;unsetCursor();refresh();}
        pressedNode=false;
        update();
    }
    bool event(QEvent *event) override {
        if (event->type()==QEvent::ShortcutOverride) {
            auto *key=static_cast<QKeyEvent*>(event);
            if ((wiring && key->key()==Qt::Key_Escape) ||
                (key->matches(QKeySequence::Undo) && !undo.isEmpty()) ||
                (key->matches(QKeySequence::Redo) && !redo.isEmpty()) ||
                key->matches(QKeySequence::Delete) || key->matches(QKeySequence::SelectAll)) {
                event->accept();
                return true;
            }
        }
        return QWidget::event(event);
    }
    void keyPressEvent(QKeyEvent *e) override {
        if (e->key()==Qt::Key_Menu || (e->key()==Qt::Key_F10 && e->modifiers().testFlag(Qt::ShiftModifier))) {
            if (!e->isAutoRepeat()) keyboardPie();
            return;
        }
        if (wiring && e->key()==Qt::Key_Escape) {refresh();return;}
        if (e->matches(QKeySequence::Undo)) {history(true);return;}
        if (e->matches(QKeySequence::Redo)) {history(false);return;}
        if (e->matches(QKeySequence::SelectAll)) {
            for (int i=0;i<graph.size();++i) selected.insert(i);
            refresh();
        } else if (e->key()==Qt::Key_Delete || e->key()==Qt::Key_X) erase();
        else if (e->key()==Qt::Key_F) focusNode(current());
        else if (e->key()==Qt::Key_Home) frame();
        else QWidget::keyPressEvent(e);
    }
};
} // namespace studio_nodes
