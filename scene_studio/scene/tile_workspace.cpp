#include "gameplay.hpp"
#include "tile_workspace.hpp"
#include "pie_menu.hpp"
#include <QToolBar>
#include <QActionGroup>
#include "viewport_shading.hpp"
#include <QToolButton>
#include <QContextMenuEvent>
#include <QMenu>
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QElapsedTimer>
#include <QLineEdit>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QShortcut>
#include "pickup_sound.hpp"
#include <QTimer>
#include <QVBoxLayout>
#include <optional>

namespace {
const QColor ink("#16272f"), floorA("#253a42"), floorB("#283e46"), wall("#46676c"), cap("#739798");
const QColor palette[] = {Qt::transparent, QColor("#fff2c9"), QColor("#edb44e"), QColor("#59bba8")};

void sprite(QPainter &p, QRect area, const QString &frame) {
    for (int y=0; y<8; ++y) for (int x=0; x<8; ++x) {
        const int color = frame[y*8+x].digitValue();
        if (!color) continue;
        const int x0=x*area.width()/8, y0=y*area.height()/8;
        p.fillRect(area.x()+x0, area.y()+y0, (x+1)*area.width()/8-x0, (y+1)*area.height()/8-y0, palette[color]);
    }
}

class PixelGrid : public QWidget {
  public:
    explicit PixelGrid(TileGame &draft) : draft(draft) { setFixedSize(200,200); }
    int frame=0, color=2;
  protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this); p.fillRect(rect(), ink); sprite(p,rect(),draft.frames[frame]);
        p.setPen(QColor(160,190,195,65));
        for (int i=0;i<8;++i) { p.drawLine(i*25,0,i*25,200); p.drawLine(0,i*25,200,i*25); }
    }
    void mousePressEvent(QMouseEvent *e) override { paintPixel(e); }
    void mouseMoveEvent(QMouseEvent *e) override { paintPixel(e); }
  private:
    void paintPixel(QMouseEvent *e) {
        if (!rect().contains(e->pos()) || !(e->buttons() & (Qt::LeftButton|Qt::RightButton))) return;
        draft.frames[frame][(e->pos().y()/25)*8+e->pos().x()/25]=QChar('0'+(e->buttons() & Qt::RightButton ? 0 : color));
        update();
    }
    TileGame &draft;
};
}

class TileBoard : public QWidget {
  public:
    enum Mode { Editing, Title, Walking, Won };
    TileBoard(TileGame &source, QWidget *parent) : QWidget(parent), source(source) {
        setFocusPolicy(Qt::StrongFocus);
        setMinimumSize(250,250);
        timer.setInterval(240);
        connect(&timer,&QTimer::timeout,this,[this]{ frame ^= 1; update(); });
    }
    std::function<void(QPoint)> brushPie;
    char brush='#';
    ViewportShading shading = ViewportShading::Textured;
    std::function<void()> record, edited, modeChanged;
    std::function<void(bool)> levelEnded;
    bool failed=false;
    void startLevel() {
        field=session.rows; player=session.start(); score=0; mode=Walking;
        items.clear(); notice.clear(); ending.clear(); failed=false; runRules("start");
        modeChanged();
        update();
    }
    Mode mode=Editing;
    bool paused=false;
    QString controlHint() const {
        if (paused) return "F5 to resume";
        switch (mode) {
        case Editing: return "Left-drag to paint · Right-drag to erase · Shift + right-click for brushes";
        case Title: return "Enter to start";
        case Walking: return "Arrow keys or WASD to move · Collect every gem · F5 to pause";
        case Won: return ending.isEmpty() ? QString("All gems collected · Enter to restart") : ending+" · Enter to restart";
        }
        return {};
    }
    void begin() {
        session=source; mode=Title; frame=0; paused=false;
        timer.start(); update(); setFocus();
    }
    void finish() { mode=Editing; paused=false; timer.stop(); update(); }
    void pause() {
        // Keep the live map, inventory and score. Only future events see new rules.
        if (paused) session.rules=source.rules;
        paused=!paused;
        if (paused) timer.stop(); else timer.start();
        update(); setFocus();
    }
    QRect mapRect() const {
        const auto &game=mode==Editing ? source : session;
        const int top = 32;
        const int cell=std::max(1,std::min((width()-24)/int(game.rows.first().size()),(height()-top-16)/int(game.rows.size())));
        const QSize size(cell*game.rows.first().size(),cell*game.rows.size());
        return QRect(QPoint((width()-size.width())/2,(height()-size.height()+top-16)/2),size);
    }
  protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this); p.fillRect(rect(),ink);
        const auto &game=mode==Editing ? source : session;
        const auto &rows=mode==Walking || mode==Won ? field : game.rows;
        const auto map=mapRect();
        const int cell=map.width()/rows.first().size();
        for (int y=0;y<rows.size();++y) for (int x=0;x<rows[y].size();++x) {
            QRect r(map.x()+x*cell,map.y()+y*cell,cell,cell);
            const auto tile=rows[y][x];
            if (mode == Editing && (shading == ViewportShading::Solid || shading == ViewportShading::Wireframe)) {
                const bool wire = shading == ViewportShading::Wireframe;
                const QColor edge = tile == '#' ? cap : floorB;
                p.setPen(edge);
                p.setBrush(wire ? ink : tile == '#' ? wall : floorA);
                p.drawRect(r.adjusted(0,0,-1,-1));
                if (tile == 'P' || tile == '*') {
                    const QColor color = tile == 'P' ? ::palette[3] : ::palette[2];
                    p.setPen(color);
                    p.setBrush(wire ? QBrush(Qt::NoBrush) : QBrush(color));
                    const QRect mark = r.adjusted(cell/4,cell/4,-cell/4,-cell/4);
                    if (tile == 'P') p.drawEllipse(mark);
                    else p.drawPolygon(QPolygon{{mark.center().x(),mark.top()}, {mark.right(),mark.center().y()},
                                                {mark.center().x(),mark.bottom()}, {mark.left(),mark.center().y()}});
                }
                continue;
            }
            p.fillRect(r,(x+y)%2 ? floorA : floorB);
            if (tile=='#') {
                p.fillRect(r.adjusted(1,1,-1,-1),wall);
                p.fillRect(r.x()+1,r.y()+1,cell-2,std::max(1,cell/8),cap);
            }
            if (tile=='*') sprite(p,r,game.frames[2+frame]);
            if ((mode==Editing || mode==Title) ? tile=='P' : player==QPoint(x,y))
                sprite(p,r,game.frames[frame]);
            if (mode == Editing && shading == ViewportShading::TexturedEdges) {
                p.setPen(cap); p.setBrush(Qt::NoBrush);
                p.drawRect(r.adjusted(0,0,-1,-1));
            }
        }
        p.setPen(Qt::white);
        if (mode==Editing || mode==Walking)
            p.drawText(QRect(map.x(),map.y()-30,map.width(),24),Qt::AlignVCenter,
                       mode==Editing ? QString("%1  ·  %2 × %3 tiles  ·  %4 gems").arg(game.title).arg(rows.first().size()).arg(rows.size()).arg(game.gemCount()) :
                       !notice.isEmpty() && noticeTime.elapsed()<2500 ? notice : QString("Score  %1 / %2").arg(score).arg(session.gemCount()));
        if (mode==Title || mode==Won || paused) {
            p.fillRect(map,QColor(11,26,32,220));
            QFont large=font(); large.setPixelSize(std::clamp(map.width()/14,16,34)); large.setBold(true);
            p.setFont(large);
            const QString title=paused ? "Paused" : mode==Won ? (ending.isEmpty() ? QString("All gems collected") : ending) : game.title;
            p.drawText(map.adjusted(12,0,-12,-30),Qt::AlignCenter|Qt::TextWordWrap,title);
            p.setFont(font());
            QString hint=paused ? "F5 to resume" : mode==Won ? QString(levelEnded ? "Score %1 · Enter to continue" : "Score %1 · Enter to restart").arg(score)
                                                              : "Collect every gem · Enter to start";
            p.drawText(map.translated(0,30),Qt::AlignCenter,hint);
        }
    }
    void mousePressEvent(QMouseEvent *e) override {
        stroke=false;
        strokeButton = Qt::NoButton;
        previous.reset();
        if (mode==Editing && brushPie && e->button()==Qt::RightButton && e->modifiers().testFlag(Qt::ShiftModifier)) {
            brushPie(e->globalPosition().toPoint()); return;
        }
        if (e->button() != Qt::LeftButton && e->button() != Qt::RightButton) return;
        strokeButton = e->button();
        paintTile(e->pos());
    }
    void mouseMoveEvent(QMouseEvent *e) override {
        if (strokeButton != Qt::NoButton && e->buttons().testFlag(strokeButton)) paintTile(e->pos());
    }
    void mouseReleaseEvent(QMouseEvent *e) override {
        if (e->button() != strokeButton) return;
        if (previous) paintTile(e->pos());
        strokeButton = Qt::NoButton;
        previous.reset();
        stroke=false;
    }
    void contextMenuEvent(QContextMenuEvent *e) override {
        if (mode == Editing && brushPie && e->reason() == QContextMenuEvent::Keyboard) {
            brushPie(mapToGlobal(mapRect().center()));
            e->accept();
        } else QWidget::contextMenuEvent(e);
    }
    void keyPressEvent(QKeyEvent *e) override {
        if (mode == Editing && brushPie && (e->key() == Qt::Key_Menu ||
            (e->key() == Qt::Key_F10 && e->modifiers() == Qt::ShiftModifier))) {
            if (!e->isAutoRepeat()) brushPie(mapToGlobal(mapRect().center()));
            e->accept();
            return;
        }
        if (mode==Editing || paused) { QWidget::keyPressEvent(e); return; }
        if (mode!=Walking && (e->key()==Qt::Key_Return || e->key()==Qt::Key_Enter || e->key()==Qt::Key_Space)) {
            if (e->isAutoRepeat()) return;
            if (mode==Won && levelEnded) levelEnded(failed);
            else startLevel();
            return;
        }
        if (mode!=Walking) return;
        QPoint delta;
        switch (e->key()) {
        case Qt::Key_Left: case Qt::Key_A: delta={-1,0}; break;
        case Qt::Key_Right: case Qt::Key_D: delta={1,0}; break;
        case Qt::Key_Up: case Qt::Key_W: delta={0,-1}; break;
        case Qt::Key_Down: case Qt::Key_S: delta={0,1}; break;
        default: QWidget::keyPressEvent(e); return;
        }
        const auto next=player+delta;
        if (next.y()<0 || next.y()>=field.size() || next.x()<0 || next.x()>=field.first().size() ||
            field[next.y()][next.x()]=='#') return;
        player=next;
        runRules("step");
        if (mode==Won) { modeChanged(); update(); return; }
        if (field[next.y()][next.x()]=='*') {
            field[next.y()][next.x()]='.'; ++score;
            if (session.sound) playChime(chime, this);
            runRules("pickup");
            if (mode==Won || score==session.gemCount()) {
                mode=Won;
                modeChanged();
            }
        }
        update();
    }
  private:
    void paintTile(QPoint pixel) {
        if (mode != Editing) return;
        const auto map = mapRect();
        if (!map.contains(pixel)) {
            previous.reset();
            return;
        }
        const int cell = map.width() / source.rows.first().size();
        const QPoint offset = pixel - map.topLeft();
        const QPoint target(offset.x()/cell, offset.y()/cell);
        const QChar tile = strokeButton == Qt::RightButton ? '.' : brush;
        // Mouse events can span several cells. Only the destination matters for a spawn.
        const QPoint from = tile == 'P' ? target : previous.value_or(target);
        previous = target;
        const QPoint delta = target - from;
        const int steps = std::max({1, std::abs(delta.x()), std::abs(delta.y())});
        bool changed = false;
        for (int i = 1; i <= steps; ++i) {
            const QPoint point = from + delta * (double(i)/steps);
            if (paintCell(point.x(), point.y(), tile)) changed = true;
        }
        if (changed) {
            if (edited) edited();
            update();
        }
    }
    bool paintCell(int x, int y, QChar tile) {
        const auto old=source.rows[y][x];
        if (old==tile || (old=='P' && tile!='P')) return false;
        if (!stroke && record) record();
        stroke=true;
        if (tile=='P') {
            const auto prior=source.start();
            source.rows[prior.y()][prior.x()]='.';
        }
        source.rows[y][x]=tile;
        return true;
    }
    std::optional<QPoint> previous;
    Qt::MouseButton strokeButton = Qt::NoButton;
    TileGame &source;
    TileGame session;
    QStringList field;
    QPoint player;
    int score=0, frame=0;
    QSet<QString> items;
    QString notice, ending;
    QElapsedTimer noticeTime;
    void runRules(const QString &trigger) {
        if (session.rules.isEmpty()) return;
        RuleContext ctx{items,notice,ending,score};
        ctx.run(session.rules,trigger);
        if (ctx.failed) failed=true;
        if (ctx.chime) playChime(chime,this);
        if (ctx.notified) noticeTime.start();
        if (!ending.isEmpty()) mode=Won;
    }
    bool stroke=false;
    QTimer timer;
    QSoundEffect *chime=nullptr;
};

TileWorkspace::TileWorkspace(TileGame &game, std::function<void()> beforeEdit, QWidget *parent, QWidget *commandHost)
    : QWidget(parent), game(game), beforeEdit(std::move(beforeEdit)) {
    auto *outer=new QVBoxLayout(this);
    outer->setContentsMargins(0,0,0,0);
    board=new TileBoard(game,this); outer->addWidget(board);
    auto *brushes = new QToolBar("Tile brushes", commandHost);
    brushes->setObjectName("TileBrushes");
    commandHost->layout()->addWidget(brushes);
    connect(this, &QObject::destroyed, brushes, [brushes] { delete brushes; });
    tools=brushes;
    auto *group=new QActionGroup(brushes);
    QHash<PieCommand, QAction *> pieActions;
    struct Brush { PieCommand command; const char *label; char tile; };
    for (auto brush : {Brush{PieCommand::Floor,"Floor",'.'}, {PieCommand::Wall,"Wall",'#'},
                       {PieCommand::Gem,"Gem",'*'}, {PieCommand::PlayerStart,"Player start",'P'}}) {
        auto *action=brushes->addAction(brush.label);
        pieActions.insert(brush.command,action);
        action->setCheckable(true); group->addAction(action); action->setChecked(brush.tile=='#');
        connect(action,&QAction::triggered,this,[this,c=brush.tile]{board->brush=c; board->setFocus();});
    }
    brushes->addSeparator();
    pieActions[PieCommand::Sprites] = brushes->addAction("Game and sprites…",this,&TileWorkspace::settings);
    brushes->addSeparator();
    auto *display = new QToolButton(brushes);
    auto *menu = new QMenu("Tile Display", display);
    addShadingChoices(menu, "tiles/shading", false, [this](auto mode) {
        board->shading = *mode;
        board->update();
    });
    display->setText("Display");
    display->setMenu(menu);
    display->setPopupMode(QToolButton::InstantPopup);
    brushes->addWidget(display);
    board->brushPie=[this,pieActions](QPoint global) {
        showPieMenu(board,global,PieContext::Brushes,pieActions);
    };
    board->modeChanged = [this] { syncControls(); };
    board->record=this->beforeEdit;
    board->edited=[this]{ refresh(); };
    refresh();
}
void TileWorkspace::settings() {
    TileGame draft=game;
    QDialog dialog(this); dialog.setWindowTitle("Game and sprites");
    QFormLayout form(&dialog);
    QLineEdit title(draft.title); title.setMaxLength(28);
    QCheckBox sound("Play pickup sound"); sound.setChecked(draft.sound);
    QComboBox frames,colors;
    frames.addItems({"Player · frame 1","Player · frame 2","Gem · frame 1","Gem · frame 2"});
    colors.addItems({"Transparent","Cream","Gold","Teal"}); colors.setCurrentIndex(2);
    PixelGrid pixels(draft);
    connect(&frames,&QComboBox::currentIndexChanged,&dialog,[&](int i){ pixels.frame=i; pixels.update(); });
    connect(&colors,&QComboBox::currentIndexChanged,&dialog,[&](int i){ pixels.color=i; });
    form.addRow("Game title",&title); form.addRow(&sound); form.addRow("Sprite",&frames);
    form.addRow("Paint color",&colors); form.addRow(&pixels);
    QDialogButtonBox buttons(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);
    form.addRow(&buttons);
    connect(&buttons,&QDialogButtonBox::accepted,&dialog,&QDialog::accept);
    connect(&buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    if (dialog.exec()!=QDialog::Accepted) return;
    draft.title=title.text().trimmed(); if (draft.title.isEmpty()) draft.title=game.title;
    draft.sound=sound.isChecked();
    if (draft.json()==game.json()) return;
    beforeEdit(); game=std::move(draft); refresh();
}
void TileWorkspace::refresh() {
    board->update(); syncControls();
}
void TileWorkspace::syncControls() {
    const auto *active=separate ? separate : board;
    tools->setVisible(board->mode==TileBoard::Editing);
    if (separate) separateHint->setText(separate->controlHint());
    if (controlsChanged)
        controlsChanged(active->mode==TileBoard::Editing ? "Play" : active->paused ? "Resume" : "Pause",
                        active->mode!=TileBoard::Editing, board->mode==TileBoard::Editing, board->controlHint());
}
bool TileWorkspace::paused() const {
    return (separate ? separate : board)->paused;
}
void TileWorkspace::togglePlay() {
    auto *active=separate ? separate : board;
    if ((active->paused || active->mode==TileBoard::Editing) && applyNodes && !applyNodes()) return;
    if (active->mode==TileBoard::Editing) {
        const auto error=game.playError();
        if (!error.isEmpty()) { QMessageBox::information(this,"Play",error); return; }
        active->begin();
    } else active->pause();
    syncControls();
}
void TileWorkspace::separatePlay() {
    if (window) { window->raise(); window->activateWindow(); separate->setFocus(); return; }
    if (board->mode!=TileBoard::Editing) { board->setFocus(); return; }
    const auto error=game.playError();
    if (!error.isEmpty()) { QMessageBox::information(this,"Play",error); return; }
    window=new QDialog(this,Qt::Window); window->setWindowTitle("Play — "+game.title);
    window->resize(480,480); auto *layout=new QVBoxLayout(window);
    separate=new TileBoard(game,window); layout->addWidget(separate);
    separateHint = new QLabel(window);
    layout->addWidget(separateHint);
    separate->modeChanged = [this] { syncControls(); };
    connect(new QShortcut(QKeySequence(Qt::Key_F5),window),&QShortcut::activated,this,&TileWorkspace::togglePlay);
    connect(window,&QDialog::finished,this,[this]{ separate->finish(); window->deleteLater(); window=nullptr; separate=nullptr; separateHint=nullptr; syncControls(); });
    window->show(); separate->begin(); syncControls();
}
void TileWorkspace::stop() {
    if (window) window->reject();
    board->finish(); syncControls();
}

QWidget *playTileLevel(TileGame &game, QWidget *parent, std::function<void(bool)> done) {
    auto *board=new TileBoard(game,parent);
    board->modeChanged=[]{};
    board->levelEnded=std::move(done);
    board->begin();
    board->startLevel();
    return board;
}
