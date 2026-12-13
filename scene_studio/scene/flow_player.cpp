#include "game_flow.hpp"
#include "viewport.hpp"
#include "tile_workspace.hpp"
#include <QDialog>
#include <QKeyEvent>
#include <QPainter>
#include <QVBoxLayout>

namespace flow {
void paintScreen(QPainter &p,const QJsonObject &screen,const QImage &art,int choice,double t) {
    const auto kind=screen["kind"].toString();
    p.setClipRect(0,0,320,320);
    p.fillRect(0,0,320,320,QColor("#101c22"));
    if (!art.isNull()) p.drawImage(0,0,art);
    auto font=p.font();
    font.setPixelSize(13);
    font.setBold(true);
    p.setFont(font);
    const auto title=screen["title"].toString();
    const auto gold=QColor("#ffeb88");
    auto caption=[&](QString text,int y,QColor color=Qt::white) {
        QRect r(0,y,320,17);
        p.setPen(Qt::black);
        p.drawText(r.translated(1,1),Qt::AlignCenter,text);
        p.setPen(color);
        p.drawText(r,Qt::AlignCenter,text);
    };
    if (kind=="menu" || kind=="over") {
        caption(title,46,gold);
        const auto labels=outputs(screen);
        for (int i=0;i<labels.size();++i) {
            int y=172-16*labels.size()+32*i;
            p.fillRect(32,y,256,28,i==choice ? QColor("#208280") : QColor("#182530"));
            caption(labels[i],y+6,i==choice ? gold : QColor(Qt::white));
        }
    } else if (kind=="credits") {
        const auto lines=title.split('\n');
        int y=314-int((306+24*lines.size())*t);
        for (const auto &line:lines) { if (y>=0 && y<=300) caption(line,y); y+=24; }
    } else if (kind=="fade") {
        p.fillRect(0,0,320,320,Qt::black);
        p.setOpacity(1-qAbs(2*t-1));
        caption(title,150);
    } else caption(title,art.isNull()?150:268);
}

namespace {
class GameWindow final : public QDialog {
    PlayWorld &world;
    const Library &library;
    QVBoxLayout *stack;
    QWidget *level=nullptr;
    QTimer clock;
    QElapsedTimer elapsed;
    QJsonObject screen;
    QString kind;
    QImage art;
    int choice=0;
    bool advancing=false;

    void completed(const QString &room,bool failed) {
        if (advancing) return;
        advancing=true;
        const auto id=levelId(world.flow,room);
        const auto node=id.isEmpty() ? screen : world.flow[id].toObject();
        auto next=destination(node,failed ? 1 : 0);
        if (next.isEmpty()) next=levelId(world.flow,node["scene"].toString());
        // Retire the current view after its key event has returned.
        QTimer::singleShot(0,this,[this,next]{visit(next);});
    }
    void visit(const QString &id) {
        advancing=false;
        clock.stop();
        delete level;
        level=nullptr;
        choice=0;
        screen=world.flow[id].toObject();
        kind=screen["kind"].toString();
        art=picture(screen);
        if (kind=="exit") { accept(); return; }
        if (kind=="level") {
            const auto path=screen["scene"].toString();
            auto &room=world.rooms[path];
            if (room.tiles) {
                level=playTileLevel(*room.tiles,this,[this,path](bool failed){completed(path,failed);});
            } else {
                auto *view=new Preview(room,library);
                level=view;
                view->setParent(this);
                view->resetScene();
                view->world=world;
                view->world.entry=path;
                view->levelEnded=[this](const QString &room,bool failed){completed(room,failed);};
                view->setMode(Preview::Playing);
            }
            stack->addWidget(level);
            level->show();
            level->setFocus();
        } else {
            setFocus();
            elapsed.start();
            if (kind=="fade" || kind=="splash" || kind=="credits") clock.start();
        }
        update();
    }
    void keyPressEvent(QKeyEvent *event) override {
        if (level || event->key()==Qt::Key_Escape) { QDialog::keyPressEvent(event); return; }
        if (event->isAutoRepeat()) return;
        const auto key=event->key();
        if (key==Qt::Key_Return || key==Qt::Key_Enter || key==Qt::Key_Space) {
            if (screen["skip"].toBool(true)) visit(destination(screen,choice));
        } else if (kind=="menu" || kind=="over") {
            const auto count=outputs(screen).size();
            if (key==Qt::Key_Up || key==Qt::Key_Down) {
                choice=(choice+count+(key==Qt::Key_Up ? -1 : 1))%count;
                update();
            }
        }
    }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.fillRect(rect(),Qt::black);
        if (level) return;
        const int size=qMin(width(),height());
        p.translate((width()-size)/2,(height()-size)/2);
        p.scale(size/320.,size/320.);
        const double t=qBound(0.,double(elapsed.elapsed())/qMax(1,screen["ms"].toInt()),1.);
        paintScreen(p,screen,art,choice,t);
    }

  public:
    GameWindow(QWidget *parent,PlayWorld &source,const Library &assets)
        : QDialog(parent), world(source), library(assets), stack(new QVBoxLayout(this)) {
        setWindowTitle("Play Game");
        setObjectName("GameFlowPlayer");
        resize(560,560);
        stack->setContentsMargins(0,0,0,0);
        clock.setInterval(33);
        connect(&clock,&QTimer::timeout,this,[this] {
            if (elapsed.elapsed()>=screen["ms"].toInt()) visit(destination(screen,0));
            else if (kind!="splash") update();
        });
        QTimer::singleShot(0,this,[this]{visit(destination(world.flow["start"].toObject(),0));});
    }
};
}

void play(QWidget *parent, PlayWorld &world, const Library &library) {
    if (world.flow.isEmpty()) world.flow=defaults(world);
    GameWindow window(parent,world,library);
    window.exec();
}
}
