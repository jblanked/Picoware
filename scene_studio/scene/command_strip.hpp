#pragma once
#include "appearance.hpp"
#include <QGridLayout>
#include <QLabel>
#include <QMenu>
#include <QPainterPath>
#include <QPushButton>
#include <QStackedWidget>
#include <QStyleOptionButton>
#include <QStylePainter>
#include <QTabBar>
#include <QToolBar>
#include <QToolButton>

inline QIcon zoomToSceneIcon() {
    QPixmap icon(48, 48);
    icon.fill(Qt::transparent);
    QPainter p(&icon);
    p.scale(2, 2);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(QColor("#edf3f1"), 1.8, Qt::SolidLine, Qt::RoundCap));
    for (int i = 0; i < 4; ++i) {
        p.drawLine(4, 4, 9, 4);
        p.drawLine(4, 4, 4, 9);
        p.translate(24, 0);
        p.rotate(90);
    }
    p.setBrush(QColor("#8ad6b8"));
    p.setPen(Qt::NoPen);
    p.drawRoundedRect(QRectF(8, 9, 8, 6), 1, 1);
    p.end();
    return editorToolIcon(icon);
}
enum class ViewportIcon { Box, Lasso, ZoomIn, ZoomOut, Selection, Bounds, Grid, AddAsset, Move, Rotate, Scale,
                          Nodes, Flow, Library, Rules, Script, Event, Hud };

inline QIcon viewportIcon(ViewportIcon icon, bool accent = false) {
    QPixmap pixmap(48, 48);
    pixmap.fill(Qt::transparent);
    QPainter p(&pixmap);
    p.scale(2, 2);
    p.setRenderHint(QPainter::Antialiasing);
    const QPen stroke(QColor("#edf3f1"), 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(stroke);
    switch (icon) {
    case ViewportIcon::Library:
        for (int x : {3,9}) p.drawRoundedRect(QRectF(x,4,4,16),1,1);
        p.drawPolygon(QPolygonF{{14,6},{18,5},{22,19},{18,20}});
        break;
    case ViewportIcon::Flow:
        p.drawRoundedRect(QRectF(2,3,20,13),2,2);
        p.drawPolygon(QPolygonF{{10,6},{15,9.5},{10,13}});
        p.drawLine(12,16,12,20);p.drawLine(7,20,17,20);
        break;
    case ViewportIcon::Nodes:
        p.drawRect(QRectF(2,9,6,6));
        p.drawRect(QRectF(16,3,6,6));
        p.drawRect(QRectF(16,15,6,6));
        p.drawPolyline(QPolygonF{{16,6},{12,6},{12,18},{16,18}});
        p.drawLine(8,12,12,12);
        break;
    case ViewportIcon::Rules:
        for (int y : {5, 12, 19}) {
            p.drawRect(QRectF(3, y - 2, 4, 4));
            p.drawLine(11, y, 21, y);
        }
        break;
    case ViewportIcon::Script:
        p.drawPolyline(QPolygonF{{7,7},{2,12},{7,17}});
        p.drawPolyline(QPolygonF{{17,7},{22,12},{17,17}});
        p.drawLine(14,4,10,20);
        break;
    case ViewportIcon::Event:
        p.drawPolygon(QPolygonF{{14,2},{4,14},{11,14},{9,22},{20,10},{13,10}});
        break;
    case ViewportIcon::Hud:
        p.drawRoundedRect(QRectF(2,4,20,16), 2, 2);
        p.drawRect(QRectF(5,7,5,5));
        p.drawLine(13,9,19,9);
        break;
    case ViewportIcon::AddAsset:
        p.drawPolygon(QPolygonF{{3,7},{10,3},{17,7},{17,14},{10,18},{3,14}});
        p.drawPolyline(QPolygonF{{3,7},{10,11},{17,7}});
        p.drawLine(10,11,10,18);
        p.drawLine(18,14,18,22);
        p.drawLine(14,18,22,18);
        break;
    case ViewportIcon::Move:
        p.drawLine(3,12,21,12);
        p.drawLine(12,3,12,21);
        p.drawPolyline(QPolygonF{{6,9},{3,12},{6,15}});
        p.drawPolyline(QPolygonF{{18,9},{21,12},{18,15}});
        p.drawPolyline(QPolygonF{{9,6},{12,3},{15,6}});
        p.drawPolyline(QPolygonF{{9,18},{12,21},{15,18}});
        break;
    case ViewportIcon::Rotate:
        p.drawArc(QRectF(4,4,16,16), 40*16, 280*16);
        p.drawPolyline(QPolygonF{{14,5},{19,6},{19,1}});
        break;
    case ViewportIcon::Scale:
        p.drawRect(QRectF(3,15,6,6));
        p.drawRect(QRectF(14,3,7,7));
        p.drawLine(9,15,14,10);
        break;
    case ViewportIcon::Box:
        p.setPen(QPen(stroke.color(), 1.6, Qt::DashLine));
        p.drawRect(QRectF(3, 5, 18, 14));
        break;
    case ViewportIcon::Lasso: {
        QPainterPath loop;
        loop.moveTo(6, 16);
        loop.cubicTo(-1, 10, 7, 2, 14, 4);
        loop.cubicTo(24, 5, 23, 16, 15, 17);
        loop.cubicTo(8, 20, 4, 12, 8, 13);
        loop.cubicTo(12, 14, 8, 20, 4, 21);
        p.drawPath(loop);
        break;
    }
    case ViewportIcon::ZoomIn:
    case ViewportIcon::ZoomOut:
        p.drawEllipse(QRectF(3, 3, 13, 13));
        p.drawLine(15, 15, 21, 21);
        p.drawLine(6, 10, 13, 10);
        if (icon == ViewportIcon::ZoomIn) p.drawLine(10, 6, 10, 13);
        break;
    case ViewportIcon::Selection:
        p.drawEllipse(QRectF(5, 5, 14, 14));
        p.drawLine(12, 2, 12, 7);
        p.drawLine(12, 17, 12, 22);
        p.drawLine(2, 12, 7, 12);
        p.drawLine(17, 12, 22, 12);
        p.setBrush(QColor("#ffe29b"));
        p.drawEllipse(QRectF(10, 10, 4, 4));
        break;
    case ViewportIcon::Bounds:
        p.drawPolygon(QPolygonF{{3,6}, {9,3}, {15,6}, {21,3}, {21,18}, {15,21}, {9,18}, {3,21}});
        p.drawLine(9, 3, 9, 18);
        p.drawLine(15, 6, 15, 21);
        break;
    case ViewportIcon::Grid:
        for (int n : {5, 12, 19}) {
            p.drawLine(3, n, 21, n);
            p.drawLine(n, 3, n, 21);
        }
        break;
    }
    p.end();
    return editorToolIcon(pixmap, accent);
}

class CompactCommand final : public QPushButton {
  public:
    CompactCommand(const QIcon &icon,const QString &label) : QPushButton(icon,label) {
        setSizePolicy(QSizePolicy::Preferred,QSizePolicy::Fixed);
        setToolTip(label);
    }
    QSize minimumSizeHint() const override {
        return {iconSize().width()+14,sizeHint().height()};
    }
    void paintEvent(QPaintEvent *) override {
        QStyleOptionButton option;
        initStyleOption(&option);
        if (width()<sizeHint().width()) option.text.clear();
        QStylePainter(this).drawControl(QStyle::CE_PushButton,option);
    }
};

inline QFrame *commandDivider() {
    auto *line=new QFrame;
    line->setObjectName("CommandDivider");
    line->setFixedWidth(1);
    line->setSizePolicy(QSizePolicy::Fixed,QSizePolicy::Expanding);
    return line;
}

// Keep the command row compact, with a caption beneath each related set of tools.
inline QHBoxLayout *commandGroup(QHBoxLayout *page, const QString &caption) {
    auto *panel = new QFrame;
    panel->setObjectName("CommandGroup");
    auto *section = new QHBoxLayout(panel);
    section->setContentsMargins(0,0,0,0);
    section->setSpacing(0);
    // Keep the divider with its group when the corresponding view is hidden.
    section->addWidget(commandDivider());
    auto *column = new QVBoxLayout;
    section->addLayout(column);
    column->setContentsMargins(4, 0, 4, 0);
    column->setSpacing(1);
    auto *row = new QHBoxLayout;
    row->setSpacing(2);
    column->addLayout(row);
    auto *label = new QLabel(caption);
    label->setObjectName("GroupCaption");
    auto font = label->font();
    if (font.pointSizeF() > 0) font.setPointSizeF(font.pointSizeF() * .88);
    else font.setPixelSize(qMax(1, qRound(font.pixelSize() * .88)));
    label->setFont(font);
    label->setAlignment(Qt::AlignCenter);
    column->addWidget(label);
    page->addWidget(panel);
    return row;
}

inline QToolButton *menuButton(const QString &label, QMenu *menu, const QIcon &icon = {}) {
    auto *button = new QToolButton;
    button->setText(label);
    button->setIcon(icon);
    button->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    button->setMenu(menu);
    button->setPopupMode(QToolButton::InstantPopup);
    return button;
}

inline QStackedWidget *commandTabs(QHBoxLayout *bar, QTabBar *&taskTabs) {
    auto *tasks = new QVBoxLayout;
    tasks->setContentsMargins(0,0,0,0);
    tasks->setSpacing(2);
    bar->addLayout(tasks);
    taskTabs = new QTabBar;
    taskTabs->setObjectName("CommandTabs");
    taskTabs->setAccessibleName("Toolbar task");
    taskTabs->setDrawBase(false);
    taskTabs->setExpanding(false);
    taskTabs->setUsesScrollButtons(false);
    tasks->addWidget(taskTabs);
    auto *pages = new QStackedWidget;
    tasks->addWidget(pages);
    QObject::connect(taskTabs, &QTabBar::currentChanged, pages, &QStackedWidget::setCurrentIndex);
    return pages;
}

inline QHBoxLayout *commandPage(QStackedWidget *pages) {
    auto *page = new QWidget;
    auto *row = new QHBoxLayout(page);
    row->setContentsMargins(0,0,0,0);
    row->setSpacing(0);
    row->setAlignment(Qt::AlignLeft);
    pages->addWidget(page);
    return row;
}

inline void canvasOverlays(QWidget *view, QToolButton *context, QToolBar *navigation) {
    auto *overlay = new QGridLayout(view);
    overlay->setContentsMargins(8,8,8,8);
    overlay->setRowStretch(1,1);
    overlay->addWidget(context,0,0,Qt::AlignLeft|Qt::AlignTop);
    navigation->setObjectName("CanvasNavigation");
    overlay->addWidget(navigation,2,0,Qt::AlignHCenter|Qt::AlignBottom);
}
