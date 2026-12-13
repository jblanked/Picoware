#include "help_reader.hpp"
#include <algorithm>
#include <QImageReader>
#include <QResizeEvent>
#include <QTextBlock>
#include <QTextCursor>
#include <QToolButton>
#include <QDir>
#include <QFile>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QScrollBar>
#include <QShortcut>
#include <QSignalBlocker>
#include <QSplitter>
#include <QTextBrowser>
#include <QVBoxLayout>

namespace {
class HelpTopic : public QListWidgetItem {
  public:
    using QListWidgetItem::QListWidgetItem;
    int relevance = 0;
    bool operator<(const QListWidgetItem &other) const override {
        const auto &topic = static_cast<const HelpTopic &>(other);
        if (relevance != topic.relevance) return relevance > topic.relevance;
        return data(Qt::UserRole).toUrl().path() < topic.data(Qt::UserRole).toUrl().path();
    }
};

// Keep the authored size as an upper bound when moving between a narrow dock
// and a wide window. Editing only image formats preserves browser history.
class Article : public QTextBrowser {
  public:
    Article() {
        setAccessibleName("Help article");
        document()->setDocumentMargin(10);
        document()->setDefaultStyleSheet("p, li {margin-bottom:6px} pre {white-space:pre-wrap}");
        connect(this,&QTextBrowser::sourceChanged,this,&Article::fitImages);
    }

  protected:
    void resizeEvent(QResizeEvent *event) override {
        QTextBrowser::resizeEvent(event);
        fitImages();
    }

  private:
    void fitImages() {
        const int room=viewport()->width()-2*int(document()->documentMargin())-2;
        if (room<=0) return;
        QTextCursor cursor(document());
        for (auto block=document()->begin();block.isValid();block=block.next()) {
            for (auto it=block.begin();!it.atEnd();++it) {
                const auto fragment=it.fragment();
                if (!fragment.charFormat().isImageFormat()) continue;
                auto image=fragment.charFormat().toImageFormat();
                constexpr int original=QTextFormat::UserProperty;
                if (!image.hasProperty(original)) {
                    const int width=image.width()>0 ? int(image.width()) :
                        QImageReader(":/help/"+image.name()).size().width();
                    if (width<=0) continue;
                    image.setProperty(original,width);
                }
                const int width=qMin(room,image.intProperty(original));
                if (width==image.width()) continue;
                image.setWidth(width);
                cursor.setPosition(fragment.position());
                cursor.movePosition(QTextCursor::NextCharacter,QTextCursor::KeepAnchor);
                cursor.setCharFormat(image);
            }
        }
    }
};

class HelpReader : public QWidget {
  public:
    HelpReader(QWidget *parent, const QString &initialArticle);

  protected:
    void showEvent(QShowEvent *event) override;
    void resizeEvent(QResizeEvent *event) override {
        QWidget::resizeEvent(event);
        const bool narrow=width()<670;
        if (compact==narrow) return;
        compact=narrow;
        browse->setVisible(compact);
        showTopics(false);
        if (!compact) split->setSizes({235,width()-235});
    }

  private:
    QString initialArticle;
    bool compact=false;
    QSplitter *split=new QSplitter;
    QWidget *sidebar=new QWidget;
    QListWidget *topics=new QListWidget;
    Article *page=new Article;
    QToolButton *browse=new QToolButton;

    void showTopics(bool show) {
        sidebar->setVisible(!compact || show);
        page->setVisible(!compact || !show);
        browse->setText(show ? "Article" : "Contents");
    }
};

HelpReader::HelpReader(QWidget *parent, const QString &article) : QWidget(parent), initialArticle(article) {
    setMinimumSize(245,145);
    setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Ignored);
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(5,4,5,5);
    outer->setSpacing(4);
    auto *nav = new QHBoxLayout;
    auto button=[nav](QString text) {
        auto *b=new QToolButton;
        b->setText(text);
        nav->addWidget(b);
        return b;
    };
    auto *back=button("Back");
    auto *forward=button("Forward");
    auto *home=button("Getting started");
    nav->addStretch();
    outer->addLayout(nav);
    auto *filter=new QHBoxLayout;
    auto *search = new QLineEdit;
    search->setPlaceholderText("Search help…");
    search->setAccessibleName("Search help");
    search->setClearButtonEnabled(true);
    setFocusProxy(search);
    filter->addWidget(search,1);
    browse->hide();
    filter->addWidget(browse);
    outer->addLayout(filter);
    outer->addWidget(split,1);
    split->setChildrenCollapsible(false);
    auto *contents = new QVBoxLayout(sidebar);
    contents->setContentsMargins(0,0,0,0);
    auto *section = new QLabel("Contents");
    contents->addWidget(section);
    auto *empty = new QLabel("No matching topics. Try a tool name or a shorter search.");
    empty->setWordWrap(true);
    empty->hide();
    contents->addWidget(empty);
    topics->setAccessibleName("Help topics");
    topics->setWordWrap(true);
    topics->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    topics->setResizeMode(QListWidget::Adjust);
    contents->addWidget(topics);
    split->addWidget(sidebar);
    split->addWidget(page);
    split->setStretchFactor(1,1);
    split->setSizes({235,665});
    connect(browse,&QToolButton::clicked,this,[this]{showTopics(sidebar->isHidden());});
    auto read=[this] {
        showTopics(false);
        page->setFocus();
    };
    connect(topics,&QListWidget::itemClicked,this,read);
    connect(topics,&QListWidget::itemActivated,this,read);
    QObject::connect(topics, &QListWidget::currentItemChanged, page, [this](QListWidgetItem *item) {
        if (item) page->setSource(item->data(Qt::UserRole).toUrl());
    });
    QObject::connect(page, &QTextBrowser::sourceChanged, topics, [this](const QUrl &url) {
        const QSignalBlocker block(topics);
        for (int i = 0; i < topics->count(); ++i)
            if (topics->item(i)->data(Qt::UserRole).toUrl().path() == url.path()) {
                topics->setCurrentRow(i);
                break;
            }
    });
    QObject::connect(search, &QLineEdit::textChanged, topics, [this, section, empty](const QString &query) {
        showTopics(true);
        const auto phrase = query.simplified();
        const auto words = phrase.split(' ', Qt::SkipEmptyParts);
        section->setText(words.isEmpty() ? "Contents" : "Search results");
        int matches = 0;
        for (int i = 0; i < topics->count(); ++i) {
            auto *item = static_cast<HelpTopic *>(topics->item(i));
            item->relevance = std::count_if(words.begin(), words.end(), [&](const QString &word) {
                return item->text().contains(word, Qt::CaseInsensitive);
            });
            const auto body = item->data(Qt::UserRole + 1).toString();
            // Prefer a complete command or example over scattered matches.
            if (words.size()>1 && body.contains(phrase,Qt::CaseInsensitive))
                item->relevance += words.size()+1;
            const bool match = std::all_of(words.begin(), words.end(), [&](const QString &word) {
                return body.contains(word, Qt::CaseInsensitive);
            });
            item->setHidden(!match);
            if (match) ++matches;
        }
        topics->sortItems();
        empty->setVisible(matches == 0);
    });
    QObject::connect(search, &QLineEdit::returnPressed, topics, [this,read] {
        for (int i = 0; i < topics->count(); ++i)
            if (!topics->item(i)->isHidden()) {
                topics->setCurrentRow(i);
                read();
                break;
            }
    });
    auto shortcut=[this](QKeySequence key,auto fn) {
        auto *binding=new QShortcut(key,this);
        binding->setContext(Qt::WidgetWithChildrenShortcut);
        connect(binding,&QShortcut::activated,this,fn);
    };
    shortcut(QKeySequence::Find,[search]{search->setFocus();search->selectAll();});
    shortcut(QKeySequence(Qt::ALT | Qt::Key_Left),[back]{back->click();});
    shortcut(QKeySequence(Qt::ALT | Qt::Key_Right),[forward]{forward->click();});
    back->setEnabled(false);
    forward->setEnabled(false);
    connect(back,&QToolButton::clicked,this,[this,read]{page->backward();read();});
    connect(forward,&QToolButton::clicked,this,[this,read]{page->forward();read();});
    connect(page,&QTextBrowser::backwardAvailable,back,&QToolButton::setEnabled);
    connect(page,&QTextBrowser::forwardAvailable,forward,&QToolButton::setEnabled);
    connect(home,&QToolButton::clicked,this,[this,search,read] {
        search->clear();
        topics->setCurrentRow(0);
        page->verticalScrollBar()->setValue(0);
        read();
    });
}

void HelpReader::showEvent(QShowEvent *event) {
    QWidget::showEvent(event);
    if (topics->count()) return;
    int first = 0;
    const QDir folder(":/help");
    for (const QString &name : folder.entryList({"*.html"}, QDir::Files, QDir::Name)) {
        QFile file(folder.filePath(name));
        if (!file.open(QIODevice::ReadOnly)) continue;
        QTextDocument doc;
        doc.setHtml(QString::fromUtf8(file.readAll()));
        const QString title = doc.metaInformation(QTextDocument::DocumentTitle);
        if (name == initialArticle) first = topics->count();
        auto *item = new HelpTopic(title, topics);
        item->setData(Qt::UserRole, QUrl("qrc:/help/" + name));
        item->setData(Qt::UserRole + 1, title + " " + doc.toPlainText());
    }
    topics->setCurrentRow(first);
}
}

QWidget *createHelpReader(QWidget *parent, const QString &initialArticle) {
    return new HelpReader(parent, initialArticle);
}
