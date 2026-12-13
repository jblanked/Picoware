#pragma once
#include "gameplay.hpp"
#include <QHash>
#include <QJsonObject>
#include <QPointF>
#include <QVector>
#include <cmath>

namespace logic {
enum Type { Trigger, Condition, Action };

struct Node {
    Type type;
    QString op, value;
    QPointF pos;
    int input = -1;
    int group = 0;
    QString name;
    bool takesValue() const {
        return op=="prompt" || (type != Trigger && op != "always" && op != "chime" && op!="empty");
    }
};

// One incoming wire per node. A trigger or condition can feed several actions.
// Action order in this list, independent of geometry, is the runtime rule order.
using Graph = QVector<Node>;

inline bool accepts(Type from, Type to) {
    return (from == Trigger && (to == Condition || to == Action)) ||
           (from == Condition && to == Action);
}

inline QString caption(const QString &op) {
    static const QHash<QString,QString> labels{
        {"go","Go to scene"}, {"empty","Add action"}, {"prompt","Interact"},
        {"start","Game starts"}, {"pickup","Item picked up"}, {"step","Player steps"},
        {"touch","Touch object"}, {"interact","Interact"}, {"hit","Hit rival"},
        {"out","Rival out"}, {"damage","Take damage"},
        {"always","Always"}, {"has","Has item"}, {"lacks","Missing item"},
        {"score","Score equals"}, {"shield","Shield equals"},
        {"message","Show message"}, {"give","Give item"}, {"take","Take item"},
        {"chime","Play chime"}, {"finish","End game"}, {"fail","Fail level"}, {"heal","Restore shield"}
    };
    return labels.value(op,op);
}

inline QString compile(const Graph &graph, GameKind kind, QJsonArray &rows) {
    rows = {};
    QSet<int> used;
    for (int i = 0; i < graph.size(); ++i) {
        const auto &node = graph[i];
        if (node.type == Trigger) continue;
        if (node.input < 0 || node.input >= graph.size() || !accepts(graph[node.input].type, node.type))
            return QString("Connect the red input on %1.").arg(caption(node.op));
        used.insert(node.input);
    }
    for (int i = 0; i < graph.size(); ++i) {
        const auto &node = graph[i];
        if (node.type != Action) {
            if (!used.contains(i)) return QString("Connect the red output on %1 or remove it.").arg(caption(node.op));
            continue;
        }
        const auto &source = graph[node.input];
        if (source.type == Trigger)
            rows.append(QJsonArray{source.op, "always", "", node.op, node.value});
        else
            rows.append(QJsonArray{graph[source.input].op, source.op, source.value, node.op, node.value});
    }
    return validateRules(rows, kind);
}

inline Graph fromRules(const QJsonArray &rows) {
    Graph graph;
    int y = 0;
    for (const auto &row : rows) {
        const QJsonArray r = row.toArray();
        const int start = graph.size();
        graph << Node{Trigger, r[0].toString(), {}, QPointF(0,y)}
              << Node{Condition, r[1].toString(), r[2].toString(), QPointF(222,y), start}
              << Node{Action, r[3].toString(), r[4].toString(), QPointF(444,y), start+1};
        y += 132;
    }
    return graph;
}

inline QJsonArray encode(const Graph &graph) {
    QJsonArray nodes;
    for (const auto &n : graph)
        nodes.append(QJsonArray{int(n.type), n.op, n.value, n.pos.x(), n.pos.y(), n.input, n.group, n.name});
    return nodes;
}

// Layouts and local presets can come from older editors. Never execute them
// directly or let a stale layout replace a scene's actual rules.
inline Graph decode(const QJsonArray &nodes) {
    Graph graph;
    for (const auto &value : nodes) {
        const auto r = value.toArray();
        int type = r[0].toInt(-1), input = r[5].toInt(-2), group = r[6].toInt(-1);
        if (r.size()!=8 || type<Trigger || type>Action || !r[1].isString() || !r[2].isString() ||
            !r[3].isDouble() || !r[4].isDouble() || std::abs(r[3].toDouble())>1e7 ||
            std::abs(r[4].toDouble())>1e7 || group<0 || group>nodes.size() || !r[7].isString() ||
            (type==Trigger ? input!=-1 : input<0 || input>=nodes.size())) return {};
        graph << Node{Type(type), r[1].toString(), r[2].toString(),
                      {r[3].toDouble(),r[4].toDouble()}, input, group, r[7].toString()};
    }
    return graph;
}

// Keep positions and frames for edits that still fit the same connections.
// Shared inputs cannot represent two different tests after a table edit.
inline QJsonArray updateLayout(const QJsonArray &layout, const QJsonArray &before,
                               const QJsonArray &after, GameKind kind) {
    if (layout.isEmpty() || before.size()!=after.size()) return {};
    Graph graph=decode(layout);
    QJsonArray check;
    if (!compile(graph,kind,check).isEmpty() || check!=before) return {};
    int index=0;
    for (auto &action : graph) {
        if (action.type!=Action) continue;
        const auto row=after[index++].toArray();
        action.op=row[3].toString();
        action.value=row[4].toString();
        auto &source=graph[action.input];
        if (source.type==Condition) {
            source.op=row[1].toString();
            source.value=row[2].toString();
            graph[source.input].op=row[0].toString();
        } else source.op=row[0].toString();
    }
    if (!compile(graph,kind,check).isEmpty() || check!=after) return {};
    return encode(graph);
}

// Reindex links when removing, extracting or reordering nodes.
inline Graph subset(const Graph &graph, const QList<int> &order) {
    QHash<int,int> indices, groups;
    for (int i=0; i<order.size(); ++i) indices.insert(order[i],i);
    Graph result;
    for (int index : order) {
        auto n = graph[index];
        n.input = indices.value(n.input,-1);
        if (n.group) {
            if (!groups.contains(n.group)) groups.insert(n.group,groups.size()+1);
            n.group = groups.value(n.group);
        }
        result << n;
    }
    return result;
}

inline Graph selectedRules(const Graph &graph, const QSet<int> &selected) {
    QSet<int> keep;
    for (int i=0; i<graph.size(); ++i) {
        if (graph[i].type != Action) continue;
        QSet<int> path;
        for (int n=i; n>=0; n=graph[n].input) path.insert(n);
        if (selected.isEmpty() || path.intersects(selected)) keep.unite(path);
    }
    QList<int> order;
    for (int i=0; i<graph.size(); ++i) if (keep.contains(i)) order << i;
    return subset(graph,order);
}
}
