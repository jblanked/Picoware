#pragma once
#include "document.hpp"
#include <QSet>
#include <QTransform>
#include <algorithm>
#include <cmath>

namespace arrangement {
enum class Command { AlignX, AlignY, AlignZ, DistributeX, DistributeY, DistributeZ, Transform };

inline bool distributes(Command command) {
    return command == Command::DistributeX || command == Command::DistributeY || command == Command::DistributeZ;
}

inline void lineUp(QVector<Object> &objects, QList<int> indices, int active, Command command) {
    auto coordinate = [&](int i) -> double & {
        if (command == Command::AlignX || command == Command::DistributeX) return objects[i].position.rx();
        if (command == Command::AlignY || command == Command::DistributeY) return objects[i].height;
        return objects[i].position.ry();
    };
    if (!distributes(command)) {
        const double target = coordinate(active);
        for (int i : indices) coordinate(i) = target;
        return;
    }
    // Break ties by scene order so repeating an operation is predictable.
    std::sort(indices.begin(), indices.end(), [&](int a, int b) {
        return coordinate(a) == coordinate(b) ? a < b : coordinate(a) < coordinate(b);
    });
    const double first = coordinate(indices.first());
    const double step = (coordinate(indices.last()) - first) / (indices.size() - 1);
    for (int i = 1; i < indices.size() - 1; ++i) coordinate(indices[i]) = first + i * step;
}

// Use a draft so a limit on one member never distorts the rest of the group.
inline QString transform(QVector<Object> &objects, const QSet<int> &indices,
                         double pitch, double yaw, double roll, double factor) {
    pitch = std::remainder(pitch, 360.);
    yaw = std::remainder(yaw, 360.);
    roll = std::remainder(roll, 360.);
    if (pitch == 0 && yaw == 0 && roll == 0 && factor == 1.) return {};
    QPointF pivot;
    double height = 0;
    for (int i : indices) {
        pivot += objects[i].position;
        height += objects[i].height;
    }
    pivot /= indices.size();
    height /= indices.size();
    // Match Object::orientation (roll, pitch, then positive yaw from X to Z).
    // QTransform keeps origin calculations in double precision at the world limits.
    QTransform xy, yz, xz;
    xy.rotate(roll);
    yz.rotate(pitch);
    xz.rotate(yaw);
    const auto rotation = QQuaternion::fromEulerAngles(pitch, -yaw, roll);
    for (int i : indices) {
        auto &object = objects[i];
        const QPointF offset = object.position - pivot;
        const QPointF rolled = xy.map(QPointF(offset.x(), object.height - height));
        const QPointF tilted = yz.map(QPointF(rolled.y(), offset.y()));
        const QPointF ground = xz.map(QPointF(rolled.x(), tilted.y()));
        if (factor != 1. || yaw != 0 || roll != 0) object.position.setX(pivot.x() + ground.x() * factor);
        if (factor != 1. || yaw != 0 || pitch != 0) object.position.setY(pivot.y() + ground.y() * factor);
        if (factor != 1. || pitch != 0 || roll != 0) object.height = height + tilted.x() * factor;
        if (pitch != 0 || roll != 0)
            object.setOrientation(rotation * object.orientation());
        else if (yaw != 0)
            object.angle = std::remainder(object.angle + yaw, 360.);
        if (factor != 1.) {
            for (double &scale : object.scale) {
                scale *= factor;
                if (scale < .1 - 1e-10 || scale > 8. + 1e-10)
                    return "Scale would exceed the 0.1 to 8 range. Choose a factor closer to 1.";
                scale = std::clamp(scale, .1, 8.);
            }
        }
        if (std::abs(object.position.x()) > worldRadius + 1e-10 ||
            std::abs(object.position.y()) > worldRadius + 1e-10 ||
            std::abs(object.height) > heightLimit + 1e-10)
            return "A prop would leave the scene bounds. Move the group inward or reduce the transform.";
        object.position.rx() = std::clamp(object.position.x(), -double(worldRadius), double(worldRadius));
        object.position.ry() = std::clamp(object.position.y(), -double(worldRadius), double(worldRadius));
        object.height = std::clamp(object.height, -double(heightLimit), double(heightLimit));
    }
    return {};
}
} // namespace arrangement
