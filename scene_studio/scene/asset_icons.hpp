#pragma once
#include "appearance.hpp"
#include <QPainter>

// Draw on the same 24-unit grid as the scene tools. editorToolIcon applies
// the current theme and disabled color whenever the toolbar is repainted.
namespace author {
inline QIcon blenderIcon() {
    QPixmap image(64, 64);
    image.fill(Qt::transparent);
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing);
    p.scale(64. / 24, 64. / 24);
    const QColor orange("#f58220");
    p.setPen(QPen(orange, 3, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(QPointF(11, 3), QPointF(20, 10));
    p.drawLine(QPointF(4, 8), QPointF(15, 8));
    p.drawLine(QPointF(2, 16), QPointF(11, 9));
    p.setPen(Qt::NoPen);
    p.setBrush(orange);
    p.drawEllipse(QRectF(5, 6.5, 18, 15));
    p.setBrush(Qt::white);
    p.drawEllipse(QRectF(9, 10, 11, 8.5));
    p.setBrush(QColor("#2363a5"));
    p.drawEllipse(QRectF(11, 11.5, 7, 5.5));
    p.end();
    return QIcon::fromTheme("blender", QIcon(image));
}

enum class Icon {
    New,
    Open,
    Save,
    Export,
    Undo,
    Redo,
    Panels,
    Return,
    Orbit,
    Pan,
    Replace,
    Mesh,
    Paint,
    Snap,
    Texture,
    Billboard,
    Import,
    ImageSave,
    UV,
    Frames,
    Part,
    Duplicate,
    Delete,
    Motion,
    Mirror,
    Bake,
    Play,
    Pause,
    Previous,
    Next,
    Pencil,
    Tag,
    Brush,
    Fill,
    Line,
    Rectangle,
    Picker,
    Eraser
};

inline QIcon icon(Icon kind, bool accent = false) {
    QPixmap mask(48, 48);
    mask.fill(Qt::transparent);
    QPainter p(&mask);
    p.scale(2, 2);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(Qt::white, 1.7, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    auto line = [&](QPolygonF points) { p.drawPolyline(points); };
    auto plus = [&] {
        p.drawLine(18, 14, 18, 22);
        p.drawLine(14, 18, 22, 18);
    };
    switch (kind) {
    case Icon::New:
        line({{10, 21}, {4, 21}, {4, 3}, {13, 3}, {19, 9}, {19, 11}});
        line({{13, 3}, {13, 9}, {19, 9}});
        plus();
        break;
    case Icon::Open:
        line({{2, 19}, {2, 5}, {9, 5}, {12, 8}, {20, 8}, {20, 11}});
        p.drawPolygon(QPolygonF{{2, 19}, {6, 11}, {22, 11}, {19, 19}});
        break;
    case Icon::Save:
        p.drawPolygon(QPolygonF{{3, 3}, {17, 3}, {21, 7}, {21, 21}, {3, 21}});
        line({{7, 3}, {7, 9}, {15, 9}, {15, 3}});
        p.drawRect(7, 14, 10, 7);
        break;
    case Icon::Export:
        line({{10, 5}, {4, 5}, {4, 20}, {19, 20}, {19, 14}});
        line({{14, 3}, {21, 3}, {21, 10}});
        p.drawLine(21, 3, 10, 14);
        break;
    case Icon::Undo:
    case Icon::Redo:
    case Icon::Return:
        if (kind == Icon::Redo) {
            p.translate(24, 0);
            p.scale(-1, 1);
        }
        line({{9, 3}, {3, 9}, {9, 15}});
        p.drawLine(3, 9, 15, 9);
        if (kind == Icon::Return)
            line({{15, 9}, {20, 9}, {20, 19}});
        else
            p.drawArc(QRectF(9, 9, 12, 12), 90 * 16, -165 * 16);
        break;
    case Icon::Panels:
        p.drawRect(2, 4, 20, 16);
        p.drawLine(8, 4, 8, 20);
        p.drawLine(16, 4, 16, 20);
        break;
    case Icon::Orbit:
        p.drawEllipse(5, 5, 14, 14);
        p.translate(12, 12);
        p.rotate(-30);
        p.drawEllipse(QRectF(-11, -4, 22, 8));
        line({{7, -6}, {9, -2}, {5, 0}});
        break;
    case Icon::Pan:
        line({{8, 21},
              {2, 13},
              {4, 11},
              {8, 14},
              {8, 5},
              {11, 5},
              {11, 11},
              {11, 2},
              {14, 2},
              {14, 11},
              {14, 4},
              {17, 4},
              {17, 11},
              {17, 7},
              {20, 7},
              {20, 16},
              {17, 21},
              {8, 21}});
        break;
    case Icon::Replace:
        line({{3, 8}, {21, 8}, {16, 3}});
        line({{21, 16}, {3, 16}, {8, 21}});
        break;
    case Icon::Mesh:
    case Icon::Part:
        p.drawPolygon(QPolygonF{{3, 7}, {12, 2}, {21, 7}, {21, 17}, {12, 22}, {3, 17}});
        line({{3, 7}, {12, 12}, {21, 7}});
        p.drawLine(12, 12, 12, 22);
        if (kind == Icon::Mesh)
            line({{3, 17}, {12, 12}, {12, 2}});
        else {
            p.setBrush(Qt::white);
            p.drawPolygon(QPolygonF{{3, 7}, {12, 2}, {21, 7}, {12, 12}});
        }
        break;
    case Icon::Snap:
        line({{3, 4},
              {3, 14},
              {6, 19},
              {12, 21},
              {18, 19},
              {21, 14},
              {21, 4},
              {16, 4},
              {16, 14},
              {12, 16},
              {8, 14},
              {8, 4},
              {3, 4}});
        p.drawLine(3, 9, 8, 9);
        p.drawLine(16, 9, 21, 9);
        break;
    case Icon::Texture:
    case Icon::UV:
        p.drawRect(3, 3, 17, 17);
        if (kind == Icon::Texture) {
            p.setBrush(Qt::white);
            p.drawRect(3, 3, 8, 8);
            p.drawRect(12, 12, 8, 8);
            plus();
        } else {
            p.drawRect(8, 8, 7, 7);
            p.drawLine(3, 3, 8, 8);
            p.drawLine(3, 20, 8, 15);
            p.drawLine(15, 8, 20, 3);
            p.drawLine(15, 15, 20, 20);
        }
        break;
    case Icon::Billboard:
    case Icon::Bake:
        p.drawRect(3, 3, 17, 14);
        line({{3, 15}, {10, 8}, {14, 13}, {17, 10}, {20, 13}});
        if (kind == Icon::Billboard)
            plus();
        else {
            p.drawLine(12, 17, 12, 21);
            p.drawLine(7, 21, 17, 21);
        }
        break;
    case Icon::Import:
    case Icon::ImageSave:
        line({{3, 14}, {3, 20}, {21, 20}, {21, 14}});
        if (kind == Icon::ImageSave) {
            p.translate(0, 18);
            p.scale(1, -1);
        }
        p.drawLine(12, 2, 12, 15);
        line({{7, 10}, {12, 15}, {17, 10}});
        break;
    case Icon::Frames:
    case Icon::Duplicate:
        p.drawRect(8, 8, 13, 13);
        line({{5, 16}, {3, 16}, {3, 3}, {16, 3}, {16, 5}});
        if (kind == Icon::Frames)
            line({{13, 11}, {17, 14}, {13, 17}, {13, 11}});
        else {
            p.drawLine(11, 14, 18, 14);
            p.drawLine(14, 11, 14, 18);
        }
        break;
    case Icon::Delete:
        p.drawLine(3, 6, 21, 6);
        p.drawLine(9, 3, 15, 3);
        line({{6, 6}, {7, 21}, {17, 21}, {18, 6}});
        p.drawLine(10, 10, 10, 17);
        p.drawLine(14, 10, 14, 17);
        break;
    case Icon::Motion:
        p.drawEllipse(2, 3, 8, 8);
        p.drawEllipse(14, 13, 8, 8);
        line({{3, 15}, {7, 19}, {12, 19}});
        line({{13, 4}, {17, 4}, {21, 8}});
        break;
    case Icon::Mirror:
        p.drawLine(12, 2, 12, 22);
        line({{3, 18}, {9, 5}, {9, 18}, {3, 18}});
        line({{21, 18}, {15, 5}, {15, 18}, {21, 18}});
        break;
    case Icon::Pause:
        p.setBrush(Qt::white);
        p.drawRect(6, 4, 3, 16);
        p.drawRect(15, 4, 3, 16);
        break;
    case Icon::Play:
    case Icon::Next:
    case Icon::Previous:
        if (kind == Icon::Previous) {
            p.translate(24, 0);
            p.scale(-1, 1);
        }
        p.setBrush(Qt::white);
        p.drawPolygon(QPolygonF{{6, 4}, {18, 12}, {6, 20}});
        if (kind != Icon::Play) p.drawLine(20, 4, 20, 20);
        break;
    case Icon::Tag:
        p.drawPolygon(QPolygonF{{3,3},{12,3},{22,13},{13,22},{3,12}});
        p.drawEllipse(QPointF(8,8), 1.5, 1.5);
        break;
    case Icon::Pencil:
        p.drawPolygon(QPolygonF{{3, 21}, {5, 15}, {17, 3}, {21, 7}, {9, 19}});
        p.drawLine(14, 6, 18, 10);
        break;
    case Icon::Paint:
    case Icon::Brush:
        p.drawPolygon(QPolygonF{{8, 14}, {19, 3}, {21, 5}, {12, 17}});
        line({{8, 14}, {5, 15}, {4, 19}, {2, 21}, {9, 21}, {12, 17}});
        break;
    case Icon::Fill:
        p.drawPolygon(QPolygonF{{2, 12}, {10, 4}, {18, 12}, {10, 20}});
        p.drawLine(5, 2, 11, 9);
        p.drawLine(2, 12, 18, 12);
        p.setBrush(Qt::white);
        p.drawEllipse(18, 16, 3, 5);
        break;
    case Icon::Line:
        p.drawLine(5, 19, 19, 5);
        p.drawRect(2, 18, 4, 4);
        p.drawRect(18, 2, 4, 4);
        break;
    case Icon::Rectangle:
        p.drawRect(3, 5, 18, 14);
        break;
    case Icon::Picker:
        line({{12, 7}, {4, 15}, {3, 21}, {9, 20}, {17, 12}});
        p.drawLine(10, 5, 19, 14);
        line({{13, 8}, {18, 3}, {21, 6}, {16, 11}});
        break;
    case Icon::Eraser:
        p.drawPolygon(QPolygonF{{2, 15}, {14, 3}, {21, 10}, {11, 20}, {7, 20}});
        p.drawLine(7, 10, 14, 17);
        p.drawLine(10, 20, 21, 20);
        break;
    }
    p.end();
    return editorToolIcon(mask, accent);
}
} // namespace author
