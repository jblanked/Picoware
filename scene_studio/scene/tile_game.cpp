#include "gameplay.hpp"
#include "tile_game.hpp"
#include <QJsonArray>
#include <QSet>

TileGame TileGame::starter() {
    TileGame game;
    game.rows = {"############", "#P..*......#", "#.###..##..#", "#...#..*...#",
                 "#.*.#.###..#", "#...#......#", "#.###.###..#", "#.....*....#",
                 "#..........#", "############"};
    game.frames = {
        "00222200" "02222220" "02111120" "02131120" "00222200" "00333300" "00300300" "02200000",
        "00222200" "02222220" "02111120" "02131120" "00222200" "00333300" "00300300" "00000220",
        "00020000" "00212000" "02111200" "21111120" "02333200" "00232000" "00020000" "00000000",
        "00020000" "00012000" "00211200" "00211200" "00233200" "00032000" "00020000" "00000000"};
    return game;
}

QJsonObject TileGame::json() const {
    QJsonArray sprites;
    for (const auto &frame : frames) sprites.append(frame);
    QJsonObject data{{"title", title}, {"rows", QJsonArray::fromStringList(rows)}, {"frames", sprites}, {"sound", sound}};
    if (!rules.isEmpty()) data.insert("rules",rules);
    return data;
}

QPoint TileGame::start() const {
    for (int y = 0; y < rows.size(); ++y) {
        const int x = rows[y].indexOf('P');
        if (x >= 0) return {x, y};
    }
    return {-1, -1};
}

int TileGame::gemCount() const {
    int total = 0;
    for (const auto &row : rows) total += row.count('*');
    return total;
}

bool TileGame::read(const QJsonObject &j, TileGame &game) {
    TileGame result;
    if (j.contains("rules")) {
        result.rules=j["rules"].toArray();
        if (!j["rules"].isArray() || !validateRules(result.rules,GameKind::Tiles).isEmpty()) return false;
    }
    result.title = j["title"].toString();
    if (result.title.trimmed().isEmpty() || result.title.size() > 28 || !j["sound"].isBool()) return false;
    result.sound = j["sound"].toBool();
    const auto rows = j["rows"].toArray(), frames = j["frames"].toArray();
    if (rows.size() < 3 || rows.size() > 20 || frames.size() != 4) return false;
    const auto width = rows.first().toString().size();
    if (width < 3 || width > 20) return false;
    int starts = 0;
    for (const auto &v : rows) {
        const auto row = v.toString();
        if (row.size() != width) return false;
        for (auto c : row) if (!QStringLiteral(".#*P").contains(c)) return false;
        starts += row.count('P');
        result.rows.append(row);
    }
    if (starts != 1) return false;
    for (int i = 0; i < 4; ++i) {
        result.frames[i] = frames[i].toString();
        if (result.frames[i].size() != 64) return false;
        for (auto c : result.frames[i]) if (c < '0' || c > '3') return false;
    }
    game = result;
    return true;
}

QString TileGame::playError() const {
    if (!gemCount()) return "Paint at least one Gem before playing.";
    QList<QPoint> pending{start()};
    QSet<QPoint> visited{start()};
    int reachable = 0;
    while (!pending.isEmpty()) {
        const QPoint pos = pending.takeLast();
        if (rows[pos.y()][pos.x()] == '*') ++reachable;
        for (const QPoint offset : {QPoint(1,0), QPoint(-1,0), QPoint(0,1), QPoint(0,-1)}) {
            const QPoint next = pos + offset;
            if (next.y()<0 || next.y()>=rows.size() || next.x()<0 || next.x()>=rows.first().size() ||
                rows[next.y()][next.x()]=='#' || visited.contains(next)) continue;
            visited.insert(next);
            pending.append(next);
        }
    }
    return reachable==gemCount() ? QString() : QString("Open a path from Player start to all gems. %1 unreachable.").arg(gemCount()-reachable);
}
