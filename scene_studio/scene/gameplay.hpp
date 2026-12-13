#pragma once
#include <QJsonArray>
#include <QSet>
#include <QStringList>

class QWidget;
struct Scene;
enum class GameKind { Tiles, Room, Arena };

// Each row is [trigger, condition, operand, action, argument]. Only validated
// rows reach the runtimes. Scripts never run as native Python or JavaScript.
QString validateRules(const QJsonArray &rules, GameKind kind);
struct RuleVocabulary {
    QStringList triggers{"start","pickup"}, tests{"always","has","lacks"}, actions{"message","give","take","chime","finish","fail"};
    explicit RuleVocabulary(GameKind kind);
};
enum class GameplayPage { VisualRules, Script };
bool editGameplay(QWidget *parent, Scene &draft, GameplayPage page = GameplayPage::VisualRules);
struct RuleContext {
    QSet<QString> &items;
    QString &message, &ending;
    int score = 0;
    int *shield = nullptr;
    int maximum = 0;
    bool chime = false, notified = false, failed = false;
    void run(const QJsonArray &rules, const QString &trigger);
};
