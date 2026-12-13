#define STUDIO_TESTS
#include "main.cpp"
#include "play_collision.hpp"
#include "blender.hpp"
#include "asset_generator.hpp"
#include <QTemporaryDir>
#include <QStandardPaths>
#include <QTest>
#include <QContextMenuEvent>
#include <QTabBar>
#include <QScrollArea>
#include <QScrollBar>
#include <archive.h>
#include <archive_entry.h>

#define CHECK(condition) do { if (!(condition)) qFatal("Line %d: %s",__LINE__,#condition); } while (false)

static QMap<QString,QByteArray> unzip(const QString &path) {
    QFile f(path);
    CHECK(f.open(QIODevice::ReadOnly));
    const auto bytes = f.readAll();
    archive *reader = archive_read_new();
    archive_read_support_format_zip(reader);
    CHECK(archive_read_open_memory(reader,bytes.constData(),bytes.size())==ARCHIVE_OK);
    archive_entry *entry;
    QMap<QString,QByteArray> contents;
    while (archive_read_next_header(reader,&entry)==ARCHIVE_OK) {
        QByteArray data(archive_entry_size(entry),Qt::Uninitialized);
        CHECK(archive_read_data(reader,data.data(),data.size())==data.size());
        contents.insert(QString::fromUtf8(archive_entry_pathname_utf8(entry)),data);
    }
    archive_read_free(reader);
    return contents;
}

// Use a real Qt file chooser and cancel either Qt's own prompt or the final-name prompt.
static void choose(const QString &path, int *count = nullptr) {
    QTimer::singleShot(40,[path,count] {
        auto *d = qobject_cast<QFileDialog*>(QApplication::activeModalWidget());
        CHECK(d);
        d->setDirectory(QFileInfo(path).absolutePath());
        auto *edit = d->findChild<QLineEdit*>("fileNameEdit");
        CHECK(edit);
        edit->setText(QFileInfo(path).fileName());
        if (count) {
            QTimer::singleShot(50,[count,d=QPointer<QFileDialog>(d)] {
                auto *box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
                CHECK(box);
                ++*count;
                box->reject();
                if (d) QTimer::singleShot(10,d,&QDialog::reject);
            });
        }
        QMetaObject::invokeMethod(d,"accept");
    });
}

struct StudioTest {
    static void logging(Editor &host) {
        QFile log(StudioLog::path());
        CHECK(log.open(QIODevice::ReadWrite) && log.readAll().contains("started on"));
        CHECK(log.resize(1024 * 1024));
        log.close();
        qWarning("Diagnostic rotation test");
        CHECK(QFile::exists(StudioLog::path() + ".1"));
        for (auto *action : host.findChildren<QAction*>()) {
            if (action->text() != "View Log…") continue;
            QTimer::singleShot(50, [] {
                auto *dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
                CHECK(dialog);
                auto *text = dialog->findChild<QPlainTextEdit*>();
                CHECK(text && text->isReadOnly() && text->toPlainText().contains("Diagnostic rotation test"));
                qInfo("Diagnostic refresh test");
                for (auto *b : dialog->findChildren<QPushButton*>())
                    if (b->text() == "Refresh") b->click();
                CHECK(text->toPlainText().contains("Diagnostic refresh test"));
                dialog->accept();
            });
            action->trigger();
            return;
        }
        qFatal("Missing View Log command");
    }

    static void textures(Editor &host, const QDir &root) {
        Library library;
        author::Workspace w(&host, library, {}, -1);
        w.setGeometry(host.rect());
        w.show();
        w.selection->setCurrentIndex(author::Islands);
        w.tabs->setCurrentIndex(author::TextureMode);
        CHECK(w.currentPick().mode == author::Triangles && w.currentPick().items.isEmpty());
        auto click = [&](const QString &label) {
            for (auto *b : w.findChildren<QPushButton*>())
                if (b->text() == label || b->accessibleName() == label) {
                    b->click();
                    return;
                }
            qFatal("Missing command %s", qPrintable(label));
        };
        auto &doc = w.state.doc;
        click("Project UVs");
        CHECK(author::checkUVs(doc.mesh).contains("overlap"));
        CHECK(author::checkUVs(doc.mesh.mid(0, 2)).contains("passed")); // shared diagonal
        w.uvMove[0]->setValue(.125);
        click("Apply UV transform");
        CHECK(author::checkUVs(doc.mesh).contains("outside"));
        auto flat = doc.compile("Mapped", false);
        CHECK(flat.texture.isEmpty() && flat.uv.size() == 12 * 24);
        QStringList errors;
        auto path = root.filePath("Mapped.sprite3d");
        CHECK(author::exportAsset(flat, path, true).isEmpty());
        CHECK(importAssets({path}, library, errors) == QStringList{flat.key()} && errors.isEmpty());
        CHECK(author::Document::fromAsset(library[flat.key()]).compile("Mapped", false).uv == flat.uv);

        w.chooseColor(qRgb(6,168,141));
        click("New Texture");
        CHECK(doc.compile("Mapped", false).uv == flat.uv);
        CHECK(doc.texture == author::readTexture(author::textureBytes(doc.texture)));
        const auto raw = root.filePath("square.rgb565");
        QFile pixels(raw);
        CHECK(pixels.open(QIODevice::WriteOnly) && pixels.write(QByteArray(32768, 'x')) == 32768);
        pixels.close();
        choose(raw);
        w.imageFile(false);
        CHECK(doc.texture.size() == QSize(128,128) && w.textureSize->currentData().toSize() == doc.texture.size());
        w.undo->trigger();
        CHECK(w.textureSize->currentData().toSize() == QSize(64,64));
        w.redo->trigger();
        CHECK(w.textureSize->currentData().toSize() == QSize(128,128));
        auto asset = doc.compile("Square", false);
        path = root.filePath("Square.sprite3d");
        CHECK(author::exportAsset(asset, path, true).isEmpty());
        CHECK(importAssets({path, path+".uv", path+".rgb565"}, library, errors) == QStringList{asset.key()});
        CHECK(errors.isEmpty() && library[asset.key()].textureHeight() == 128);
        Sprite3D sprite;
        CHECK(sprite.fromPath(path.toUtf8().constData()));
        CHECK(applyMaterial(sprite, asset));
        const uint16_t *data = nullptr;
        uint16_t width = 0, height = 0;
        CHECK(sprite.getTexture(data, width, height) && width == 128 && height == 128);
        Scene scene;
        scene.objects.append(Object{asset.key(), {0,0}});
        CHECK(generateHeader(scene, library, "Square").contains(".rgb565\", 128, 128)"));
        QFile corrupted(path + ".uv");
        CHECK(corrupted.open(QIODevice::ReadWrite) && corrupted.write("x", 1) == 1);
        corrupted.close();
        CHECK(importAssets({path}, library, errors).isEmpty() && !errors.isEmpty());

        w.uvScale->setValue(100);
        for (int i = 0; i < 3; ++i) click("Apply UV transform");
        const auto before = doc.compile("Square", false).uv;
        click("Apply UV transform");
        CHECK(w.status->text().contains("cancelled") && doc.compile("Square", false).uv == before);
        doc.texture = QImage(64,64,QImage::Format_ARGB32);
        doc.texture.fill(Qt::red);
        for (int y = 0; y < 64; ++y) doc.texture.setPixel(32,y,qRgb(0,255,0));
        auto &v = doc.mesh[0].v;
        v[0].uv = {.502f,.2f};
        v[1].uv = {.507f,.2f};
        v[2].uv = {.505f,.8f};
        author::colorsFromTexture(doc.mesh, doc.texture);
        CHECK(doc.mesh[0].color == 0x07e0);
        v[1].uv = v[0].uv;
        CHECK(author::checkUVs(doc.mesh).contains("collapsed"));
    }

    static void billboards(const QDir &root) {
        author::Document doc;
        auto &sheet = doc.sheet;
        sheet.frames.fill(QImage(128, 128, QImage::Format_ARGB32), 8);
        sheet.views = 4;
        sheet.facing = -90;
        sheet.fps = 60;
        for (auto &frame : sheet.frames) frame.fill(Qt::transparent);
        bool rejected = false;
        try { doc.compile("Invisible", true); }
        catch (const QString &error) { rejected = error.contains("transparent"); }
        CHECK(rejected);
        sheet.frames[0].setPixel(1, 1, qRgb(0,0,0)); // black is opaque, blank poses are intentional
        auto board = doc.compile("Beacon", true);
        auto path = root.filePath("Beacon.bin");
        CHECK(author::exportAsset(board, path, false).isEmpty());
        Asset copy;
        QString error;
        CHECK(readBillboard(path, copy, error) && copy.pack() == board.pack());
        CHECK(QFile::copy(path, root.filePath("legacy.bin")));
        QFile sidecar(root.filePath("legacy.bin.colliders"));
        CHECK(sidecar.open(QIODevice::WriteOnly) && sidecar.write("PCB1\0\0\0\0", 8) == 8);
        sidecar.close();
        QStringList warnings;
        CHECK(readBillboard(root.filePath("legacy.bin"), copy, error, &warnings));
        CHECK(copy.viewZeroDegrees == 90 && !warnings.isEmpty());
        pico_studio::SceneBillboard animated("Test", board.frames(), {});
        auto first = animated.frameFor(0, 0);
        animated.advanceTime(1.f/30);
        CHECK(animated.frameFor(0, 0) != first);
        animated.advanceTime(1.f/30);
        CHECK(animated.frameFor(0, 0) == first);

        Library library;
        PlayWorld world;
        world.entry = "Hall";
        for (int i = 0; i < 10; ++i) {
            board.name = QString("Board %1").arg(i);
            const auto key = board.key();
            library.insert(key,board);
            world.rooms[world.entry].objects.append(Object{key, {2., double(i)}});
        }
        CHECK(largeRoomWarning(world, library).contains("180 KiB"));
        for (auto &object : world.rooms[world.entry].objects) object.asset = library.firstKey();
        CHECK(largeRoomWarning(world,library).isEmpty()); // share at most four views
    }

    static void replaceModel(Editor &w) {
        w.select(-2);
        CHECK(!w.editBlender->isEnabled());
        CHECK(w.placeAsset("crate",{3,0,2}));
        CHECK(w.editBlender->isEnabled() && !w.editBlender->icon().isNull());
        const int index = w.selected;
        const auto before = serialize(w.scene,w.library);
        QTimer::singleShot(40,[&] {
            auto *editor = static_cast<author::Workspace *>(w.findChild<QWidget*>("AssetWorkspace"));
            CHECK(editor);
            CHECK(editor->libraryAction->text() == "Save to Library and Return to Scene");
            CHECK(editor->libraryAction->shortcut() == QKeySequence("Ctrl+Shift+S"));
            CHECK(editor->undo->shortcuts() == QKeySequence::keyBindings(QKeySequence::Undo));
            CHECK(editor->redo->shortcuts() == QKeySequence::keyBindings(QKeySequence::Redo));
            auto *tabs = editor->findChild<QTabBar*>();
            CHECK(tabs);
            QToolButton *blender = nullptr;
            for (auto *button : editor->findChildren<QToolButton*>())
                if (button->accessibleName()=="Edit in Blender…") blender = button;
            CHECK(blender && blender->isVisible() && blender->isEnabled() && !blender->icon().isNull());
            tabs->setCurrentIndex(author::AnimationMode);
            for (auto *button : editor->findChildren<QPushButton*>())
                if (button->accessibleName()=="Bake in Studio") button->click();
            CHECK(tabs->currentIndex()==author::BillboardMode);
            CHECK(editor->libraryAction->text() == "Save Billboard and Return to Scene");
            CHECK(!blender->isEnabled());
            for (auto *box : editor->findChildren<QComboBox*>())
                if (box->accessibleName()=="Apply changes") {
                    CHECK(box->isEnabled() && box->currentIndex()==author::LibraryOnly);
                    box->setCurrentIndex(author::One);
                }
            auto *save = editor->findChild<QToolButton*>("play");
            CHECK(save && save->isEnabled());
            QTest::keyClick(editor->canvas, Qt::Key_S, Qt::ControlModifier | Qt::ShiftModifier);
            CHECK(!editor->savedKey.isEmpty());
        });
        w.openAsset("crate",index);
        const auto key = w.scene.objects[index].asset;
        CHECK(!w.library.value(key).billboard.isEmpty());
        CHECK(!w.editBlender->isEnabled());
        w.history.undo();
        CHECK(serialize(w.scene,w.library)==before);
        w.history.redo();
        CHECK(w.scene.objects[index].asset==key);
        w.history.undo();
        w.history.undo();
    }

    static void proceduralAssets(Editor &host, const QDir &root) {
        using namespace author;
        for (const auto &g : generators()) {
            auto recipe = g.defaults();
            const auto asset = generate(recipe).compile(g.name, false);
            CHECK(asset.key() == generate(recipe).compile(g.name, false).key());
            CHECK(asset.mesh != generate(g.defaults(314)).compile(g.name, false).mesh);
            CHECK(asset.uv.size() == asset.faces.size() * 24);
            CHECK(Document::fromAsset(asset).generator == recipe);
            Library imported;
            QStringList errors;
            auto path = root.filePath(g.name + ".sprite3d");
            CHECK(exportAsset(asset, path, true).isEmpty());
            CHECK(importAssets({path}, imported, errors) == QStringList{asset.key()} && errors.isEmpty());
            for (bool maximum : {false, true}) {
                for (const auto &p : g.fields) recipe[p.key] = maximum ? p.maximum : p.minimum;
                recipe["uv"] = false;
                const auto doc = generate(recipe);
                CHECK(doc.compile(g.name, false).uv.isEmpty());
                float bottom = 1e6;
                for (const auto &face : doc.mesh) {
                    CHECK(!face.normal().isNull());
                    for (auto v : face.v) bottom = qMin(bottom, v.p.y());
                }
                CHECK(qAbs(bottom) < .0001f);
            }
            recipe[g.fields.first().key] = 100000;
            CHECK(!generatorFor(recipe));
        }
        QTimer::singleShot(90, [&] {
            auto *w = static_cast<Workspace *>(host.findChild<QWidget *>("AssetWorkspace"));
            CHECK(w && !w->state.doc.generator.isEmpty());
            auto *kind = w->findChild<QComboBox *>("GeneratorKind");
            auto *seed = w->findChild<QDoubleSpinBox *>("GeneratorSeed");
            CHECK(kind && seed && kind->currentText() == "Tree" && seed->value() == 42);
            seed->setValue(17);
            kind->activated(kind->findText("Building"));
            CHECK(w->name->text() == "Building 17");
            w->name->setText("Town hall");
            auto *floors = w->findChild<QDoubleSpinBox *>("floors");
            floors->setValue(4);
            CHECK(w->state.doc.generator["floors"] == 4);
            w->history(false);
            CHECK(floors->value() == 2 && w->name->text() == "Town hall");
            w->history(true);
            CHECK(floors->value() == 4);
            auto *presets = w->findChild<QMenu *>("GeneratorPresets");
            presets->aboutToShow();
            QTimer::singleShot(30, [] {
                auto *box = qobject_cast<QInputDialog *>(QApplication::activeModalWidget());
                CHECK(box);
                box->setTextValue("Arcade");
                box->accept();
            });
            presets->actions().first()->trigger();
            kind->activated(kind->findText("Rock"));
            presets->aboutToShow();
            CHECK(presets->actions().last()->text().contains("Arcade"));
            presets->actions().last()->trigger();
            CHECK(floors->value() == 4 && kind->currentText() == "Building" && seed->value() == 17);
            for (auto *b : w->findChildren<QPushButton *>())
                if (b->text() == "Bake to Mesh") b->click();
            CHECK(w->state.doc.generator.isEmpty());
            w->history(false);
            CHECK(w->state.doc.generator["floors"] == 4 && kind->isVisible());
            w->saveAsset();
        });
        host.openAsset({}, -1, Editor::AssetTool::Generate);
        auto key = host.assets->currentKey();
        CHECK(host.assets->currentName() == "Town hall" && host.assets->categories.get(key) == "Buildings");
        const auto stored = readLibrary().value(key);
        CHECK(Document::fromAsset(stored).generator["seed"] == 17);
        Workspace reopened(&host, host.library, key, -1);
        CHECK(reopened.state.doc.generator["floors"] == 4);
        reopened.change([&] { reopened.state.doc.mesh.last().color = 0; });
        CHECK(reopened.state.doc.generator.isEmpty() && host.library.value(key).key() == stored.key());
    }

    static void libraryMenu(Editor &host) {
        host.refreshAssets("house");
        host.openLibrary();
        auto *list = host.assets;
        auto *viewport = list->viewport();
        auto *crate = list->findItems("crate\n", Qt::MatchStartsWith).first();
        list->scrollToItem(crate);
        QTest::qWait(50);
        auto action = [](const QString &label) {
            auto *menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
            CHECK(menu && menu->objectName() == "AssetMenu");
            for (auto *a : menu->actions()) if (a->text() == label) return a;
            qFatal("Missing library action");
        };
        auto activate = [&](const QString &name) {
            auto *menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
            auto *a = action(name);
            CHECK(a->isEnabled());
            menu->setActiveAction(a);
            QTest::keyClick(menu, Qt::Key_Return);
        };
        auto enterName = [](QString name) {
            QTimer::singleShot(40, [name] {
                auto *dialog = qobject_cast<QInputDialog *>(QApplication::activeModalWidget());
                CHECK(dialog);
                dialog->setTextValue(name);
                dialog->accept();
            });
        };
        QTimer::singleShot(40, [&] {
            CHECK(list->currentKey() == "crate");
            CHECK(!action("Delete from Library…")->isEnabled() && !action("Rename in Library…")->isEnabled());
            CHECK(action("Generate Asset…")->isEnabled());
            CHECK(action("Edit in Blender…")->isEnabled() && action("Add to scene")->isEnabled());
            enterName("Menu crate");
            activate("Duplicate…");
        });
        const auto pos = list->visualItemRect(crate).center();
        QContextMenuEvent rightClick(QContextMenuEvent::Mouse, pos, viewport->mapToGlobal(pos));
        QApplication::sendEvent(viewport, &rightClick);
        CHECK(list->currentName() == "Menu crate");
        const auto key = list->currentKey();
        CHECK(readLibrary().contains(key) && list->categories.get(key) == "Props");
        CHECK(bundledAsset(exitBeaconAsset().key()));
        enterName("Library crate");
        QTest::keyClick(list, Qt::Key_F2);
        CHECK(list->currentName() == "Library crate" && list->currentKey() == key);
        QTimer::singleShot(40, [&] { activate("Add to Favorites"); });
        QTest::keyClick(list, Qt::Key_F10, Qt::ShiftModifier);
        CHECK(list->favorite());
        CHECK(host.placeAsset(key, {1, 0, 1}));
        const auto snapshot = serialize(host.scene, host.library);
        auto confirm = [](bool erase) {
            QTimer::singleShot(40, [erase] {
                auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
                CHECK(box && box->text().contains("Library crate"));
                CHECK(box->defaultButton() == box->button(QMessageBox::Cancel));
                if (!erase) QTest::keyClick(box, Qt::Key_Return);
                else for (auto *button : box->buttons())
                    if (box->buttonRole(button) == QMessageBox::DestructiveRole) { button->click(); return; }
            });
        };
        confirm(false);
        QTest::keyClick(list, Qt::Key_Delete);
        CHECK(readLibrary().contains(key) && list->favorite() && list->currentKey() == key);
        QTimer::singleShot(40, [&] {
            CHECK(action("Select in Scene (1)")->isEnabled());
            confirm(true);
            activate("Delete from Library…");
        });
        QTest::keyClick(list, Qt::Key_Menu);
        CHECK(!readLibrary().contains(key) && list->removed.contains(key) && list->currentKey() != key);
        CHECK(list->categories.get(key).isEmpty() && serialize(host.scene, host.library) == snapshot);
        host.history.undo();
        host.history.redo();
        CHECK(serialize(host.scene, host.library) == snapshot);
        host.history.undo();
        auto fresh = readLibrary();
        Scene scene;
        QString error;
        CHECK(deserialize(snapshot, fresh, scene, error) && serialize(scene, fresh) == snapshot);
        AssetCatalog reopened;
        reopened.refresh(fresh);
        CHECK(reopened.assets->removed.contains(key));
        CHECK(storeAsset(host.library.value(key), fresh, error));
        reopened.refresh(fresh, key);
        CHECK(reopened.assets->currentKey() == key && !reopened.assets->favorite());
        host.refreshAssets("crate");
        host.libraryPanel->hide();
    }

    static void assetCommands(Editor &host) {
        CHECK(host.viewChoice->itemText(3) == "Quad View");
        auto doc = author::Document::fromAsset(host.library.value("crate"));
        doc.clip.poses.append(doc.clip.poses.first());
        const auto animated = doc.compile("Moving crate", false);
        CHECK(animated.animatedMesh);
        host.library.insert(animated.key(), animated);
        host.refreshAssets(animated.key());
        host.resize(900, 650);
        host.openLibrary();
        auto *scroll = host.libraryPanel->findChild<QScrollArea *>();
        auto *search = host.assetBrowser->findChild<QLineEdit *>();
        for (auto query : {"Moving crate", "no match xyz", ""}) {
            search->setText(query);
            QTest::qWait(30);
            CHECK(scroll && !scroll->horizontalScrollBar()->isVisible() && !scroll->verticalScrollBar()->isVisible());
            CHECK(host.addToScene->isVisible() && !host.addToScene->visibleRegion().isEmpty());
        }
        CHECK(!scroll->isAncestorOf(host.addToScene));
        host.refreshAssets(animated.key());
        auto *edit = host.libraryPanel->findChild<QPushButton *>("LibraryBlender");
        CHECK(edit && !edit->isEnabled() && !edit->icon().isNull());
        CHECK(host.placeAsset(animated.key(), {1,0,1}));
        CHECK(!host.editBlender->isEnabled() && host.editBlender->toolTip() == edit->toolTip());
        author::Workspace draft(&host, host.library, animated.key(), host.selected);
        CHECK(!draft.blenderAction->isEnabled() && draft.blenderAction->toolTip() == edit->toolTip());
        draft.tabs->setCurrentIndex(author::AnimationMode);
        QPushButton *local = nullptr, *external = nullptr;
        for (auto *button : draft.findChildren<QPushButton *>()) {
            if (button->text() == "Bake in Studio") local = button;
            if (button->text() == "Bake in Blender…") external = button;
        }
        CHECK(local && external && local->parentWidget() == external->parentWidget() && external->isEnabled());
        host.history.undo();
        host.library.remove(animated.key());
        host.refreshAssets("crate");
        CHECK(edit->isEnabled());
        host.libraryPanel->hide();
        host.resize(1280,720);
    }

    static void cancelBlenderEdit(Editor &host) {
        QSettings settings("PicoGameEngine", "SceneStudio");
        settings.setValue(Blender::setting, QCoreApplication::applicationFilePath());
        host.resize(900, 650);
        QTimer::singleShot(50, [&] {
            auto *w = static_cast<author::Workspace *>(host.findChild<QWidget *>("AssetWorkspace"));
            CHECK(w);
            const auto draft = w->state.doc.compile("Draft", false).pack();
            for (int i = 0; i < 3; ++i) {
                QTimer::singleShot(0, w, [&] {
                    auto *dock = w->findChild<QDockWidget *>("BlenderExchange");
                    CHECK(!QApplication::activeModalWidget());
                    CHECK(dock && dock->isVisible() && !dock->isFloating());
                    CHECK(w->dockWidgetArea(dock) == Qt::BottomDockWidgetArea);
                    CHECK(w->cancelBlender && w->cancelBlender->isEnabled() && w->cancelBlender->isVisible());
                    CHECK(!w->save->isEnabled() && !w->canvas->isEnabled());
                    QTest::keyClick(w->cancelBlender, Qt::Key_S, Qt::ControlModifier | Qt::ShiftModifier);
                    if (i == 0) w->cancelBlender->click();
                    else if (i == 1) QTest::keyClick(w->cancelBlender, Qt::Key_Escape);
                    else host.close();
                });
                w->editInBlender();
                CHECK(!w->cancelBlender && !w->findChild<QDockWidget *>("BlenderExchange"));
                CHECK(w->save->isEnabled() && w->canvas->isEnabled() && w->loop.isRunning());
                CHECK(w->state.doc.compile("Draft", false).pack() == draft && w->past.isEmpty());
            }
            w->leave();
        });
        host.openAsset("crate");
        host.resize(1280, 720);
        settings.remove(Blender::setting);
    }

    static void gameFlow(Editor &host, const QDir &root) {
        host.newProject(false, Starter::Exploration, root.filePath("Flow"));
        auto *panel=host.nodeEditor->flowEditor;
        host.nodePanel->open();
        host.nodeEditor->showFlow();
        QTest::qWait(35);
        auto click=[panel](const QString &text) {
            for (auto *b:panel->findChildren<QPushButton*>()) if (b->isVisible() && b->text()==text) {
                b->click();
                return;
            }
            qFatal("Missing Game Flow control %s",qPrintable(text));
        };
        CHECK(!panel->pending());
        click("Title Menu Setup");
        CHECK(panel->pending() && host.isWindowModified());
        auto *canvas=panel->findChild<QWidget*>("GameFlowCanvas");
        CHECK(canvas);
        QTimer::singleShot(30,[&]{
            auto *pie=host.findChild<QWidget*>("CanvasPie");
            CHECK(pie);
            auto *first=pie->findChildren<QPushButton*>().first();
            CHECK(first->text()=="Edit Menu");
            QTimer::singleShot(35,[]{
                auto *dialog=QApplication::activeModalWidget();
                CHECK(dialog && dialog->windowTitle()=="Main Menu Editor");
                QTest::keyClick(dialog,Qt::Key_Escape);
            });
            first->click();
        });
        QContextMenuEvent menu(QContextMenuEvent::Keyboard,QPoint(),canvas->mapToGlobal(QPoint()));
        QApplication::sendEvent(canvas,&menu);
        click("Undo"); CHECK(!panel->pending());
        click("Redo");
        // Opening a level should preserve even an unfinished project graph.
        panel->openLevel("scenes/second.picoscene");
        CHECK(host.file.endsWith("second.picoscene") && panel->pending());
        host.nodePanel->open();
        host.nodeEditor->showFlow();
        QTest::qWait(35);
        click("Save Flow");
        CHECK(!panel->pending());
        host.openDocument(host.project);
        Library library=host.library;
        PlayWorld world;
        CHECK(flow::load(host.project,host.file,host.scene,library,world).isEmpty());
        CHECK(world.flow.size()==7 && world.rooms.size()==2);
        QString error;
        auto bytes=buildPicoCalcApp(world,library,error);
        CHECK(error.isEmpty() && bytes.contains("FLOW, LEVELS, TILES"));
        auto package=root.filePath("Flow.zip");
        CHECK(GamePackage::write(package,"Game_Flow",bytes,false,false,{},true).isEmpty());
        auto contents=unzip(package);
        CHECK(contents.value("picoware/apps/games/Game_Flow.py")==bytes);
        CHECK(contents.value("README.txt").contains("menu item"));
        // Prompt changes in the player must leave room offsets byte-accurate.
        auto marker=QByteArray("ENTRY, HUD, ROOMS, HAS_CHIME = json.loads(a2b_base64(b'");
        auto pos=bytes.indexOf(marker)+marker.size();
        auto settings=QJsonDocument::fromJson(QByteArray::fromBase64(bytes.mid(pos,bytes.indexOf('\'',pos)-pos))).array();
        for (auto key:world.rooms.keys())
            CHECK(bytes.mid(settings.at(2).toObject()[key].toInt(),8)=="#@start ");
        auto graph=world.flow;
        auto logoId=flow::destination(graph["start"].toObject(),0);
        auto logo=graph[logoId].toObject();
        const auto untouched=logo;
        QTimer::singleShot(40,[]{
            auto *dialog=QApplication::activeModalWidget();
            CHECK(dialog && dialog->windowTitle()=="Logo Editor");
            auto *art=dialog->findChild<QWidget*>("ScreenArtwork");
            CHECK(art);
            QTest::mouseClick(art,Qt::LeftButton);
            QTest::keyClick(dialog,Qt::Key_Escape);
        });
        CHECK(!flow::editScreen(&host,logo) && logo==untouched);
        auto menuId=flow::destination(logo,0);
        CHECK(graph[menuId].toObject()["kind"]=="menu");
        logo["to"]=QJsonArray{logoId};
        graph[logoId]=logo;
        CHECK(flow::validate(graph).contains("loop"));
        logo["to"]=QJsonArray{"missing"};
        graph[logoId]=logo;
        CHECK(!flow::validate(graph).isEmpty());
        QTimer::singleShot(60,[]{
            auto *dialog=QApplication::activeModalWidget();
            CHECK(dialog && dialog->objectName()=="GameFlowPlayer");
            QTest::keyClick(dialog,Qt::Key_Return); // Skip the logo.
            QTest::keyClick(dialog,Qt::Key_Up);     // Wrap to Quit.
            QTest::keyClick(dialog,Qt::Key_Return);
            CHECK(!dialog->isVisible());
        });
        host.playGame();
        host.nodePanel->toggleAction()->setChecked(false);

        auto tiles=starterWorld(Starter::Tiles);
        tiles.flow=flow::defaults(tiles);
        auto start=tiles.flow["start"].toObject();
        start["to"]=QJsonArray{"n2"};
        tiles.flow["start"]=start;
        logo["to"]=QJsonArray{"n1"};
        logo["art"]=flow::encodePicture(QImage(":/packaging/studio.png"));
        tiles.flow["n2"]=logo;
        CHECK(flow::validate(tiles.flow).isEmpty());
        CHECK(flow::picture(logo).size()==QSize(320,320));
        const auto game=buildPicoCalcApp(tiles,library,error);
        CHECK(error.isEmpty() && game.count("#@img ")==80 && game.count("#@flow ")==4);
        QSet<QString> items;
        QString message,ending;
        RuleContext ctx{items,message,ending};
        QJsonArray rows{QJsonArray{"step","always","","fail","Try again"}};
        CHECK(validateRules(rows,GameKind::Tiles).isEmpty());
        ctx.run(rows,"step");
        CHECK(ctx.failed && ending=="Try again");
    }

    static void textureExport() {
        author::Document doc;
        author::primitive(doc.mesh, "Box", 1, {}, 0xffff);
        doc.texture = QImage(64, 64, QImage::Format_ARGB32);
        doc.texture.fill(Qt::red);
        for (int y = 0; y < 64; ++y)
            for (int x = 32; x < 64; ++x) doc.texture.setPixel(x, y, qRgb(0,255,0));
        for (int i = 0; i < doc.mesh.size(); ++i) {
            const float u = (i % 2) * .5f;
            doc.mesh[i].v[0].uv = {u, 0};
            doc.mesh[i].v[1].uv = {u + .45f, 0};
            doc.mesh[i].v[2].uv = {u, 1};
        }
        doc.mesh[2].color = 0x07ff;
        const auto asset = doc.compile("Painted Box", false);
        Library library{{asset.key(), asset}};
        Scene room;
        room.objects.append(Object{asset.key(), {0,0}});
        room.objects.append(Object{asset.key(), {0,3}});
        PlayWorld world;
        world.entry = "A";
        world.rooms = {{"A", room}, {"B", room}};
        const auto before = serialize(room, library);
        QString error;
        QStringList baked;
        const auto app = buildPicoCalcApp(world, library, error, &baked);
        CHECK(error.isEmpty() && app.count("#@mesh ") == 4 && baked == QStringList{asset.name});
        CHECK(serialize(room, library) == before && library[asset.key()].faces[0].color == 0xffff);

        // A manual bake must produce identical colliders, render batches and shadows.
        auto manual = author::Document::fromAsset(asset);
        author::colorsFromTexture(manual.mesh, manual.texture);
        CHECK(manual.mesh[0].color == 0xf800 && manual.mesh[1].color == 0x07e0 && manual.mesh[2].color == 0);
        manual.texture = {};
        const auto flat = manual.compile(asset.name, false);
        for (auto &level : world.rooms)
            for (auto &obj : level.objects) obj.asset = flat.key();
        CHECK(buildPicoCalcApp(world, Library{{flat.key(), flat}}, error, &baked) == app && baked.isEmpty());

        world.rooms = {{"A", room}};
        world.rooms["A"].objects.fill(room.objects.first(), 400);
        CHECK(!largeRoomWarning(world, library).isEmpty());
        world.rooms["A"] = room;
        library[asset.key()].uv.clear();
        CHECK(buildPicoCalcApp(world, library, error, &baked).isEmpty() && baked.isEmpty());
        CHECK(error.contains("A: Object 1 (Painted Box)") && error.contains("UV map"));
        library[asset.key()] = asset;
        library[asset.key()].name = "road-flat-straight";
        CHECK(buildPicoCalcApp(world, library, error).isEmpty() && error.contains("PicoGTA roads"));
    }

    static void terrainWorkflow() {
        Terrain t;
        for (int i=0; i<Terrain::presets().size(); ++i) {
            t.preset=i;
            t.generate();
            auto prior=t.heights;
            t.generate();
            CHECK(prior==t.heights && t.chunks.size()==4);
        }
        t.cells=32;
        t.generate();
        CHECK(t.heights.size()*2==2178 && t.chunks.size()==16);
        CHECK(t.sculpt({0,0},Terrain::Raise,5,2,0,0));
        CHECK(t.sculpt({0,0},Terrain::Paint,5,0,0,3));
        CHECK(t.height({0,0})==2 && t.height({-32,0})==0);
        auto hit=t.intersect({0,20,0},{0,-1,0},.1f);
        CHECK(hit && qAbs(hit->y()-2)<.0001);
        for (const auto &chunk : t.chunks) {
            CHECK(chunk.size()==128);
            for (const auto &f : chunk) {
                QVector3D p;
                for (int k : {0,3,6}) p+=QVector3D(f.v[k],f.v[k+1],f.v[k+2])/3;
                CHECK(qAbs(p.y()-t.height({p.x(),p.z()}))<.0001);
            }
        }
        Scene sample, restored;
        Object surface{"terrain"};
        surface.terrain=std::make_shared<Terrain>(t);
        sample.objects.append(surface);
        Library library;
        QString error;
        auto bytes=serialize(sample);
        CHECK(deserialize(bytes,library,restored,error) && serialize(restored)==bytes);
        auto app=buildPicoCalcApp(restored,library,error);
        CHECK(app.count("#@terrain ")==1 && app.count("#@land ")==16 && !app.contains("#@mesh "));
        auto header=generateHeader(sample,library,"Island");
        CHECK(header.contains("terrainHeight(") && header.count("level->markRoad(")==16);
        auto invalid=QJsonDocument::fromJson(bytes).object();
        auto item=invalid["objects"].toArray().first().toObject();
        auto land=item["terrain"].toObject();
        land["heights"]=QJsonArray{2,3};
        item["terrain"]=land;
        invalid["objects"]=QJsonArray{item};
        CHECK(!deserialize(QJsonDocument(invalid).toJson(),library,restored,error));
        CHECK(serialize(restored)==bytes);

        auto legacy=QJsonDocument::fromJson(bytes).object();
        legacy["version"]=9;
        legacy["terrain"]=t.json();
        legacy["objects"]=QJsonArray{};
        CHECK(deserialize(QJsonDocument(legacy).toJson(),library,restored,error));
        CHECK(serialize(restored,library)==bytes);

        Editor host;
        host.resize(1200,760);
        host.show();
        host.scene=Scene{};
        host.resetScene();
        auto *panel=host.terrainPanel;
        panel->show();
        panel->add(t);
        CHECK(host.placeAsset("crate",{0,0,0}));
        CHECK(host.scene.objects.last().height==2);
        host.moveSelection(1,{4,0},2,false);
        CHECK(host.scene.objects.last().height==t.height({4,0}));
        host.refreshAssets("tree");
        panel->scatter(false,9,6,0,16,45);
        CHECK(host.scene.objects.size()==8);
        auto saved=serialize(host.scene,host.library);
        host.undo->trigger();
        CHECK(host.scene.objects.size()==2);
        panel->scatter(false,9,6,0,16,45);
        CHECK(serialize(host.scene,host.library)==saved);
        panel->bake(0,0,"Terrain section");
        CHECK(host.library.value(host.assets->currentKey()).faces.size()==128);
        host.select(0);
        panel->saveAsset("Painted hill");
        const auto key=host.assets->currentKey();
        CHECK(readLibrary().value(key).terrain && host.assets->categories.get(key)=="Terrain");
        CHECK(!host.editBlender->isEnabled() && !host.rotationX->isEnabled() && host.angle->isEnabled());
        host.scene=Scene{};
        host.resetScene();
        CHECK(host.placeAsset(key,{-32,0,0}));
        CHECK(host.duplicateSelection(false)==1);
        host.moveSelection(1,{32,0},0,false);
        CHECK(host.scene.ground({-32,0})==2 && host.scene.ground({32,0})==2);
        CHECK(host.scene.ground({0,0})==0);
        CHECK(playerStartError(host.scene,host.library).isEmpty());
        auto copies=buildPicoCalcApp(host.scene,host.library,error);
        CHECK(copies.count("#@terrain ")==2 && copies.count("#@grid ")==1 && copies.count("#@land ")==16);
        auto changed=t;
        CHECK(changed.sculpt({4,0},Terrain::Raise,2,3,0,0));
        panel->replace(changed,true,false);
        CHECK(host.scene.objects[0].terrain->heights==t.heights);
        CHECK(host.library.value(key).terrain->heights==t.heights);
        CHECK(host.scene.objects[1].terrain->heights==changed.heights);
        host.undo->trigger();
        CHECK(host.scene.objects[1].terrain->heights==t.heights);
        host.redo->trigger();
        host.angle->setValue(90);
        host.scale[0]->setValue(2);
        host.scale[1]->setValue(1.5);
        host.y->setValue(1);
        CHECK(qAbs(host.scene.ground({32,8})-(1+changed.height({4,0})*1.5))<.001);
        auto point=host.scene.intersectGround({32,24,8},{0,-1,0},.01);
        CHECK(point && qAbs(point->y()-host.scene.ground({32,8}))<.001);
        auto placed=serialize(host.scene,host.library);
        Library clean;
        CHECK(deserialize(placed,clean,restored,error));
        CHECK(clean.value(key).terrain && serialize(restored,clean)==placed);
        CHECK(restored.objects[1].terrain->paint==t.paint && restored.ground({32,8})==host.scene.ground({32,8}));
        CHECK(buildPicoCalcApp(restored,clean,error).count("#@grid ")==2);
        CHECK(generateHeader(restored,clean,"Ranges").count("level->markRoad(")==32);
    }

    static void run(const QDir &root) {
        textureExport();
        terrainWorkflow();
        Editor w;
        w.resize(1280,720);
        w.show();
        QTest::qWait(60);
        logging(w);
        textures(w, root);
        billboards(root);
        libraryMenu(w);
        assetCommands(w);
        replaceModel(w);
        cancelBlenderEdit(w);
        proceduralAssets(w, root);
        CHECK(Blender::executable(QCoreApplication::applicationFilePath()) == QCoreApplication::applicationFilePath());
        CHECK(Blender::executable(root.filePath("missing blender")).isEmpty());
        CHECK(QFile::exists(":/scene/bridge.zip") && QFile::exists(":/scene/blender_session.py"));
        {
            AssetCatalog catalog;
            auto sample = w.library.value("crate");
            sample.name = "Category test";
            const QString key = "test-" + root.dirName();
            Library items{{"house", w.library.value("house")}, {key, sample}};
            catalog.refresh(items, key);
            auto *groups = catalog.findChild<QComboBox*>("assetCategory");
            auto *assign = catalog.findChild<QPushButton*>("setCategory");
            groups->setCurrentText("Uncategorized");
            CHECK(catalog.assets->currentKey() == key);
            auto set = [&](const QString &text) {
                QTimer::singleShot(30, [text] {
                    auto *input = qobject_cast<QInputDialog*>(QApplication::activeModalWidget());
                    CHECK(input && input->isComboBoxEditable());
                    input->setTextValue(text);
                    input->accept();
                });
                assign->click();
            };
            set("Garden props");
            CHECK(groups->currentText() == "Garden props");
            AssetCatalog reopened;
            reopened.refresh(items);
            auto *search = reopened.findChild<QLineEdit*>();
            search->setText("garden test");
            CHECK(reopened.assets->currentKey() == key);
            reopened.findChild<QComboBox*>("assetCategory")->setCurrentText("Buildings");
            CHECK(!reopened.assets->currentItem());
            search->clear();
            CHECK(reopened.assets->currentKey() == "house");
            set("Uncategorized");
            reopened.syncPreferences();
            CHECK(reopened.assets->categories.get(key).isEmpty());
            CHECK(groups->findText("Garden props") == -1);
        }
        for (const auto &suffix : {QString("picoscene"),QString("hpp"),QString("sprite3d"),QString("png")}) {
            QFile original(root.filePath("existing."+suffix));
            CHECK(original.open(QIODevice::NewOnly|QIODevice::WriteOnly));
            original.write("keep");
            original.close();
            for (auto path : {root.filePath("existing"),original.fileName()}) {
                int prompts = 0;
                choose(path,&prompts);
                if (suffix=="picoscene") CHECK(!w.save(true));
                else if (suffix=="hpp") w.exportHeader();
                else CHECK(chooseSavePath(&w,"Test",{}, "File (*."+suffix+")").isEmpty());
                CHECK(prompts==1);
                CHECK(original.open(QIODevice::ReadOnly) && original.readAll()=="keep");
                original.close();
            }
        }
        choose(root.filePath("math.py"));
        w.buildApp();
        CHECK(w.buildLog.contains("picoware/apps/games/Game_math.py"));
        CHECK(QFileInfo::exists(root.filePath("Game_math.py")) && !QFileInfo::exists(root.filePath("math.py")));
        w.buildWindow->hide();
        int prompts=0;
        choose(root.filePath("math"),&prompts);
        CHECK(chooseSavePath(&w,"Test",{},"SD (*.py)",true).isEmpty() && prompts==1);
        CHECK(GamePackage::appName("Moon Run")=="Game_Moon_Run_3120cbde00");
        auto large = starterWorld(Starter::Room);
        auto &objects = large.rooms[large.entry].objects;
        const auto example = objects.first();
        while (objects.size()<1024) objects.append(example);
        CHECK(!largeRoomWarning(large,w.library).isEmpty());
        gameFlow(w,root);
        for (auto starter : {Starter::Room,Starter::KeyDoor,Starter::Tiles,Starter::Exploration,Starter::Maze,
                             Starter::Escape,Starter::Dungeon,Starter::Quest,Starter::Mystery,Starter::Arena}) {
            const auto folder = root.filePath("Sample "+QString::number(int(starter)));
            w.newProject(false,starter,folder);
            CHECK(w.project.startsWith(folder+"/"));
            const auto manifest=w.project;
            const auto expected=serialize(w.scene,w.library);
            CHECK(w.save(false));
            w.openDocument(manifest);
            CHECK(serialize(w.scene,w.library)==expected);
            w.togglePlayAction->trigger();
            QTest::qWait(40);
            CHECK(w.stop->isEnabled() && (w.tileWorkspace || w.playView()->isPlaying()));
            w.stop->click();
            w.buildApp(Editor::BuildTarget::Check);
            CHECK(w.buildLog.contains("Build check passed"));
            w.buildWindow->hide();
            auto library=readLibrary();
            PlayWorld world;
            Scene entry;
            QString path,error;
            CHECK(projectOpeningScene(manifest,path).isEmpty());
            CHECK(readSceneFile(path,library,entry).isEmpty());
            CHECK(loadPlayWorld(manifest,path,entry,path,entry,library,world).isEmpty());
            auto bytes=buildPicoCalcApp(world,library,error);
            CHECK(error.isEmpty() && bytes.contains("def start("));
            CHECK(GamePackage::write(folder+".zip","Game_Test",bytes,bool(entry.tiles),bool(entry.arena),
                                     {{"author","Sample Author"}}).isEmpty());
            const auto game = unzip(folder+".zip");
            CHECK(game.value("README.txt").contains("Sample Author"));
            CHECK(game.value("README.txt").contains("Applications > Games"));
            CHECK(!game.contains("picoware/apps/Game_Test.py"));
            CHECK(game.value("picoware/apps/games/Game_Test.py")==bytes);
            const auto scenes = projectScenes(manifest);
            CHECK(scenes.size()==world.rooms.size());
            CHECK(GamePackage::archiveProject(folder+"-source.zip",manifest,scenes).isEmpty());
            const auto source = unzip(folder+"-source.zip");
            CHECK(source.size()==scenes.size()+1 && source.value(world.entry)==expected);
            if (starter==Starter::Exploration) {
                {
                    SceneRecovery active;
                    CHECK(active.snapshot(path,manifest,expected));
                    CHECK(SceneRecovery::available().isEmpty());
                }
                CHECK(SceneRecovery::available().size()==1);
                QTimer::singleShot(80,[]{
                    auto *dialog=QApplication::activeModalWidget();
                    for (auto *b : dialog->findChildren<QPushButton*>())
                        if (b->text()=="Recover scene") { b->click(); return; }
                    qFatal("Missing recovery action");
                });
                w.welcome(true);
                CHECK(w.isWindowModified() && w.recovered && serialize(w.scene,w.library)==expected);
                choose(root.filePath("recovered"));
                CHECK(w.save(false) && w.file.endsWith("recovered.picoscene"));
                CHECK(SceneRecovery::available().isEmpty());
            }
        }
        auto *reader = createHelpReader(&w);
        reader->show();
        auto *search = reader->findChild<QLineEdit*>();
        auto *topics = reader->findChild<QListWidget*>();
        CHECK(topics->count()>=28);
        for (auto term : {"Game Flow","Title Menu Setup","Fail level","Back Up and Install","Applications → Games","Logo Editor","Edit Logo","Game Flow canvas","Project Browser","Recover scene","Check PicoCalc Compatibility","Archive Project",
                          "Set category", "Blender executable", "Send to Studio", "Cancel a Blender edit", "Bake in Blender",
                          "Save to Library and Return to Scene", "compact library", "Quad View", "Review bake",
                          "Delete from Library", "Rename in Library", "Select in Scene",
                          "Generate Asset", "Procedural Generator", "Bake to Mesh", "Window bays",
                          "Terrain Editor", "Save Terrain to Library", "Regenerate Active Terrain", "Bake Chunk to Library", "Crater stamp", "Scatter Assets",
                          "Check UVs", "Bake Texture Atlas", "Textures baked to face colors", "View Log", "Open Log Folder", "Close after send"}) {
            search->setText(term);
            search->returnPressed();
            CHECK(topics->currentItem() && !topics->currentItem()->isHidden());
        }
    }
};

int main(int argc,char **argv) {
    // The cancel test launches this binary as a disposable Blender stand-in.
    if (argc > 1 && QByteArray(argv[1]) == "--factory-startup") return 0;
    QTemporaryDir tmp;
    CHECK(tmp.isValid());
    qputenv("XDG_CONFIG_HOME",tmp.path().toUtf8());
    qputenv("XDG_DATA_HOME",tmp.path().toUtf8());
    QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
    QApplication app(argc,argv);
    app.setApplicationName("SceneStudioTest-"+QFileInfo(tmp.path()).fileName());
    QSettings::setPath(QSettings::NativeFormat,QSettings::UserScope,tmp.path());
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,tmp.path());
    StudioLog::start(tmp.path());
    StudioTest::run(QDir(tmp.path()));
}
