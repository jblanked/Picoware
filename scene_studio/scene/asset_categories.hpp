#pragma once
#include "document.hpp"
#include <QSettings>

// Categories are local, like favorites. Never change a scene's content-addressed asset keys.
class AssetCategories {
    QVariantMap overrides;
    static QString preset(const QString &key) {
        static const QHash<QString, QString> groups = [] {
            QHash<QString, QString> result;
            auto group = [&](QString title, QString names) {
                for (const auto &name : names.split(' ')) result.insert(name, title);
            };
            group("Buildings", "house pillar wall-segment wooden-door circuit-wall");
            group("Nature", "barren-land barren-tree bush forestland grass grassland patch-of-flowers "
                            "patch-of-rocks rock tree bird");
            group("Props", "brass-key circuit-cover crate orb triangular-prism wooden-chair wooden-table");
            group("Characters", "beast bully creeper dragon ghoul-bully ghoul-creeper ghoul-horde ghoul-punk "
                                "ghoul goblin human-beast humanoid humanoid-crossbow-held humanoid-pistol-held "
                                "humanoid-rifle-held humanoid-rocket-launcher-held humanoid-shotgun-held "
                                "knight mage punk soldier spongebob wizard");
            group("Equipment", "crossbow pistol pulse-pistol rifle rocket-launcher shotgun");
            group("Effects", "arrow bullet fire-ball fire-blast lightning rocket shell");
            group("Vehicles", "racecar");
            group("Scenes", "scene");
            result.insert(exitBeaconAsset().key(), "Props");
            return result;
        }();
        return groups.value(key);
    }
  public:
    void reload() {
        overrides = QSettings("PicoGameEngine", "SceneStudio").value("library/categories").toMap();
    }
    QString get(const QString &key) const { return overrides.value(key, preset(key)).toString(); }
    void assign(const QString &key, const QString &category) {
        reload();
        if (category == preset(key)) overrides.remove(key);
        else overrides.insert(key, category);
        QSettings("PicoGameEngine", "SceneStudio").setValue("library/categories", overrides);
    }
};
