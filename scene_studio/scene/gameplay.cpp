#include "gameplay.hpp"
#include "node_graph.hpp"
#include "document.hpp"
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFontDatabase>
#include <QHeaderView>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QSpinBox>
#include <QSignalBlocker>
#include <QTableWidget>
#include <QTabWidget>
#include <QVBoxLayout>
#include <algorithm>

RuleVocabulary::RuleVocabulary(GameKind kind) {
    if (kind==GameKind::Tiles) triggers << "step";
    else triggers << "touch" << "interact";
    if (kind!=GameKind::Room) tests << "score";
    if (kind==GameKind::Arena) {
        triggers << "hit" << "out" << "damage";
        tests << "shield";
        actions << "heal";
    }
}

namespace {
QString checkRow(const QStringList &r, const RuleVocabulary &v) {
    if (r.size()!=5 || !v.triggers.contains(r[0])) return "Choose a valid trigger.";
    if (!v.tests.contains(r[1])) return "Unknown condition.";
    if (!v.actions.contains(r[3])) return "Unknown action.";
    auto number=[](const QString &s,int min,int max) {
        bool ok=false;
        int n=s.toInt(&ok);
        return ok && QString::number(n)==s && n>=min && n<=max;
    };
    if (r[1]=="always" && !r[2].isEmpty()) return "Always needs no condition value.";
    if (r[1]!="always" && r[2].trimmed().isEmpty()) return "Enter the condition value.";
    if ((r[1]=="score" || r[1]=="shield") && !number(r[2],0,400)) return "Use a whole number from 0 to 400.";
    if (r[3]=="chime" && !r[4].isEmpty()) return "Chime needs no action value.";
    if (r[3]!="chime" && r[4].trimmed().isEmpty()) return "Enter the action value.";
    if (r[3]=="heal" && !number(r[4],1,50)) return "Heal needs a whole number from 1 to 50.";
    for (int i : {2,4}) {
        if (r[i].contains('"') || r[i].contains('\n') || r[i].contains('\r'))
            return "Use a single line without double quotes.";
        const int limit=i==4 && (r[3]=="message" || r[3]=="finish" || r[3]=="fail") ? 36 : 28;
        if (r[i].size()>limit) return QString("Keep the value within %1 characters.").arg(limit);
    }
    return {};
}

QStringList fields(const QJsonValue &row) {
    QStringList r;
    for (const auto &value : row.toArray()) r<<value.toString();
    return r;
}

QString formatScript(const QJsonArray &rules) {
    QStringList lines;
    auto quote=[](QString s){ return s.contains(' ') || s.contains('\t') ? "\""+s+"\"" : s; };
    for (const auto &row : rules) {
        const auto r=fields(row);
        QString line="on "+r[0];
        if (r[1]!="always") line+=" if "+r[1]+" "+quote(r[2]);
        line+=" -> "+r[3];
        if (!r[4].isEmpty()) line+=" "+quote(r[4]);
        lines<<line;
    }
    return lines.join('\n');
}

QString parseScript(const QString &source, const RuleVocabulary &v, QJsonArray &rules) {
    static const QRegularExpression pattern(R"rule(^on\s+(\w+)(?:\s+if\s+(\w+)\s+("[^"]*"|[^"\s]+))?\s+->\s+(\w+)(?:\s+("[^"]*"|[^"\s]+))?$)rule");
    auto unquote=[](QString s){ return s.startsWith('"') ? s.mid(1,s.size()-2) : s; };
    int line=0;
    for (const auto &raw : source.split('\n')) {
        ++line;
        if (raw.trimmed().isEmpty()) continue;
        const auto m=pattern.match(raw.trimmed());
        const QStringList row{m.captured(1),m.captured(2).isEmpty() ? QString("always") : m.captured(2),
                              unquote(m.captured(3)),m.captured(4),unquote(m.captured(5))};
        const auto error=m.hasMatch() ? checkRow(row,v) : QString("Expected on TRIGGER [if TEST VALUE] -> ACTION [VALUE].");
        if (!error.isEmpty()) return QString("Line %1 — %2").arg(line).arg(error);
        rules.append(QJsonArray::fromStringList(row));
    }
    return {};
}
}

QString validateRules(const QJsonArray &rules, GameKind kind) {
    const RuleVocabulary v(kind);
    for (int i=0;i<rules.size();++i) {
        const auto row=rules.at(i).toArray();
        for (const auto &value : row) if (!value.isString()) return "Invalid gameplay rule value.";
        const auto error=checkRow(fields(row),v);
        if (!error.isEmpty()) return QString("Rule %1 — %2").arg(i+1).arg(error);
    }
    return {};
}

void RuleContext::run(const QJsonArray &rules, const QString &trigger) {
    for (const auto &row : rules) {
        const auto r=row.toArray();
        if (r[0]!=trigger) continue;
        const auto test=r[1].toString(), value=r[2].toString(), action=r[3].toString(), arg=r[4].toString();
        if ((test=="has" && !items.contains(value)) || (test=="lacks" && items.contains(value)) ||
            (test=="score" && score!=value.toInt()) || (test=="shield" && (!shield || *shield!=value.toInt()))) continue;
        if (action=="message") { message=arg; notified=true; }
        else if (action=="chime") chime=true;
        else if (action=="give") items.insert(arg);
        else if (action=="take") items.remove(arg);
        else if (action=="heal" && shield) *shield=std::min(maximum,*shield+arg.toInt());
        else if (action=="finish" || action=="fail") { failed=action=="fail"; ending=arg; break; }
    }
}

bool editGameplay(QWidget *parent, Scene &draft, GameplayPage page) {
    const auto kind=draft.tiles ? GameKind::Tiles : draft.arena ? GameKind::Arena : GameKind::Room;
    const RuleVocabulary v(kind);
    auto &rules=draft.tiles ? draft.tiles->rules : draft.rules;
    QDialog dialog(parent);
    dialog.setWindowTitle("Gameplay and Logic");
    dialog.resize(780,480);
    QVBoxLayout layout(&dialog);
    auto *settings=new QHBoxLayout;
    layout.addLayout(settings);
    auto spin=[&](QString label,int low,int high,int value) {
        auto *box=new QSpinBox;
        box->setRange(low,high); box->setValue(value); box->setAccessibleName(label);
        settings->addWidget(new QLabel(label)); settings->addWidget(box);
        return box;
    };
    QSpinBox *hp=nullptr,*shield=nullptr,*delay=nullptr;
    if (draft.arena) {
        hp=spin("Enemy HP",2,20,draft.arena->enemyHP);
        shield=spin("Player shield",1,50,draft.arena->shield);
        delay=spin("Attack interval (ms)",500,10000,draft.arena->interval);
    }
    auto *tabs=new QTabWidget;
    layout.addWidget(tabs);
    auto *visual=new QWidget;
    auto *list=new QVBoxLayout(visual);
    auto *table=new QTableWidget(0,5);
    table->setHorizontalHeaderLabels({"When","Condition","Test value","Action","Action value"});
    table->setAccessibleName("Gameplay rules");
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    list->addWidget(table);
    auto addRow=[&](const QStringList &r) {
        const int i=table->rowCount(); table->insertRow(i);
        auto combo=[&](int c,const QStringList &options) {
            auto *box=new QComboBox;
            box->addItems(options); box->setCurrentText(r[c]);
            table->setCellWidget(i,c,box);
            QObject::connect(box,&QComboBox::activated,table,[table,box]{
                table->selectRow(table->indexAt(box->pos()).row());
            });
            return box;
        };
        combo(0,v.triggers);
        auto *test=combo(1,v.tests);
        auto *action=combo(3,v.actions);
        for (int c : {2,4}) table->setItem(i,c,new QTableWidgetItem(r[c]));
        auto track=[&](QComboBox *box,int col,QString empty) {
            auto *item=table->item(i,col);
            auto toggle=[box,item,empty] {
                const bool enabled=box->currentText()!=empty;
                if (!enabled) item->setText({});
                item->setFlags(enabled ? Qt::ItemIsSelectable|Qt::ItemIsEnabled|Qt::ItemIsEditable : Qt::NoItemFlags);
            };
            QObject::connect(box,&QComboBox::currentTextChanged,box,toggle);toggle();
        };
        track(test,2,"always");track(action,4,"chime");
    };
    auto populate=[&](const QJsonArray &rows) {
        table->setRowCount(0);
        for (const auto &r : rows) addRow(fields(r));
    };
    populate(rules);
    auto *bar=new QHBoxLayout; list->addLayout(bar);
    auto button=[&](QString text,auto fn) {
        auto *b=new QPushButton(text);b->setAutoDefault(false);bar->addWidget(b);
        QObject::connect(b,&QPushButton::clicked,&dialog,fn);
    };
    button("Add rule",[&]{ addRow({"start","always","","message","Ready!"});table->selectRow(table->rowCount()-1);table->scrollToBottom(); });
    button("Remove rule",[&]{ if (table->currentRow()>=0) table->removeRow(table->currentRow()); });
    auto rows=[&] {
        QJsonArray result;
        for (int i=0;i<table->rowCount();++i) {
            QJsonArray row;
            for (int c=0;c<5;++c) {
                if (auto *b=qobject_cast<QComboBox*>(table->cellWidget(i,c))) row.append(b->currentText());
                else row.append(table->item(i,c)->text().trimmed());
            }
            result.append(row);
        }
        return result;
    };
    auto move=[&](int offset) {
        int i=table->currentRow();
        if (i<0 || i+offset<0 || i+offset>=table->rowCount()) return;
        auto r=rows();auto val=r.takeAt(i);r.insert(i+offset,val);
        populate(r); table->selectRow(i+offset);
    };
    button("Move up",[&]{move(-1);}); button("Move down",[&]{move(1);});bar->addStretch();
    auto *script=new QPlainTextEdit;
    script->setAccessibleName("Gameplay script");
    script->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    script->setPlaceholderText("on start -> message \"Ready to play\"");
    tabs->addTab(visual,"Visual Rules");tabs->addTab(script,"Script");
    auto *hint=new QLabel("Rules run from top to bottom. Double-click a value to edit it.");
    hint->setWordWrap(true); layout.addWidget(hint);
    auto *status=new QLabel; status->setWordWrap(true);status->setTextFormat(Qt::PlainText);layout.addWidget(status);
    auto *buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);
    auto *check=buttons->addButton("Check rules",QDialogButtonBox::ActionRole);
    layout.addWidget(buttons);
    auto read=[&](int tab,QJsonArray &result) {
        QString issue;
        if (tab==0) { result=rows();issue=validateRules(result,kind); }
        else issue=parseScript(script->toPlainText(),v,result);
        status->setText(issue.isEmpty() ? QString("Rules checked · %1").arg(result.size()) : issue);
        return issue.isEmpty();
    };
    QObject::connect(tabs,&QTabWidget::currentChanged,&dialog,[&](int tab) {
        QJsonArray r;
        if (!read(1-tab,r)) { QSignalBlocker block(tabs);tabs->setCurrentIndex(1-tab);return; }
        if (tab) script->setPlainText(formatScript(r));else populate(r);
        hint->setText(tab ? "on TRIGGER [if TEST VALUE] -> ACTION [VALUE]    •    Quote values with spaces.\nTriggers   "+v.triggers.join(", ")+
            "\nTests   "+v.tests.mid(1).join(", ")+"    •    Actions   "+v.actions.join(", ") :
            "Rules run from top to bottom. Double-click a value to edit it.");
    });
    QObject::connect(check,&QPushButton::clicked,&dialog,[&]{QJsonArray r; read(tabs->currentIndex(),r);});
    QObject::connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    QObject::connect(buttons,&QDialogButtonBox::accepted,&dialog,[&]{
        QJsonArray r;
        if (!read(tabs->currentIndex(),r)) return;
        if (rules != r) draft.nodeLayout = logic::updateLayout(draft.nodeLayout,rules,r,kind);
        rules=r;
        if (draft.arena) draft.arena=ArenaRules{hp->value(),shield->value(),delay->value()};
        dialog.accept();
    });
    if (page == GameplayPage::Script) {
        tabs->setCurrentWidget(script);
        script->setFocus();
    }
    return dialog.exec()==QDialog::Accepted;
}
