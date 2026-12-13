#include "arena.hpp"
#include "play_geometry.hpp"
#include <QDataStream>
#include <QIODevice>
#include <QPainter>
#include <QtMath>
#include <algorithm>

QString ArenaRound::validate(const Scene &scene) {
    int count = 0;
    for (const auto &obj : scene.objects) {
        if (obj.asset != "humanoid") continue;
        ++count;
        if (QLineF(obj.position,scene.spawn).length()<.32+.35*obj.scale[1])
            return "Player start overlaps a humanoid opponent. Move one of them.";
        if (!obj.event.trigger.isEmpty()) return "Remove object events from rivals. Use Gameplay and Logic… for opponent rules.";
        if (obj.scale[0]!=obj.scale[1] || obj.scale[0]!=obj.scale[2] || obj.rotationX || obj.rotationZ)
            return "Arena rivals need an upright humanoid with uniform scale.";
    }
    if (!count || count > 5)
        return QString("An arena needs 1 to 5 humanoid opponents. Found %1.").arg(count);
    return {};
}

ArenaRound::ArenaRound(const Scene &scene, const Library &library)
    : rules(*scene.arena), eyeHeight(scene.eyeHeight), shield(rules.shield) {
    for (const auto &o : scene.objects) {
        if (o.asset == "humanoid") {
            if (rivals.size()<5) rivals.append({o.position,o.position,o.scale[1],o.height,rules.enemyHP});
            continue;
        }
        if (o.event.trigger=="touch") continue;
        const auto asset = library.constFind(o.asset);
        if (asset==library.cend()) continue;
        const auto rotation = o.orientation();
        QVector3D low(1e9,1e9,1e9),high=-low;
        for (const auto &f : asset->faces) {
            for (int i=0; i<9; i+=3) {
                const auto v = rotation.rotatedVector({float(f.v[i]*o.scale[0]),
                    float(f.v[i+1]*o.scale[1]),float(f.v[i+2]*o.scale[2])});
                for (int axis=0; axis<3; ++axis) {
                    low[axis]=std::min(low[axis],v[axis]);
                    high[axis]=std::max(high[axis],v[axis]);
                }
            }
        }
        if (low.y()+o.height <= scene.eyeHeight && high.y()+o.height >= scene.eyeHeight)
            cover.append(QRectF(o.position+QPointF(low.x(),low.z()), o.position+QPointF(high.x(),high.z())));
    }
}

// One shared model per asset, regardless of the number of opponents.
QJsonArray ArenaRound::data(const Library &library) const {
    auto model = [&](QString key) {
        QByteArray packed;
        QDataStream out(&packed,QIODevice::WriteOnly);
        out.setByteOrder(QDataStream::LittleEndian);
        out.setFloatingPointPrecision(QDataStream::SinglePrecision);
        for (const auto &face : library.constFind(key)->faces) {
            for (float v : face.v) out << v;
            out << quint16(face.color);
        }
        return encodePlayMesh(packed);
    };
    QJsonArray starts, bounds;
    for (const auto &r : rivals) starts.append(QJsonArray{r.home.x(),r.home.y(),r.scale,r.height});
    for (const auto &b : cover) bounds.append(QJsonArray{b.left(),b.top(),b.right(),b.bottom()});
    return {rules.json(),starts,bounds,model("humanoid"),model("pulse-pistol")};
}

bool ArenaRound::clear(QPointF from, QPointF to) const {
    const auto d = to-from;
    for (const auto &b : cover) {
        double begin=0,end=1;
        auto crosses = [&](double origin,double delta,double low,double high) {
            if (std::abs(delta)<1e-6) return origin>=low && origin<=high;
            double a=(low-origin)/delta, z=(high-origin)/delta;
            begin=std::max(begin,std::min(a,z));
            end=std::min(end,std::max(a,z));
            return begin<=end;
        };
        if (crosses(from.x(),d.x(),b.left(),b.right()) && crosses(from.y(),d.y(),b.top(),b.bottom()))
            return false;
    }
    return true;
}

bool ArenaRound::occupied(QPointF p) const {
    for (const auto &r : rivals)
        if (r.hp && QLineF(p,r.position).length() < .32+.35*r.scale) return true;
    return false;
}

bool ArenaRound::advance(double dt, QPointF eye, double angle, bool fire) {
    const double fx=std::cos(angle), fz=std::sin(angle);
    if (fire) started=true;
    if (started) time+=dt;
    hurt=std::max(0.,hurt-dt);
    hitTime=std::max(0.,hitTime-dt);
    cooldown=std::max(0.,cooldown-dt);
    double best=1e9;
    target=-1;
    for (int i=0; i<rivals.size(); ++i) {
        auto &r=rivals[i];
        if (!r.hp) continue;
        const auto p=r.home+QPointF(0,.62*std::sin(time*(1.1+.12*i))*(i%2 ? -1 : 1));
        if (QLineF(p,eye).length() >= .32+.35*r.scale && clear(r.home,p)) r.position=p;
        const auto d=r.position-eye;
        const double depth=d.x()*fx+d.y()*fz, side=d.y()*fx-d.x()*fz;
        r.visible=clear(eye,r.position);
        if (r.visible && depth>0 && depth<best && std::abs(side)<=.35*r.scale+.032*depth) {
            best=depth;
            target=i;
        }
    }
    const bool shoot=fire && cooldown<=0;
    if (shoot) {
        cooldown=.24;
        hitRival=target;
        hitTime=hitRival>=0 ? .55 : 0;
        if (hitRival>=0 && --rivals[hitRival].hp==0) { ++score; target=-1; }
    }
    if (started) {
        if (attacker<0 || !rivals[attacker].hp || !rivals[attacker].visible) {
            int last=attacker;
            attacker=-1;
            for (int j=1; j<=rivals.size(); ++j) {
                const int n=(last+j)%rivals.size();
                if (rivals[n].hp && rivals[n].visible) { attacker=n; break; }
            }
            nextAttack=time+rules.interval/1000.;
        } else if (time>=nextAttack) {
            shooter=attacker;
            --shield;
            hurt=.28;
            attacker=-1;
        }
    }
    return shoot && hitRival>=0;
}

void ArenaRound::paint(QPainter &p, QPointF eye, double angle) const {
    const QColor panel("#0c172d"), cyan("#48f9ff"), red("#ff536a"), gold("#ffbf4a");
    if (hurt>0) {
        p.setPen(QPen(red,10));
        p.drawRect(0,0,320,320);
    }
    const double fx=std::cos(angle),fz=std::sin(angle);
    auto label=[&](QRect rect,QString text,QColor color) {
        p.fillRect(rect,panel); p.setPen(color); p.drawText(rect,Qt::AlignCenter,text);
    };
    QFont font=p.font(); font.setBold(true); font.setPixelSize(12); p.setFont(font);
    for (int i=0;i<rivals.size();++i) {
        const auto &r=rivals[i];
        if (!r.hp) continue;
        auto d=r.position-eye;
        const double depth=d.x()*fx+d.y()*fz,side=d.y()*fx-d.x()*fz;
        if (r.visible && depth>.1) {
            const int x=qRound(160+320*side/depth);
            const int y=std::max(36,qRound(160-320*(r.height+1.8*r.scale-eyeHeight)/depth)-13);
            if (hurt>0 && shooter==i) {
                p.setPen(QPen(red,3));
                p.drawLine(x-qRound(93*r.scale/depth),qRound(160+320*(eyeHeight-1.08*r.scale-r.height)/depth),160,238);
            }
            p.fillRect(x-16,y,32,7,panel);
            if (hitTime>0 && hitRival==i)
                p.fillRect(x-15,y+1,30*(r.hp+1)/rules.enemyHP,5,Qt::white);
            p.fillRect(x-15,y+1,30*r.hp/rules.enemyHP,5,i==attacker ? gold : red);
        }
    }
    label({7,7,92,21},QString("SHIELD  %1").arg(shield),cyan);
    label({221,7,92,21},QString("OUT  %1 / %2").arg(score).arg(rivals.size()),Qt::white);
    p.fillRect(108,7,104,21,panel);
    p.fillRect(159,9,2,17,cyan);
    for (const auto &r : rivals) if (r.hp) {
        auto d=r.position-eye;
        const int x=160+int(14*std::atan2(d.y()*fx-d.x()*fz,d.x()*fx+d.y()*fz));
        p.fillRect(x-2,15,5,5,r.visible ? red : gold);
    }
    if (attacker>=0) p.fillRect(108,26,int(104*std::clamp(1.-(nextAttack-time)*1000/rules.interval,0.,1.)),3,gold);
    const QColor aim=target>=0 ? cyan : QColor(Qt::white);
    for (int sign : {-1,1}) {
        p.fillRect(156+sign*10,158,9,5,panel); p.fillRect(158,156+sign*10,5,9,panel);
        p.fillRect(157+sign*10,159,7,3,aim); p.fillRect(159,157+sign*10,3,7,aim);
    }
    p.fillRect(159,159,3,3,aim);
    if (cooldown>.10) {
        p.setPen(QPen(hitRival>=0 ? gold : cyan,3));
        p.drawLine(199,201,167,168);
        p.fillRect(191,193,16,16,gold);
        p.fillRect(195,197,8,8,Qt::white);
    }
    if (hitTime>0) {
        const int hp=rivals[hitRival].hp;
        const QColor ink=hp ? gold : red;
        for (int dx : {-1,1}) for (int dy : {-1,1}) {
            const QLine stroke(160+dx*8,160+dy*8,160+dx*18,160+dy*18);
            p.setPen(QPen(panel,7)); p.drawLine(stroke);
            p.setPen(QPen(ink,4)); p.drawLine(stroke);
        }
        label({114,192,92,21},hp ? QString("HIT  %1 HP").arg(hp) : QString("RIVAL OUT"),ink);
    }
    if (!started) label({10,287,156,22},"SPACE / CLICK   •   FIRE",Qt::white);
}
