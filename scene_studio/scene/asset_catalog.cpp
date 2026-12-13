#include "asset_catalog.hpp"
#include "asset_document.hpp"
#include <QApplication>
#include <QClipboard>
#include <QContextMenuEvent>
#include <QKeyEvent>

namespace {
const QKeySequence duplicateKey(Qt::CTRL | Qt::Key_D);
const QKeySequence renameKey(Qt::Key_F2);
}

void AssetCatalog::enableMenu(Library &library, MenuItems items, MenuItems blank) {
    target = &library;
    primary = std::move(items);
    background = std::move(blank);
    assets->installEventFilter(this);
    assets->viewport()->installEventFilter(this);
    emptyAssetSearch->installEventFilter(this);
}

bool AssetCatalog::eventFilter(QObject *watched, QEvent *event) {
    if (event->type() == QEvent::ContextMenu) {
        auto *context = static_cast<QContextMenuEvent *>(event);
        showMenu(context->globalPos(), context->reason() == QContextMenuEvent::Keyboard);
        return true;
    }
    if (watched != assets || (event->type() != QEvent::ShortcutOverride && event->type() != QEvent::KeyPress))
        return false;
    auto *key = static_cast<QKeyEvent *>(event);
    const QKeySequence seq(key->keyCombination());
    const bool menu = seq == QKeySequence(Qt::Key_Menu) || seq == QKeySequence(Qt::SHIFT | Qt::Key_F10);
    if (!menu && seq != renameKey && seq != duplicateKey && !key->matches(QKeySequence::Delete)
        && !key->matches(QKeySequence::Copy))
        return false;
    // Keep scene commands from acting on the placed object behind the list.
    event->accept();
    if (event->type() == QEvent::ShortcutOverride || key->isAutoRepeat()) return true;
    if (menu) showMenu({}, true);
    else if (key->matches(QKeySequence::Delete)) confirmDelete();
    else if (key->matches(QKeySequence::Copy)) QApplication::clipboard()->setText(assets->currentName());
    else manage(seq == duplicateKey);
    return true;
}

void AssetCatalog::showMenu(QPoint position, bool keyboard) {
    auto *viewport = assets->viewport();
    auto *item = keyboard ? assets->currentItem()
                          : assets->isVisible() ? assets->itemAt(viewport->mapFromGlobal(position)) : nullptr;
    QMenu menu(this);
    menu.setObjectName("AssetMenu");
    if (item) {
        assets->setCurrentItem(item, QItemSelectionModel::ClearAndSelect);
        assets->setFocus();
        if (keyboard) position = viewport->mapToGlobal(assets->visualItemRect(item).center());
        const auto key = assets->currentKey();
        const bool custom = !bundledAsset(key);
        primary(menu, key);
        menu.addSeparator();
        menu.addAction(author::icon(author::Icon::Duplicate), "Duplicate…", duplicateKey, this, [this] { manage(true); });
        menu.addAction("Rename in Library…", renameKey, this, [this] { manage(false); })->setEnabled(custom);
        menu.addAction("Copy Name", QKeySequence::Copy, this, [this] {
            QApplication::clipboard()->setText(assets->currentName());
        });
        menu.addAction("Asset Details…", this, [this, key, details = item->toolTip()] {
            const auto group = assets->categories.get(key);
            QMessageBox box(QMessageBox::Information, "Asset Details", details, QMessageBox::Ok, this);
            box.setInformativeText("Category · " + (group.isEmpty() ? QString("Uncategorized") : group.toHtmlEscaped()));
            box.exec();
        });
        menu.addSeparator();
        menu.addAction(favorite->toolTip(), favorite, &QToolButton::click);
        menu.addAction(assign->icon(), assign->text(), assign, &QPushButton::click);
        menu.addSeparator();
        auto *erase = menu.addAction(author::icon(author::Icon::Delete), "Delete from Library…",
                                     QKeySequence::Delete, this, &AssetCatalog::confirmDelete);
        erase->setEnabled(custom);
        if (!custom) {
            menu.setToolTipsVisible(true);
            erase->setToolTip("Built-in assets stay in the library. Duplicate one to create a custom copy.");
        }
    } else if (background) {
        background(menu, {});
    }
    if (!menu.isEmpty()) menu.exec(position);
}

void AssetCatalog::manage(bool duplicate) {
    const auto key = assets->currentKey();
    if (!target->contains(key) || (!duplicate && bundledAsset(key))) return;
    const auto original = target->value(key);
    const auto display = assets->currentName();
    QInputDialog prompt(this);
    prompt.setWindowTitle(duplicate ? "Duplicate Asset" : "Rename in Library");
    prompt.setLabelText(duplicate ? "Name for the new library copy" :
                        "Library name only. Scene objects and source files keep their names.");
    prompt.setOkButtonText(duplicate ? "Duplicate" : "Rename");
    prompt.setTextValue(duplicate ? display.left(250) + " copy" : display);
    if (!prompt.exec()) return;
    const auto name = prompt.textValue().trimmed();
    if (name.isEmpty() || name.size() > 255) {
        QMessageBox::warning(this, prompt.windowTitle(), "Enter a name between 1 and 255 characters.");
        return;
    }
    for (int i = 0; i < assets->count(); ++i) {
        const auto *item = assets->item(i);
        if (!duplicate && item->data(Qt::UserRole).toString() == key) continue;
        if (item->text().section('\n', 0, 0).compare(name, Qt::CaseInsensitive) == 0) {
            QMessageBox::warning(this, prompt.windowTitle(), "That name is already in the library.");
            return;
        }
    }
    if (!duplicate) {
        // Asset names are part of the content hash. A local label must never
        // change references in a scene, project, undo record or grid placement.
        QSettings settings("PicoGameEngine", "SceneStudio");
        if (name == original.name) settings.remove("library/names/" + key);
        else settings.setValue("library/names/" + key, name);
        settings.sync();
        refresh(*target, key);
        return;
    }
    try {
        // Bundled models have decoded faces but no serialized mesh bytes.
        Asset copy = original.imported() ? original : author::Document::fromAsset(original).compile(name, false);
        copy.name = name;
        const auto id = copy.key();
        if (bundledAsset(id) || (target->contains(id) && !assets->removed.contains(id)))
            throw QString("This copy already exists. Choose a different name.");
        QString error;
        if (!storeAsset(copy, *target, error)) throw error;
        assets->categories.assign(id, assets->categories.get(key));
        refresh(*target, id);
    } catch (const QString &error) {
        QMessageBox::warning(this, prompt.windowTitle(), error);
    }
}

void AssetCatalog::confirmDelete() {
    const auto key = assets->currentKey();
    if (bundledAsset(key) || !target->contains(key)) return;
    const auto asset = target->value(key);
    const auto name = assets->currentName();
    QMessageBox confirm(QMessageBox::Warning, "Delete from Library", {}, QMessageBox::Cancel, this);
    confirm.setTextFormat(Qt::PlainText);
    confirm.setText(QString("Delete “%1” from the library?").arg(name));
    confirm.setInformativeText("This removes the library copy, its favorite and its category. "
                               "Placed objects, saved scenes and original files stay intact. "
                               "Scene Undo cannot restore this entry.");
    auto *erase = confirm.addButton("Delete", QMessageBox::DestructiveRole);
    confirm.setDefaultButton(QMessageBox::Cancel);
    confirm.setEscapeButton(QMessageBox::Cancel);
    confirm.exec();
    if (confirm.clickedButton() != erase) return;
    QString error;
    if (!deleteLibraryCopy(key, asset, error)) {
        QMessageBox::warning(this, "Delete from Library", error);
        return;
    }
    if (assets->favorite()) assets->toggleFavorite();
    assets->categories.assign(key, {});
    refresh(*target);
}
