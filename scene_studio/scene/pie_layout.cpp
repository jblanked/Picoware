#include "pie_layout.hpp"
#include <QPainter>
#include <QPalette>
#include <QPainterPath>
#include <QSettings>
#include <QtMath>
#include <array>
#include <cmath>

namespace {
using C = PieCommand;
struct CommandInfo { const char *key, *label; };
constexpr CommandInfo commands[] = {
    {"move","Move"}, {"rotate","Rotate"}, {"scale","Scale"}, {"duplicate","Duplicate"},
    {"more","More…"}, {"properties","Properties"}, {"placement","Placement"}, {"frame","Frame"},
    {"add-asset","Add Asset"}, {"frame-scene","Frame Scene"}, {"select","Select"}, {"floor","Floor"},
    {"wall","Wall"}, {"gem","Gem"}, {"player-start","Player start"}, {"remove","Remove"},
    {"event","Edit event…"}, {"reset-rotation","Reset rotation"}, {"quad","Quad View"}, {"sprites","Game and sprites…"},
    {"nodes","Nodes"}, {"transform-group","Transform Group…"}, {"align","Align"}, {"distribute","Distribute"},
    {"hide","Hide"}, {"isolate","Isolate"}, {"lock","Lock"}, {"show-all","Show All"}, {"unlock-all","Unlock All"},
    {"reset-direction","Reset Direction"}, {"scene-nodes","Scene Nodes"}, {"view","View"},
    {"add-rule","Add Rule"}, {"trigger","Trigger"}, {"condition","Condition"}, {"action","Action"},
    {"library","Node Library"}, {"frame-all","Frame All"}, {"edit","Edit"}, {"add-connected","Add Connected"},
    {"save-group","Save Group"}, {"delete","Delete"}, {"add-action","Add Action"}, {"copy-logic","Copy logic"},
    {"paste-logic","Paste logic"}, {"frame-object","Frame Object"}, {"check","Check rules"}, {"presets","Start from…"},
    {"edit-asset","Edit Asset…"}, {"flow-edit","Edit Node"}, {"flow-add","Add Node"},
    {"flow-play","Play Game"}, {"flow-check","Check"}, {"flow-save","Save Flow"},
    {"flow-scenes","Scenes"}, {"flow-setup","Title Menu Setup"}, {"flow-links","Connect"}
};
static_assert(std::size(commands)==int(C::Count));

PieDefinition definition(const char *key, const char *name, QList<C> defaults, QList<C> extra) {
    return {key, name, defaults, defaults + extra};
}

const std::array<PieDefinition, int(PieContext::Count)> menus{{
    definition("object", "Scene object", {C::Move,C::Rotate,C::Scale,C::Duplicate,C::Nodes,C::Properties,C::Frame,C::More},
               {C::EditAsset,C::EditEvent,C::ResetRotation,C::Remove,C::Hide,C::Isolate,C::Lock}),
    definition("placement", "City placement", {C::Placement,C::Frame,C::More}, {C::Remove,C::Properties}),
    definition("canvas", "Empty canvas", {C::AddAsset,C::FrameScene,C::Select,C::SceneNodes,C::View,C::More},
               {C::Frame,C::Quad,C::ShowAll,C::UnlockAll}),
    definition("brushes", "Tile brushes", {C::Floor,C::Wall,C::Gem,C::PlayerStart}, {C::Sprites}),
    definition("multiple", "Multiple objects", {C::Move,C::TransformGroup,C::Align,C::Distribute,C::Duplicate,C::Isolate,C::Frame,C::More},
               {C::Hide,C::Lock,C::Remove,C::Properties}),
    definition("start", "Player start", {C::Move,C::Rotate,C::Frame,C::ResetDirection,C::Properties}, {}),
    definition("graph", "Empty graph", {C::AddRule,C::Trigger,C::Condition,C::Action,C::Library,C::FrameAll},
               {C::CheckRules}),
    definition("scene-node", "Scene node", {C::Edit,C::AddConnected,C::Duplicate,C::SaveGroup,C::Frame,C::Delete},
               {C::Library,C::FrameAll,C::CheckRules}),
    definition("object-node", "Object node", {C::Edit,C::AddAction,C::CopyLogic,C::PasteLogic,C::SaveGroup,C::FrameObject,C::Presets},
               {C::FrameAll,C::CheckRules,C::Delete}),
    definition("asset", "Asset model", {C::Move,C::Rotate,C::Scale,C::Duplicate,C::Frame,C::Quad,C::Select,C::Remove}, {}),
    definition("flow-graph", "Game Flow canvas", {C::FlowAdd,C::FlowSetup,C::FlowScenes,C::FrameAll,C::FlowCheck,C::FlowPlay},
               {C::FlowSave}),
    definition("flow-node", "Game Flow node", {C::FlowEdit,C::FlowLinks,C::FlowAdd,C::Delete,C::FrameAll,C::FlowPlay},
               {C::FlowScenes,C::FlowCheck,C::FlowSave,C::Frame})
}};

QString settingsKey(PieContext context) {
    return QStringLiteral("pieMenus/") + pieDefinition(context).key;
}

constexpr double radius = 118, hole = 24;
double wheelScale(QRect bounds) { return qMin(bounds.width(), bounds.height()) / 244.; }
}

const PieDefinition &pieDefinition(PieContext context) { return menus.at(int(context)); }
QString pieLabel(PieCommand command) { return QString::fromUtf8(commands[int(command)].label); }

QList<PieCommand> loadPie(PieContext context) {
    const auto &menu = pieDefinition(context);
    const auto keys = QSettings("PicoGameEngine", "SceneStudio").value(settingsKey(context)).toStringList();
    QList<C> layout;
    for (const auto &key : keys) {
        for (auto cmd : menu.available) {
            if (key == commands[int(cmd)].key && !layout.contains(cmd)) layout.append(cmd);
        }
        if (layout.size() == 8) break;
    }
    return layout.size() >= 2 ? layout : menu.defaults;
}

void savePie(PieContext context, const QList<PieCommand> &layout) {
    QSettings settings("PicoGameEngine", "SceneStudio");
    if (layout == pieDefinition(context).defaults) {
        settings.remove(settingsKey(context));
        return;
    }
    QStringList keys;
    for (auto cmd : layout) keys << commands[int(cmd)].key;
    settings.setValue(settingsKey(context), keys);
}

QRectF pieLabelRect(QRect bounds, int index, int count) {
    const double angle = qDegreesToRadians(index * 360. / count);
    const double scale = wheelScale(bounds);
    const QPointF center = QRectF(bounds).center() + QPointF(std::sin(angle), -std::cos(angle)) * (77 * scale);
    return QRectF(center.x()-36*scale, center.y()-22*scale, 72*scale, 44*scale);
}

int pieSector(QPointF point, QRect bounds, int count) {
    const QPointF d = (point - QRectF(bounds).center()) / wheelScale(bounds);
    const double r = std::hypot(d.x(), d.y());
    if (r < hole || r > radius) return -1;
    const double degrees = qRadiansToDegrees(std::atan2(d.x(), -d.y()));
    return qFloor((degrees + 360.) * count / 360. + .5) % count;
}

void paintPie(QPainter &p, QRect bounds, const QPalette &palette, const QList<C> &layout,
              int selected, bool editing, int existing) {
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    p.translate(QRectF(bounds).center());
    p.scale(wheelScale(bounds), wheelScale(bounds));
    const QRectF circle(-radius,-radius,2*radius,2*radius), center(-hole,-hole,2*hole,2*hole);
    const double span = 360. / layout.size();
    QPainterPath existingWedge;
    for (int i = 0; i < layout.size(); ++i) {
        const double start = 90 - i * span + span / 2;
        QPainterPath wedge;
        wedge.arcMoveTo(circle, start);
        wedge.arcTo(circle, start, -span);
        wedge.arcTo(center, start - span, span);
        wedge.closeSubpath();
        p.setPen(QPen(palette.mid().color(), 1));
        p.setBrush(i == selected ? palette.highlight() : palette.button());
        p.drawPath(wedge);
        if (i == existing && i != selected) existingWedge = wedge;
        if (editing) {
            p.setPen(palette.color(i == selected ? QPalette::HighlightedText : QPalette::ButtonText));
            p.drawText(pieLabelRect(QRect(-122,-122,244,244), i, layout.size()),
                       Qt::AlignCenter | Qt::TextWordWrap, pieLabel(layout[i]));
        }
    }
    if (!existingWedge.isEmpty()) {
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(palette.highlight().color(), 2.5, Qt::DashLine));
        p.drawPath(existingWedge);
    }
    p.setBrush(palette.base());
    p.setPen(palette.mid().color());
    p.drawEllipse(center);
    p.setPen(palette.text().color());
    if (!editing) p.drawText(center, Qt::AlignCenter, "×");
    p.restore();
}
