#pragma once
#include "document.hpp"
#include <QRectF>
#include <QJsonArray>

class QPainter;
struct ArenaRound {
    struct Rival {
        QPointF home, position;
        double scale, height;
        int hp;
        bool visible = false;
    };
    ArenaRules rules;
    QVector<Rival> rivals;
    QVector<QRectF> cover;
    double eyeHeight = 1.2;
    int shooter = -1;
    int shield = 0, target = -1, attacker = -1, score = 0;
    double time = 0, nextAttack = 0, cooldown = 0, hurt = 0;
    int hitRival = -1;
    double hitTime = 0;
    bool started = false;
    ArenaRound(const Scene &scene, const Library &library);
    QJsonArray data(const Library &library) const;
    bool clear(QPointF from, QPointF to) const;
    bool occupied(QPointF p) const;
    bool advance(double dt, QPointF eye, double angle, bool fire);
    void paint(QPainter &p, QPointF eye, double angle) const;
    static QString validate(const Scene &scene);
};
