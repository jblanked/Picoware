#pragma once
#include "asset_document.hpp"

namespace author {
struct Parameter {
    QString key, label;
    double initial, minimum, maximum;
    int decimals = 0;
    QStringList choices;
};
struct Generator {
    QString name;
    QVector<Parameter> fields;
    QJsonObject defaults(int seed = 42) const;
};
const QVector<Generator> &generators();
const Generator *generatorFor(const QJsonObject &recipe);
Document generate(const QJsonObject &recipe);
} // namespace author
