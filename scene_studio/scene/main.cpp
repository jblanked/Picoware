#include <QScopedValueRollback>
#include "game_flow.hpp"
#include "studio_tools.hpp"
#include "terrain_panel.hpp"
#include <QRandomGenerator>
#include <QtMath>
#include "studio_log.hpp"
#include <QStandardPaths>
#include "save_path.hpp"
#include "gameplay.hpp"
#include "node_editor.hpp"
#include "gpu_raster.hpp"
#include "viewport.hpp"
#include "arrange.hpp"
#include "canvas_panel.hpp"
#include "appearance.hpp"
#include "command_strip.hpp"
#include "pie_menu.hpp"
#include <QWidgetAction>
#include "help_reader.hpp"
#include "project.hpp"
#include "new_game.hpp"
#include "game_package.hpp"
#include "device_install.hpp"
#include <QPlainTextEdit>
#include <QDesktopServices>
#include <QUrl>
#include "tile_workspace.hpp"
#include "asset_workspace.hpp"
#include "blender.hpp"
#include "asset_catalog.hpp"
#include "asset_icons.hpp"
#include "event_dialog.hpp"
#include <QJsonDocument>
#include <QUuid>
#include <QApplication>
#include <QButtonGroup>
#include <QCloseEvent>
#include <QDockWidget>
#include <QLineEdit>
#include <QDoubleSpinBox>
#include <QDialog>
#include <QComboBox>
#include <QSpinBox>
#include <QDir>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QGridLayout>
#include <QLabel>
#include <QListWidget>
#include <QMainWindow>
#include <QMenuBar>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>
#include <QSaveFile>
#include <QSignalBlocker>
#include <QShortcut>
#include <QKeyEvent>
#include <QSettings>
#include <QActionGroup>
#include <QStatusBar>
#include <QStyle>
#include <QStylePainter>
#include <QToolBar>
#include <QTabBar>
#include <QStackedWidget>
#include <QToolButton>
#include <QVBoxLayout>
#include <QUndoStack>
#include <QMimeData>
#include <cmath>

// The caller applies the first edit. Undo and subsequent redo swap the saved state.
class SceneEdit : public QUndoCommand {
  public:
    SceneEdit(const QString &label, std::function<void()> swap)
        : QUndoCommand(label), swapState(std::move(swap)) {}
    void undo() override { swapState(); }
    void redo() override {
        if (!first) swapState();
        first = false;
    }
  private:
    std::function<void()> swapState;
    bool first = true;
};

class Editor : public QMainWindow {
    friend struct StudioTest;
  public:
    Editor();
    void openScene(const QString &path, const QString &manifest = {}, bool changeOpening = false);
    void openDocument(const QString &path);
    void importFiles(const QStringList &paths);
    void welcome(bool startup = false);

  protected:
    void closeEvent(QCloseEvent *event) override {
        if (canReplace()) {
            recovery.clear();
            releasePlayWindow();
            if (editLayout) changeMode(Preview::Editing);
            QSettings settings("PicoGameEngine", "SceneStudio");
            for (auto *panel : panels)
                settings.setValue("panels/" + panel->objectName(), panel->state());
            settings.setValue("canvas/docks", tileWorkspace ? meshLayout : saveState(1));
            settings.setValue("canvas/quad", quad->isChecked());
            settings.setValue("canvas/restoreMap", restoreMapAfterQuad);
            event->accept();
        } else
            event->ignore();
    }

  private:
    Library library = readLibrary();
    Scene scene = starterScene();
    QString file, project;
    void newProject(bool useCurrent, Starter starter = Starter::Room, QString folder = {});
    TileWorkspace *tileWorkspace = nullptr;
    QByteArray meshLayout;
    QList<QAction *> meshCommands;
    QList<QAction *> hiddenCommands;
    void setUpWorkspace();
    bool canAddRivals(int count);
    void editEvent();
    void openNodes();
    void playGame();
    enum class AssetTool { Edit, Blender, Generate };
    void openAsset(QString key = {}, int instance = -1, AssetTool tool = AssetTool::Edit);
    int objectTextEdit=-1;
    QVector<int> itemConsumers;
    QString originalItem;
    void changeObjectEvent(int index,const ObjectEvent &next,bool continuing,bool rename);
    void editHud();
    bool updateManifest(const QString &manifest, const QString &key, QJsonValue value);
    QPushButton *eventButton, *toolbarEvent;
    enum class BuildTarget { AppFile, Package, Device, Check };
    SceneRecovery recovery;
    bool recovered = false;
    QAction *startGame, *openFile, *firstSteps;
    QList<QAction *> projectActions;
    void archiveProject();
    void buildApp(BuildTarget target = BuildTarget::AppFile);
    void showBuildOutput();
    QString buildLog, lastOutput;
    QDialog *buildWindow = nullptr;
    QPlainTextEdit *buildText = nullptr;
    QPushButton *outputFolder = nullptr;
    QAction *openingSceneAction;
    void chooseOpeningScene();
    void setDocument(Scene incoming, const QString &path, const QString &manifest);
    int selected = -1; // Active object, player start (-1), or empty selection (-2).
    QSet<int> selection;
    QUndoStack history;
    SelectionView *gestureView = nullptr;
    bool gestureRecorded = false;
    void beforeEdit(const QString &label, bool gesture = false);
    bool placeAsset(const QString &key, QVector3D point);
    int duplicateSelection(bool dragging);
    QAction *duplicateAction, *deleteAction, *undo, *redo, *toggleSelection;
    double snapStep = 0;
    double snapped(double value) const {
        return snapStep ? std::round(value / snapStep) * snapStep : value;
    }
    QLabel *objectHeading, *positionScope, *activeTransform;
    QAction *quad;
    QDockWidget *previewDock, *mapDock;
    TerrainPanel *terrainPanel = nullptr;
    bool reopenTerrain = false;
    void setupTerrain();
    void resnap(const Scene &previous, const QSet<int> &skip={});
    void showTerrain();
    CanvasPanel *libraryPanel, *inspectorPanel, *nodePanel, *helpPanel = nullptr;
    NodeEditor *nodeEditor = nullptr;
    bool openingFlowLevel=false;
    bool applyNodes(bool includeFlow=true);
    void commitGameplay(const QJsonArray &rules, const QJsonArray &layout,
                        const std::optional<ArenaRules> &arena);
    QList<CanvasPanel *> panels;
    void arrangePanels();
    bool eventFilter(QObject *watched, QEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    QWidget *sceneTools, *designTools, *tileCommands, *sceneGameplay;
    QTabBar *taskTabs;
    int designTab, viewTab;
    QComboBox *viewChoice;
    QToolButton *play, *context3D, *contextMap, *editBlender;
    QPushButton *stop;
    struct EditLayout {
        bool mapVisible, previewVisible, quadEnabled, restoreMap;
    };
    std::optional<EditLayout> editLayout;
    QPushButton *addToScene;
    std::optional<QVector3D> libraryTarget;
    void setLibraryTarget(std::optional<QVector3D> point = QVector3D()) {
        libraryTarget = point;
        addToScene->setEnabled(point.has_value() && assets->currentItem());
        addToScene->setText(!point ? "Drag into view" : point->isNull() ? "Add to scene" : "Add at cursor");
        const QString hint = !point ? "Choose a point on the ground or drag an asset into a view."
            : QString("Add at X %1, Y %2, Z %3").arg(snapped(point->x()), 0, 'f', 2)
                .arg(scene.ground({snapped(point->x()),snapped(point->z())}),0,'f',2).arg(snapped(point->z()), 0, 'f', 2);
        addToScene->setToolTip(hint);
        assets->setToolTip(hint + " Double-click to add or drag to choose another location.");
    }
    void openLibrary(std::optional<QVector3D> point = QVector3D()) {
        setLibraryTarget(point);
        libraryPanel->open();
        assetBrowser->focusSearch();
    }
    void syncViewChoice();
    void changeView(int index);
    QMenu *visibilityMenu;
    QList<QAction *> alignActions, distributeActions;
    QAction *groupTransform;
    void updateArrangeActions();
    void updateVisibilityActions();
    void updateContextTools();
    QToolButton *makeContextTool(QWidget *view);
    void showPie(int index, QPoint global, SelectionView *view);
    bool restoreMapAfterQuad = false, initializedSplit = false;
    LayoutView *layoutView;
    Preview *preview;
    QList<Preview *> sceneViews; // Editing panes, plus the game view during a separate playtest.
    QDialog *playWindow = nullptr;
    Preview *windowView = nullptr;
    bool pickedInPlayWindow = false;
    QAction *playRecovery = nullptr;
    QPushButton *windowPause = nullptr;
    QAction *windowPlayAction;
    QAction *togglePlayAction;
    Preview *playView() const { return windowView ? windowView : preview; }
    void setupSelection(SelectionView *view);
    enum class Visibility { Hide, Isolate, ShowAll, Lock, UnlockAll };
    void addSelectionMenus(QMenu *editMenu, QMenu *selectMenu);
    bool allFreeProps() const;
    void arrange(arrangement::Command command);
    QHash<Visibility,QAction *> visibilityActions;
    void setVisibility(Visibility command);
    void setupPreview(Preview *view);
    void openPlayWindow();
    void releasePlayWindow();
    QListWidget *list;
    AssetCatalog *assetBrowser;
    AssetList *assets;
    void refreshAssets(const QString &key = {}) { assetBrowser->refresh(library, key); }
    QDoubleSpinBox *x, *y, *z, *angle, *rotationX, *rotationZ;
    std::array<QDoubleSpinBox *, 3> scale;
    QPushButton *remove;
    QAction *groundShadows, *frameMapSelection, *frame3DSelection;
    QActionGroup *editorCameraActions;
    QList<QPushButton *> gizmoButtons;
    QPushButton *lastSelectionTool = nullptr, *lastTransformTool = nullptr;
    QAction *projection;
    QToolBar *viewNavigation;
    ViewportShading editShading = ViewportShading::Textured;
    enum class CityTool { Road, Lot, Block };
    QAction *editGrid;
    void cityDialog(CityTool tool, int index = -1);
    bool importCityModels();
    void openCityWorld();
    void refreshList(QSet<int> objects = {});
    void showAssetMenu(int index, QPoint global);
    void editTransform(int index);
    void applyTransform(int index, const Object &updated);
    enum class ResetPart { Position, Rotation, Scale, All };
    static QIcon resetIcon(ResetPart part);
    void resetTransform(ResetPart part);
    QToolButton *resetButton;
    QMenu *resetMenu;
    void select(int index);
    void showSelection(int active);
    void changeSelection(const QSet<int> &hits, SelectOperation operation);
    void moveSelection(int active, QPointF position, double height, bool useGrid = true);
    void edit(bool objectsChanged = false);
    void resetScene();
    void changeMode(Preview::Mode next);
    bool canReplace();
    bool save(bool choose);
    bool write(const QString &path, const QByteArray &bytes);
    void exportHeader();
    void title();
};
static QLabel *heading(const QString &s) {
    auto *label = new QLabel(s);
    label->setObjectName("PanelHeading");
    return label;
}
QIcon Editor::resetIcon(ResetPart part) {
    QPixmap icon(48, 48);
    icon.fill(Qt::transparent);
    QPainter p(&icon);
    p.scale(2, 2);
    p.setRenderHint(QPainter::Antialiasing);
    const QPen stroke(QColor("#edf3f1"), 1.7, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    const QPen accent(QColor("#8ad6b8"), 1.9, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(stroke);
    switch (part) {
    case ResetPart::Position:
        // An arrow returns to the origin of the axes.
        p.drawPolyline(QPolygonF{{4,4}, {4,20}, {20,20}});
        p.setPen(accent);
        p.drawLine(QPointF(19,5), QPointF(8,16));
        p.drawPolyline(QPolygonF{{8,10}, {8,16}, {14,16}});
        break;
    case ResetPart::Rotation:
        p.drawLine(QPointF(12,5), QPointF(12,12));
        p.drawLine(QPointF(12,12), QPointF(17,15));
        p.setPen(accent);
        p.drawArc(QRectF(3,3,18,18), 155*16, 300*16);
        p.drawPolyline(QPolygonF{{7,2}, {3,8}, {10,8}});
        break;
    case ResetPart::Scale:
        p.drawPolyline(QPolygonF{{4,9}, {4,3}, {21,3}, {21,20}, {15,20}});
        p.setPen(accent);
        p.drawRect(QRectF(3,13,8,8));
        p.drawLine(QPointF(17,7), QPointF(11,13));
        break;
    case ResetPart::All:
        p.drawPolygon(QPolygonF{{9,10}, {14,7}, {19,10}, {19,16}, {14,19}, {9,16}});
        p.drawPolyline(QPolygonF{{9,10}, {14,13}, {19,10}});
        p.drawLine(QPointF(14,13), QPointF(14,19));
        p.setPen(accent);
        p.drawArc(QRectF(2,2,20,20), 54*16, 208*16);
        p.drawPolyline(QPolygonF{{6,17}, {10,22}, {4,22}});
        break;
    }
    p.end();
    return editorToolIcon(icon);
}

// Keep the full label for accessibility and let Qt lay out the toolbar at
// icon width before it has to move an entire task page into overflow.
static QDoubleSpinBox *field(double min, double max, double step) {
    auto *box = new QDoubleSpinBox;
    box->setRange(min, max);
    box->setSingleStep(step);
    box->setDecimals(2);
    box->setKeyboardTracking(false);
    return box;
}
Editor::Editor() {
    loadEditorAppearance();
    auto *files = menuBar()->addMenu("&File");
    files->addAction("Welcome…",this,[this]{welcome();});
    files->addAction("&New", QKeySequence::New, this, [this] {
        if (!canReplace())
            return;
        scene = Scene{};
        layoutView->frameContents();
        project.clear();
        file.clear();
        resetScene();
        setWindowModified(false);
        title();
    });
    openFile = files->addAction("&Open…", QKeySequence::Open, this, [this] {
        const auto path =
            QFileDialog::getOpenFileName(this, "Open scene or project", {}, "Pico scenes and projects (*.picoscene *.picoproject)");
        if (!path.isEmpty())
            openDocument(path);
    });
    files->addAction("&Save", QKeySequence::Save, this, [this] { save(false); });
    files->addAction("Save &as…", QKeySequence::SaveAs, this, [this] { save(true); });
    auto *generateAsset = files->addAction(author::icon(author::Icon::Mesh), "Generate Asset…", this,
                                          [this] { openAsset({}, -1, AssetTool::Generate); });
    meshCommands << generateAsset;
    auto *exportAction = new QAction("Export C++ header…", this);
    connect(exportAction,&QAction::triggered,this,&Editor::exportHeader);
    meshCommands << exportAction;

    files->addSeparator();
    files->addAction("&Quit", QKeySequence(Qt::CTRL | Qt::Key_Q), this, &QWidget::close);

    auto *projects = menuBar()->addMenu("&Project");
    startGame = projects->addAction("New Game…", this, [this] {
        if (const auto game = chooseNewGame(this)) newProject(false, game->starter, game->folder);
    });
    projects->addSeparator();
    projects->addAction("New One-Room Project…", this, [this] { newProject(false); });
    projects->addAction("New Key and Door Project…", this, [this] { newProject(false, Starter::KeyDoor); });
    projects->addAction("New 2D Collection Game…", this, [this] { newProject(false, Starter::Tiles); });
    projects->addAction("New 3D Exploration Game…", this, [this] { newProject(false, Starter::Exploration); });
    auto openGameplay = [this](GameplayPage page) {
        if (!applyNodes()) return;
        Scene draft=scene;
        if (!editGameplay(this,draft,page) || serialize(draft,library)==serialize(scene,library)) return;
        commitGameplay(draft.tiles ? draft.tiles->rules : draft.rules, draft.nodeLayout, draft.arena);
        nodeEditor->sync();
    };
    projects->addSeparator();
    projects->addAction("Create Project from Current Scene…", this, [this] { newProject(true); });
    projectActions << projects->addAction("Project Browser…",this,[this] {
        const auto choice = browseScenes(this,project,file);
        if (!choice.path.isEmpty()) openScene(choice.path,project,choice.opening);
    });
    projectActions << projects->addAction("Project Settings…",this,[this] {
        auto info = projectInfo(project);
        if (editProjectInfo(this,info)) updateManifest(project,"game",info);
    });
    projectActions << projects->addAction("Archive Project…",this,&Editor::archiveProject);
    openingSceneAction = projects->addAction("Choose Opening Scene…", this, &Editor::chooseOpeningScene);
    projects->addSeparator();
    auto *nodes = projects->addAction("Node Editor", this, &Editor::openNodes);
    auto *gameFlow = projects->addAction("Game Flow",this,[this]{
        nodePanel->open();
        nodeEditor->showFlow();
        nodeEditor->setFocus();
    });
    auto *playGameAction = projects->addAction("Play Game",this,&Editor::playGame);
    projectActions << gameFlow << playGameAction;
    auto *nodeLibrary = projects->addAction("Node Library", this, [this] {
        nodePanel->open();
        nodeEditor->showLibrary();
    });
    auto *gameplay = projects->addAction("Gameplay and Logic…", this, [openGameplay] {
        openGameplay(GameplayPage::VisualRules);
    });
    auto *hud = projects->addAction("HUD Item Indicator…", this, &Editor::editHud);
    meshCommands << hud;
    auto *buildMenu = new QMenu("Build",this);
    buildMenu->addAction("Check PicoCalc Compatibility",this,[this]{buildApp(BuildTarget::Check);});
    buildMenu->addAction("Install on PicoCalc…", this, [this] { buildApp(BuildTarget::Device); });
    buildMenu->addAction("Package Game…", this, [this] { buildApp(BuildTarget::Package); });
    buildMenu->addSeparator();
    buildMenu->addAction("Build PicoCalc App…", this, [this] { buildApp(); });
    buildMenu->addAction(exportAction);
    buildMenu->addSeparator();
    buildMenu->addAction("Build Output", this, &Editor::showBuildOutput);

    auto *editMenu = menuBar()->addMenu("&Edit");
    history.setUndoLimit(100);
    undo = history.createUndoAction(this);
    redo = history.createRedoAction(this);
    undo->setShortcuts(QKeySequence::Undo);
    redo->setShortcuts(QKeySequence::Redo);
    editMenu->addActions({undo, redo});
    editMenu->addSeparator();
    duplicateAction = editMenu->addAction("Duplicate", QKeySequence("Ctrl+D"), this,
                                          [this] { duplicateSelection(false); });
    deleteAction = editMenu->addAction("Delete", QKeySequence::Delete, this, [this] { remove->click(); });
    deleteAction->setShortcutContext(Qt::WidgetShortcut);
    connect(&history, &QUndoStack::cleanChanged, this, [this](bool clean) { setWindowModified(!clean || (nodeEditor && nodeEditor->pending())); });

    auto *terrainMenu = menuBar()->addMenu("&Terrain");
    meshCommands << terrainMenu->menuAction();
    terrainMenu->addAction("Terrain Editor…",this,[this] {
        if (scene.arena) {
            statusBar()->showMessage("Terrain editing is available in 3D rooms. Arena matches use a flat floor.",5000);
            return;
        }
        if (playView()->isPlaying() || playView()->isPaused()) changeMode(Preview::Editing);
        showTerrain();
    });
    auto *city = menuBar()->addMenu("&City");
    meshCommands << city->menuAction();
    city->addAction("Open full PicoGTA map…", this, &Editor::openCityWorld);
    city->addAction("Generate PicoGTA block…", this, [this] { cityDialog(CityTool::Block); });
    city->addAction("Add road segment…", this, [this] { cityDialog(CityTool::Road); });
    city->addAction("Add building lot…", this, [this] { cityDialog(CityTool::Lot); });
    editGrid = city->addAction("Edit grid placement…", this, [this] {
        const auto &p = scene.objects[selected].placement;
        cityDialog(p->kind == pico_studio::GridKind::Road ? CityTool::Road : CityTool::Lot, selected);
    });
    city->addSeparator();
    city->addAction("Import PicoGTA models…", this, [this] { importCityModels(); });

    auto *root = new QWidget;
    auto *bar = new QHBoxLayout(root);
    bar->setContentsMargins(8, 3, 8, 3);
    sceneTools = new QWidget;
    auto *sceneBar = new QHBoxLayout(sceneTools);
    sceneBar->setContentsMargins(0,0,0,0);
    bar->addWidget(sceneTools);
    viewChoice = new QComboBox;
    viewChoice->setAccessibleName("Scene view");
    viewChoice->addItems({"3D View","2D Layout","Split","Quad View"});
    sceneBar->addWidget(viewChoice);
    auto *pages = commandTabs(sceneBar, taskTabs);
    designTab = taskTabs->addTab("Design");
    viewTab = taskTabs->addTab("View");
    taskTabs->addTab("Gameplay");
    auto *authorPage = commandPage(pages);
    auto *viewPage = commandPage(pages);
    auto *gameplayPage = commandPage(pages);
    designTools = new QWidget;
    auto *designPage = new QHBoxLayout(designTools);
    designPage->setContentsMargins(0,0,0,0);
    designPage->setSpacing(0);
    authorPage->addWidget(designTools);
    tileCommands = new QWidget;
    auto *tileRow = new QHBoxLayout(tileCommands);
    tileRow->setContentsMargins(0,0,0,0);
    tileCommands->hide();
    authorPage->addWidget(tileCommands);

    auto *nodeGroup = commandGroup(gameplayPage, "Nodes");
    auto *nodeButton = new CompactCommand(viewportIcon(ViewportIcon::Nodes), "Node Editor");
    nodeGroup->addWidget(nodeButton);
    auto *flowButton=new CompactCommand(viewportIcon(ViewportIcon::Flow),"Game Flow");
    flowButton->setToolTip("Connect screens and levels in a project");
    nodeGroup->addWidget(flowButton);
    connect(flowButton,&QPushButton::clicked,gameFlow,&QAction::trigger);
    connect(gameFlow,&QAction::changed,flowButton,[=]{flowButton->setEnabled(gameFlow->isEnabled());});
    auto *libraryButton = new CompactCommand(viewportIcon(ViewportIcon::Library),nodeLibrary->text());
    nodeGroup->addWidget(libraryButton);
    connect(libraryButton,&QPushButton::clicked,nodeLibrary,&QAction::trigger);
    auto *logicGroup = commandGroup(gameplayPage, "Rules");
    connect(nodeButton, &QPushButton::clicked, nodes, &QAction::trigger);
    auto *visualRules = new CompactCommand(viewportIcon(ViewportIcon::Rules), "Visual Rules");
    auto *script = new CompactCommand(viewportIcon(ViewportIcon::Script), "Script");
    logicGroup->addWidget(visualRules);
    logicGroup->addWidget(script);
    connect(visualRules, &QPushButton::clicked, gameplay, &QAction::trigger);
    connect(script, &QPushButton::clicked, this, [openGameplay] { openGameplay(GameplayPage::Script); });
    auto *sceneGroup = commandGroup(gameplayPage, "Scene");
    sceneGameplay = sceneGroup->parentWidget();
    toolbarEvent = new CompactCommand(viewportIcon(ViewportIcon::Event), "Add event…");
    auto *indicator = new CompactCommand(viewportIcon(ViewportIcon::Hud), hud->text());
    sceneGroup->addWidget(toolbarEvent);
    sceneGroup->addWidget(indicator);
    connect(toolbarEvent, &QPushButton::clicked, this, &Editor::editEvent);
    connect(indicator, &QPushButton::clicked, hud, &QAction::trigger);

    auto *createGroup = commandGroup(designPage, "Create");
    auto *modifyGroup = commandGroup(designPage, "Modify");
    auto *selectGroup = commandGroup(designPage, "Select");
    auto *addAsset = new CompactCommand(viewportIcon(ViewportIcon::AddAsset), "Add Asset");
    createGroup->addWidget(addAsset);
    auto *assetEditor = new CompactCommand(author::icon(author::Icon::Pencil), "Asset Editor");
    assetEditor->setToolTip("Asset Editor · Edit the selected prop or create an asset");
    createGroup->addWidget(assetEditor);
    connect(assetEditor, &QPushButton::clicked, this, [this] {
        if (selection.size() == 1 && selected >= 0 && !scene.objects[selected].placement)
            openAsset(scene.objects[selected].asset, selected);
        else openAsset();
    });
    editBlender = new QToolButton;
    editBlender->setIcon(author::blenderIcon());
    editBlender->setIconSize(QSize(22, 22));
    editBlender->setAccessibleName("Edit in Blender…");
    editBlender->setEnabled(false);
    createGroup->addWidget(editBlender);
    connect(editBlender, &QToolButton::clicked, this, [this] {
        openAsset(scene.objects.at(selected).asset, selected, AssetTool::Blender);
    });
    auto *transformTools = new QButtonGroup(this);
    auto areaButton = [&](const QString &label, SelectTool tool, const QString &hint) {
        auto *button = new QPushButton(label);
        button->setCheckable(true);
        button->setFocusPolicy(Qt::NoFocus);
        button->setToolTip(hint);
        transformTools->addButton(button);
        button->setParent(sceneTools); button->hide();
        connect(button, &QPushButton::clicked, this, [this, tool, button] {
            lastSelectionTool = button;
            layoutView->setSelectTool(tool);
            for (auto *view : sceneViews) view->setSelectTool(tool);
            updateContextTools();
        });
        return button;
    };
    auto *boxSelect = areaButton("Box Select", SelectTool::Box, "Drag a box. Shift adds, Ctrl subtracts. B toggles selection mode.");
    lastSelectionTool = boxSelect;
    auto *lassoSelect = areaButton("Lasso Select", SelectTool::Lasso, "Draw a loop. Shift adds, Ctrl subtracts. Ctrl + right-drag adds from any tool.");
    auto *selectTools = new QToolButton;
    auto *selectMenu = new QMenu(selectTools);
    selectTools->setCheckable(true);
    selectTools->setText("Select"); selectTools->setMenu(selectMenu);
    selectTools->setPopupMode(QToolButton::InstantPopup);
    for (auto *b : {boxSelect,lassoSelect}) {
        auto *choice=selectMenu->addAction(b->text(),b,&QPushButton::click);
        choice->setCheckable(true);
        connect(b,&QPushButton::toggled,choice,&QAction::setChecked);
        connect(b,&QPushButton::toggled,selectTools,[selectTools,b](bool checked) {
            selectTools->setChecked(checked);
            selectTools->setText(checked ? b->text() : "Select");
            selectTools->setIcon(viewportIcon(checked && b->text() == "Lasso Select" ? ViewportIcon::Lasso : ViewportIcon::Box));
        });
    }
    selectTools->setIcon(viewportIcon(ViewportIcon::Box));
    selectTools->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    selectGroup->addWidget(selectTools);
    addSelectionMenus(editMenu, selectMenu);
    auto toolButton = [&](const QString &name, TransformTool tool, const QString &hint) {
        auto *button = new CompactCommand(viewportIcon(tool == TransformTool::Move ? ViewportIcon::Move :
                                     tool == TransformTool::Rotate ? ViewportIcon::Rotate : ViewportIcon::Scale), name);
        button->setCheckable(true);
        button->setChecked(tool == TransformTool::Move);
        gizmoButtons.append(button);
        if (tool == TransformTool::Move) lastTransformTool = button;
        button->setToolTip(name + " · " + hint);
        button->setAccessibleDescription(hint);
        transformTools->addButton(button);
        modifyGroup->addWidget(button);
        connect(button, &QPushButton::clicked, this, [this, tool, button] {
            lastTransformTool = button;
            layoutView->setSelectTool(SelectTool::Pointer);
            layoutView->gizmo.setTool(tool);
            layoutView->update();
            for (auto *view : sceneViews) {
                view->setSelectTool(SelectTool::Pointer);
                view->gizmo.setTool(tool);
                view->update();
            }
            updateContextTools();
        });
    };
    toolButton("Move", TransformTool::Move, "Drag an axis to move. Ctrl-drag an object to move a copy of the selection.");
    toolButton("Rotate", TransformTool::Rotate, "Drag an axis ring to rotate. For Player start, drag the gold arrow to aim.");
    toolButton("Scale", TransformTool::Scale, "Drag a colored square to scale one local axis, or drag the center to scale uniformly");
    toggleSelection = new QAction(this);
    toggleSelection->setShortcut(Qt::Key_B);
    addAction(toggleSelection);
    toggleSelection->setAutoRepeat(false);
    connect(toggleSelection, &QAction::triggered, this, [this] {
        auto *next = lastSelectionTool->isChecked() ? lastTransformTool : lastSelectionTool;
        next->click();
    });
    bar->addStretch();
    bar->addWidget(commandDivider());
    play = new QToolButton;
    play->setText("Play");
    play->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    play->setIcon(author::icon(author::Icon::Play, true));
    play->setObjectName("play");
    stop = new QPushButton("Stop");
    bar->addWidget(play);
    windowPlayAction = new QAction(style()->standardIcon(QStyle::SP_TitleBarNormalButton),
                                   "Play in Separate Window", this);
    windowPlayAction->setShortcut(QKeySequence(Qt::Key_F6));
    windowPlayAction->setToolTip("Play in Separate Window (F6)");
    connect(windowPlayAction, &QAction::triggered, this, &Editor::openPlayWindow);
    auto *playMenu = new QMenu(play);
    playMenu->addAction(playGameAction);
    playMenu->addAction("Play Scene",this,[this]{if (!stop->isEnabled()) play->click();});
    playMenu->addAction(windowPlayAction);
    play->setMenu(playMenu); play->setPopupMode(QToolButton::MenuButtonPopup);
    bar->addWidget(stop);
    bar->addWidget(commandDivider());
    auto *build = new QToolButton;
    build->setText("&Build"); build->setMenu(buildMenu); build->setPopupMode(QToolButton::InstantPopup);
    bar->addWidget(build);
    auto *commands = addToolBar("Scene tools");
    commands->setObjectName("SceneTools");
    commands->setMovable(false);
    commands->addWidget(root);
    setDockNestingEnabled(true);
    auto makeDock = [this](const QString &title, const QString &id, QWidget *content, Qt::DockWidgetArea area) {
        auto *panel = new QDockWidget(title, this);
        panel->setObjectName(id);
        panel->setWidget(content);
        addDockWidget(area, panel);
        return panel;
    };
    auto *objectsPanel = new QWidget;
    auto *objectsLayout = new QVBoxLayout(objectsPanel);
    objectsLayout->setSpacing(3);
    auto *side = new QWidget;
    auto *tools = new QVBoxLayout(side);
    tools->setContentsMargins(5, 3, 5, 3);
    tools->setSpacing(3);
    objectHeading = heading("Scene objects");
    objectsLayout->addWidget(objectHeading);
    list = new QListWidget;
    list->setObjectName("sceneObjects");
    list->setSelectionMode(QAbstractItemView::ExtendedSelection);
    objectsLayout->addWidget(list, 1);
    list->addAction(deleteAction);
    list->setMinimumHeight(36);
    connect(addAsset, &QPushButton::clicked, this, [this] { openLibrary(); });
    auto *panel = new QWidget;
    auto *catalog = new QVBoxLayout(panel);
    catalog->setContentsMargins(6, 8, 6, 8);
    assetBrowser = new AssetCatalog;
    assets = assetBrowser->assets;
    catalog->addWidget(assetBrowser, 1);
    catalog->setSpacing(4);
    auto *importButton = new CompactCommand(author::icon(author::Icon::Import), "Import assets…");
    addToScene = new QPushButton;
    auto *newAsset = new CompactCommand(author::icon(author::Icon::New), "New Asset…");
    auto *editAsset = new CompactCommand(author::icon(author::Icon::Pencil), "Edit Asset…");
    auto *blender = new CompactCommand(author::blenderIcon(), "Edit in Blender…");
    blender->setObjectName("LibraryBlender");
    addToScene->setIcon(viewportIcon(ViewportIcon::AddAsset));
    for (auto *button : {newAsset, editAsset, blender, importButton})
        button->setStyleSheet("padding: 4px 3px;");
    catalog->addWidget(new LibraryCommands(newAsset, editAsset, blender, importButton));
    connect(newAsset, &QPushButton::clicked, this, [this] { openAsset(); });
    connect(editAsset, &QPushButton::clicked, this, [this] {
        if (assets->currentItem()) openAsset(assets->currentKey());
    });
    connect(assets, &QListWidget::currentItemChanged, editAsset,
            [this,editAsset](QListWidgetItem *item){
                editAsset->setEnabled(item != nullptr);
                editAsset->setText(item && library.value(assets->currentKey()).terrain ? "Place and Edit…" : "Edit Asset…");
                editAsset->setToolTip(editAsset->text());
            });
    connect(blender, &QPushButton::clicked, this, [this] {
        if (assets->currentItem()) openAsset(assets->currentKey(), -1, AssetTool::Blender);
    });
    connect(assets, &QListWidget::currentItemChanged, blender, [this, blender](QListWidgetItem *item) {
        const auto asset = library.constFind(assets->currentKey());
        const bool mesh = item && asset != library.cend() && !asset->terrain && asset->billboard.isEmpty();
        blender->setEnabled(mesh && !asset->animatedMesh);
        blender->setToolTip(!mesh ? "Edit in Blender… · Select a model."
                            : asset->animatedMesh ? Blender::staticMeshHint
                            : "Edit in Blender… · Review the returned model in the Asset Editor.");
    });
    libraryPanel = new CanvasPanel(this, "Asset Library", "AssetLibrary", panel, CanvasPanel::Position::Library,
                                   addToScene);
    auto menuButtonAction = [](QMenu &menu, QPushButton *button) {
        auto *action = menu.addAction(button->icon(), button->text(), button, &QPushButton::click);
        action->setEnabled(button->isEnabled());
        action->setToolTip(button->toolTip());
        return action;
    };
    assetBrowser->enableMenu(library, [this, editAsset, blender, generateAsset, menuButtonAction](QMenu &menu, const QString &key) {
        menu.setDefaultAction(menuButtonAction(menu, addToScene));
        menuButtonAction(menu, editAsset);
        menuButtonAction(menu, blender);
        QSet<int> matches;
        for (int i = 0; i < scene.objects.size(); ++i)
            if (scene.objects[i].asset == key && scene.objects[i].selectable()) matches.insert(i);
        auto *select = menu.addAction(QString("Select in Scene (%1)").arg(matches.size()), this, [this, matches] {
            changeSelection(matches, SelectOperation::Replace);
            if (layoutView->isVisible()) layoutView->frameSelection();
            for (auto *view : sceneViews) if (view->isVisible()) view->frameSelection();
        });
        select->setEnabled(!matches.isEmpty());
        menu.addAction(generateAsset);
    }, [newAsset, importButton, generateAsset, menuButtonAction](QMenu &menu, const QString &) {
        menuButtonAction(menu, newAsset);
        menu.addAction(generateAsset);
        menuButtonAction(menu, importButton);
    });
    auto *viewMenu = menuBar()->addMenu("&View");
    viewMenu->addAction(windowPlayAction);
    viewMenu->addSeparator();
    viewMenu->addAction(libraryPanel->toggleAction());
    quad = viewMenu->addAction("Quad View");
    quad->setCheckable(true);
    quad->setShortcut(QKeySequence("Ctrl+Alt+Q"));
    quad->setToolTip("Toggle Top, Left, Front and 3D views (Ctrl+Alt+Q)");
    menuBar()->addMenu(buildMenu);
    auto *options = menuBar()->addMenu("&Options");
    auto *preferences = options->addAction("Editor Settings…");
    preferences->setShortcut(QKeySequence("Ctrl+,"));
    auto *renderer = options->addMenu("3D Renderer");
    auto *rendererGroup = new QActionGroup(renderer);
    for (bool gpu : {false, true}) {
#ifdef Q_OS_MACOS
        if (gpu) continue;
#endif
        auto *action = renderer->addAction(gpu ? "GPU (OpenGL)" : "CPU");
        rendererGroup->addAction(action);
        action->setCheckable(true);
        action->setChecked(gpu == GpuRaster::enabled());
        connect(action, &QAction::triggered, this, [this, gpu] {
            GpuRaster::setEnabled(gpu);
            for (auto *view : sceneViews) if (view->isVisible()) view->refreshFrame();
            statusBar()->showMessage(GpuRaster::instance().status(), 8000);
        });
    }
    renderer->addSeparator();
    auto *rendererStatus = renderer->addAction(QString());
    rendererStatus->setEnabled(false);
    connect(renderer, &QMenu::aboutToShow, this, [rendererStatus] {
        rendererStatus->setText(GpuRaster::instance().status());
    });
    options->addAction("Pie Menu Editor…", this, [this] { editPieMenus(this); });
    auto *help = menuBar()->addMenu("&Help");
    auto *reader=createHelpReader(this);
    helpPanel=new CanvasPanel(this,"Help","SceneStudioHelp",reader,CanvasPanel::Position::Help);
    helpPanel->installEventFilter(this);
    firstSteps = help->addAction("Scene Studio Guide", QKeySequence(Qt::Key_F1), this, [this,reader] {
        helpPanel->open();
        reader->setFocus();
    });
    StudioLog::addMenuActions(help);
    help->addAction("About Pico Scene Studio",this,[this] {
        QMessageBox::about(this,"About Pico Scene Studio",QString(
            "<h3>Pico Scene Studio %1</h3>Qt %2 · Pico Game Engine c2461ca4"
            "<p>GNU General Public License v3. See LICENSE and THIRD_PARTY.md in the distribution.</p>")
            .arg(QApplication::applicationVersion(),qVersion()));
    });
    auto *autosave = new QTimer(this);
    connect(autosave,&QTimer::timeout,this,[this] {
        if (history.isClean()) { recovery.clear(); return; }
        if (!recovery.snapshot(file,project,serialize(scene,library)))
            statusBar()->showMessage("Recovery copy failed. Save your scene manually.",10000);
    });
    autosave->start(60000);
    connect(assets, &QListWidget::currentItemChanged, this, [this](QListWidgetItem *item) {
        addToScene->setEnabled(item && libraryTarget.has_value());
    });
    connect(assets, &QListWidget::itemActivated, addToScene, &QPushButton::click);
    connect(libraryPanel->toggleAction(), &QAction::toggled, this, [this](bool visible) {
        if (!visible) setLibraryTarget();
    });
    connect(importButton, &QPushButton::clicked, this, [this] {
        const auto files = QFileDialog::getOpenFileNames(this, "Import assets", {},
            "Scene assets (*.sprite3d *.uv *.rgb565 *.bin *.billboard)");
        importFiles(files);
    });
    refreshAssets("house");
    auto *transformHeader = new QHBoxLayout;
    positionScope = heading("Position");
    positionScope->setWordWrap(true);
    transformHeader->addWidget(positionScope, 1);
    resetButton = new QToolButton;
    resetButton->setText("Reset");
    resetButton->setAccessibleName("Reset transform");
    resetButton->setPopupMode(QToolButton::InstantPopup);
    resetMenu = new QMenu("Reset transform", resetButton);
    auto resetAction = [this](const QString &label, ResetPart part, QKeySequence shortcut = {}) {
        auto *action = resetMenu->addAction(resetIcon(part), label);
        const QString command = "Reset " + label.toLower();
        action->setIconText(command);
        action->setToolTip(shortcut.isEmpty() ? command :
                           QString("%1 (%2)").arg(command, shortcut.toString(QKeySequence::NativeText)));
        action->setShortcut(shortcut);
        addAction(action);
        connect(action, &QAction::triggered, this, [this, part] { resetTransform(part); });
    };
    resetAction("Position", ResetPart::Position, QKeySequence("Alt+G"));
    resetAction("Rotation", ResetPart::Rotation, QKeySequence("Alt+R"));
    resetAction("Scale", ResetPart::Scale, QKeySequence("Alt+S"));
    resetMenu->addSeparator();
    resetAction("All transforms", ResetPart::All);
    resetButton->setMenu(resetMenu);
    transformHeader->addWidget(resetButton);
    tools->addLayout(transformHeader);
    auto *form = new QFormLayout;
    form->setVerticalSpacing(3);
    x = field(-worldRadius, worldRadius, 0.25);
    z = field(-worldRadius, worldRadius, 0.25);
    angle = field(-360, 360, 15);
    rotationX = field(-360, 360, 15);
    rotationZ = field(-360, 360, 15);
    for (auto *box : {rotationX, angle, rotationZ})
        box->setSuffix("°");
    y = field(-heightLimit, heightLimit, 0.25);
    form->addRow("X", x);
    form->addRow("Y (height)", y);
    form->addRow("Z", z);
    activeTransform = heading("");
    activeTransform->setWordWrap(true);
    form->addRow(activeTransform);
    form->addRow("Rotation X", rotationX);
    form->addRow("Rotation Y", angle);
    form->addRow("Rotation Z", rotationZ);
    for (int axis = 0; axis < 3; ++axis) {
        scale[axis] = field(0.1, 8, 0.1);
        form->addRow(QString("Scale %1").arg(QStringLiteral("XYZ")[axis]), scale[axis]);
    }
    tools->addLayout(form);
    eventButton=new QPushButton("Add event…");
    tools->addWidget(eventButton);
    connect(eventButton,&QPushButton::clicked,this,&Editor::editEvent);
    remove = new QPushButton("Remove object");
    objectsLayout->addWidget(remove);
    auto *browser = new CanvasPanel(this, "Scene Objects", "SceneObjects", objectsPanel, CanvasPanel::Position::Browser);
    inspectorPanel = new CanvasPanel(this, "Transform", "TransformInspector", side, CanvasPanel::Position::Inspector);
    nodeEditor = NodeEditor::create(scene);
    nodePanel = new CanvasPanel(this, "Node Editor", "NodeEditor", nodeEditor, CanvasPanel::Position::Nodes);
    auto *flowPanel=nodeEditor->flowEditor;
    flowPanel->playGame=[this]{playGame();};
    flowPanel->assetImage=[this](const QString &key)->QImage{
        const auto asset=library.constFind(key);
        if (asset==library.cend()) return {};
        if (!asset->billboard.isEmpty()) return author::Document::fromAsset(*asset).sheet.frames.value(0);
        if (!asset->texture.isEmpty()) return author::readTexture(asset->texture);
        return {};
    };
    flowPanel->openLevel=[this](const QString &relative){
        const auto path=QFileInfo(project).absoluteDir().filePath(relative);
        if (relative.isEmpty() || relativeProjectScene(project,path)!=relative) {
            QMessageBox::warning(this,"Open Level","Choose a saved scene inside the project.");
            return;
        }
        if (!applyNodes(false)) return;
        QScopedValueRollback<bool> switching(openingFlowLevel,true);
        if (QFileInfo(file)!=QFileInfo(path)) openScene(path,project);
        if (QFileInfo(file)==QFileInfo(path)) {
            nodePanel->toggleAction()->setChecked(false);
            taskTabs->setCurrentIndex(designTab);
            if (tileWorkspace) tileWorkspace->setFocus();
            else if (layoutView->isVisible()) layoutView->setFocus();
            else preview->setFocus();
        }
    };
    flowPanel->check=[this](const QJsonObject &graph,bool save)->QString{
        Library assets=library;
        PlayWorld world;
        const auto error=flow::load(project,file,scene,assets,world,&graph);
        if (!error.isEmpty()) return error;
        if (save && !updateManifest(project,"flow",graph)) return "Could not save Game Flow.";
        return {};
    };
    flowPanel->doors=[this](const QStringList &paths){
        QMap<QString,QStringList> result;
        for (const auto &path:paths) {
            const auto full=QFileInfo(project).absoluteDir().filePath(path);
            if (path.isEmpty() || relativeProjectScene(project,full)!=path) continue;
            Scene room;
            if (QFileInfo(file)==QFileInfo(full)) room=scene;
            else {
                Library assets=library;
                if (!readSceneFile(full,assets,room).isEmpty()) continue;
            }
            for (const auto &obj:std::as_const(room.objects))
                if (!obj.event.destination.isEmpty()) result[path]<<obj.event.destination;
        }
        return result;
    };
    nodeEditor->commit = [this](const QJsonArray &rules, const QJsonArray &layout) {
        // Applying a draft during pause must preserve the player and current room.
        if (tileWorkspace ? tileWorkspace->paused() : playView()->isPaused()) {
            beforeEdit("edit gameplay");
            scene.nodeLayout=layout;
            if (scene.tiles) scene.tiles->rules=rules;
            else scene.rules=rules;
        } else commitGameplay(rules,layout,scene.arena);
    };
    nodeEditor->selectObject = [this](int i) {
        if (i<0 || i>=scene.objects.size() || !scene.objects.at(i).selectable()) return;
        select(i);
        list->scrollToItem(list->item(i+1));
    };
    nodeEditor->frameTarget = [this] {
        if (layoutView->isVisible()) layoutView->frameSelection();
        for (auto *view:sceneViews) if (view->isVisible()) view->frameSelection();
    };
    nodeEditor->commitObject = [this](int index,const ObjectEvent &event,bool continuing,bool rename) {
        if (index==selected && eventButton->isEnabled()) changeObjectEvent(index,event,continuing,rename);
    };
    nodeEditor->pendingChanged = [this] {
        setWindowModified(!history.isClean() || nodeEditor->pending());
    };
    panels = {browser, libraryPanel, inspectorPanel, nodePanel, helpPanel};
    libraryPanel->installEventFilter(this);
    layoutView = new LayoutView(scene, library);
    preview = new Preview(scene, library);
    sceneViews = {new Preview(scene, library, Preview::Pane::Top),
                  new Preview(scene, library, Preview::Pane::Left),
                  new Preview(scene, library, Preview::Pane::Front), preview};
    auto *previewPanel = new QWidget;
    auto *previewColumn = new QVBoxLayout(previewPanel);
    auto *grid = new QGridLayout;
    grid->setColumnStretch(0, 1);
    grid->setColumnStretch(1, 1);
    grid->setRowStretch(0, 1);
    auto *mapPanel = new QWidget;
    auto *mapColumn = new QVBoxLayout(mapPanel);
    mapColumn->setContentsMargins(0, 0, 0, 0);

    auto *mapTools = new QToolBar("2D map tools");
    mapTools->setAccessibleName(mapTools->windowTitle());
    mapTools->setIconSize(QSize(22, 22));
    mapTools->setToolButtonStyle(Qt::ToolButtonIconOnly);
    mapTools->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
    mapTools->addAction(viewportIcon(ViewportIcon::ZoomIn), "Zoom In", layoutView, [this] { layoutView->zoomBy(1.25); });
    mapTools->addAction(viewportIcon(ViewportIcon::ZoomOut), "Zoom Out", layoutView, [this] { layoutView->zoomBy(1 / 1.25); });
    frameMapSelection = mapTools->addAction(viewportIcon(ViewportIcon::Selection), "Frame Selection", layoutView, &LayoutView::frameSelection);
    auto *mapScene = mapTools->addAction(zoomToSceneIcon(), "Frame Scene", layoutView, &LayoutView::frameContents);
    auto *mapBounds = mapTools->addAction(viewportIcon(ViewportIcon::Bounds), "Full Map", layoutView, &LayoutView::fit);
    mapTools->addSeparator();
    auto *showGrid = mapTools->addAction(viewportIcon(ViewportIcon::Grid), "Show Grid");
    showGrid->setCheckable(true);
    showGrid->setChecked(true);
    connect(showGrid, &QAction::toggled, layoutView, &LayoutView::setGridVisible);
    auto *mapDisplay = new QMenu("2D Display", mapTools);
    addShadingChoices(mapDisplay, "layout/shading", true, [this](auto mode) { layoutView->setShading(mode); });
    mapTools->removeAction(showGrid);
    mapDisplay->addSeparator();
    mapDisplay->addAction(showGrid);
    mapTools->addWidget(menuButton("Display", mapDisplay));
    mapColumn->addWidget(layoutView, 1);
    mapDock = makeDock("2D Layout", "LayoutMap", mapPanel, Qt::RightDockWidgetArea);
    previewDock = makeDock("3D View", "SceneViewport", previewPanel, Qt::RightDockWidgetArea);
    splitDockWidget(mapDock, previewDock, Qt::Horizontal);
    viewMenu->insertAction(quad, browser->toggleAction());
    viewMenu->insertAction(quad, inspectorPanel->toggleAction());
    viewMenu->insertAction(quad, nodePanel->toggleAction());
    viewMenu->insertAction(quad, helpPanel->toggleAction());
    for (auto *panelDock : {mapDock, previewDock})
        viewMenu->insertAction(quad, panelDock->toggleViewAction());
    viewMenu->insertSeparator(quad);

    auto *viewTools = new QToolBar("3D view tools");
    viewTools->setAccessibleName(viewTools->windowTitle());
    viewTools->setIconSize(QSize(22, 22));
    viewTools->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
    viewTools->setToolButtonStyle(Qt::ToolButtonIconOnly);
    auto *snapMenu = new QMenu("Snapping", this);
    auto *steps = new QActionGroup(this);
    auto *snap = new QAction("Snap: Off", this);
    snap->setMenu(snapMenu);
    snap->setToolTip("Snap movement and placement to the world grid, and axis rotations to 15°");
    for (double step : {0., .25, .5, 1., 5., 10.}) {
        auto *choice = snapMenu->addAction(step ? QString::number(step) + (step == 1 ? " unit" : " units") : QString("Off"));
        steps->addAction(choice);
        choice->setCheckable(true);
        choice->setChecked(!step);
        connect(choice, &QAction::triggered, this, [this, step, snap] {
            snapStep = step;
            snap->setText(step ? QString("Snap: %1").arg(step) : QString("Snap: Off"));
            layoutView->gizmo.angleStep = step ? 15. : 0.;
            for (auto *view : sceneViews) view->gizmo.angleStep = layoutView->gizmo.angleStep;
        });
    }
    auto *snapButton = new QToolButton;
    snapButton->setDefaultAction(snap); snapButton->setPopupMode(QToolButton::InstantPopup);
    modifyGroup->addWidget(snapButton);
    viewNavigation = viewTools;
    editorCameraActions = new QActionGroup(this);
    editorCameraActions->setExclusive(false);
    auto cameraAction = [&](const QIcon &icon, const QString &name, auto apply) {
        auto *action = viewTools->addAction(icon, name, this, [this, apply] {
            for (auto *view : sceneViews) if (view != windowView) apply(*view);
            preview->setFocus();
        });
        editorCameraActions->addAction(action);
        return action;
    };
    cameraAction(viewportIcon(ViewportIcon::ZoomIn), "Zoom In", [](Preview &view) { view.zoomBy(.8); });
    cameraAction(viewportIcon(ViewportIcon::ZoomOut), "Zoom Out", [](Preview &view) { view.zoomBy(1.25); });
    frame3DSelection = cameraAction(viewportIcon(ViewportIcon::Selection), "Frame Selection",
                                    [](Preview &view) { view.frameSelection(); });
    auto *viewScene = cameraAction(zoomToSceneIcon(), "Frame Scene", [](Preview &view) { view.frameScene(); });
    viewScene->setToolTip("Frame Scene · Double-click middle mouse\nMiddle-drag to pan · Shift + middle-drag to orbit · Scroll to zoom");
    auto *viewBounds = cameraAction(viewportIcon(ViewportIcon::Bounds), "Frame World", [](Preview &view) { view.frameWorld(); });
    viewTools->addSeparator();
    auto *viewGrid = viewTools->addAction(viewportIcon(ViewportIcon::Grid), "Show Grid");
    viewGrid->setCheckable(true);
    viewGrid->setChecked(true);
    editorCameraActions->addAction(viewGrid);
    connect(viewGrid, &QAction::toggled, this, [this](bool on) {
        for (auto *view : sceneViews) view->setGridVisible(on);
    });
    QPixmap shadowIcon(24, 24);
    shadowIcon.fill(Qt::transparent);
    {
        QPainter p(&shadowIcon);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor("#819297"));
        p.drawEllipse(QRectF(8, 15, 15, 5));
        p.setBrush(QColor("#8ad6b8"));
        p.drawEllipse(QRectF(3, 4, 12, 12));
    }
    groundShadows = new QAction(editorToolIcon(shadowIcon), "Ground Shadows", this);
    groundShadows->setCheckable(true);
    connect(groundShadows, &QAction::triggered, this, [this](bool on) {
        beforeEdit("ground shadows");
        scene.shadows = on;
        for (auto *view : sceneViews)
            view->refreshFrame();
    });
    resetMenu->setIcon(resetIcon(ResetPart::All));
    QPixmap quadIcon(24, 24);
    quadIcon.fill(Qt::transparent);
    {
        QPainter p(&quadIcon);
        p.setPen(QPen(QColor("#edf3f1"), 1.5));
        p.drawRect(3, 4, 18, 16);
        p.drawLine(12, 4, 12, 20);
        p.drawLine(3, 12, 21, 12);
        p.fillRect(13, 13, 7, 6, QColor("#8ad6b8"));
    }
    quad->setIcon(editorToolIcon(quadIcon));
    auto *displayMenu = new QMenu("Display", viewTools);
    displayMenu->addSection("Viewport shading");
    addShadingChoices(displayMenu, "viewport/shading", false, [this](auto mode) {
        editShading = *mode;
        for (auto *view : sceneViews) view->setShading(*mode);
    });
    displayMenu->addSeparator();
    projection = displayMenu->addAction("Switch to Perspective", preview, [this] {
        preview->toggleProjection();
        preview->setFocus();
    });
    editorCameraActions->addAction(projection);
    displayMenu->addAction(viewGrid);
    viewTools->removeAction(viewGrid);
    displayMenu->addAction(groundShadows);
    auto rememberGrid = [this](QAction *action, const QString &key) {
        action->setChecked(QSettings("PicoGameEngine", "SceneStudio").value(key, true).toBool());
        connect(action, &QAction::toggled, this, [key](bool checked) {
            QSettings("PicoGameEngine", "SceneStudio").setValue(key, checked);
        });
    };
    rememberGrid(viewGrid, "viewport/grid");
    rememberGrid(showGrid, "layout/grid");
    connect(preferences, &QAction::triggered, this, [=] {
        showEditorSettings(this, renderer, displayMenu, mapDisplay, viewGrid, showGrid);
    });
    auto *displayButton = new QToolButton;
    displayButton->setText("Display"); displayButton->setMenu(displayMenu);
    displayButton->setPopupMode(QToolButton::InstantPopup);
    viewTools->addWidget(displayButton);
    auto viewCommands = [&](QDockWidget *dock, QMenu *display, QList<QAction *> frames) {
        auto *row = commandGroup(viewPage, dock->windowTitle());
        auto *group = row->parentWidget();
        group->setVisible(!dock->isHidden());
        connect(dock, &QDockWidget::visibilityChanged, group, &QWidget::setVisible);
        auto *frameMenu = new QMenu("Frame", root);
        frameMenu->addActions(frames);
        row->addWidget(menuButton("Frame", frameMenu, zoomToSceneIcon()));
        row->addWidget(menuButton("Display", display, viewportIcon(ViewportIcon::Grid)));
    };
    viewCommands(mapDock, mapDisplay, {frameMapSelection, mapScene, mapBounds});
    viewCommands(previewDock, displayMenu, {frame3DSelection, viewScene, viewBounds});
    auto *panelMenu = new QMenu("Panels", root);
    for (auto *panel : panels) panelMenu->addAction(panel->toggleAction());
    commandGroup(viewPage, "Workspace")->addWidget(menuButton("Panels", panelMenu, quad->icon()));
    previewColumn->setContentsMargins(0,0,0,0);
    previewColumn->addLayout(grid,1);
    grid->setContentsMargins(0,0,0,0);
    grid->addWidget(preview,0,0,1,2);
    contextMap = makeContextTool(layoutView);
    context3D = makeContextTool(preview);
    canvasOverlays(layoutView, contextMap, mapTools);
    canvasOverlays(preview, context3D, viewTools);
    const QStringList names{"Top", "Left", "Front", "3D"};
    QLabel *freeLabel = nullptr;
    for (int i = 0; i < 4; ++i) {
        auto *view = sceneViews[i];
        view->setAccessibleName(names[i] + " view");
        auto *label = new QLabel(names[i], view);
        label->setAttribute(Qt::WA_TransparentForMouseEvents);
        label->setObjectName("ViewLabel");
        label->adjustSize();
        label->move(6, 6);
        if (view == preview) {
            freeLabel = label;
            static_cast<QGridLayout *>(view->layout())->addWidget(label, 2, 0, Qt::AlignLeft | Qt::AlignBottom);
            label->hide();
        } else {
            grid->addWidget(view, i / 2, i % 2);
            view->hide();
        }
    }
    connect(quad, &QAction::toggled, this, [=](bool enabled) {
        grid->removeWidget(preview);
        if (enabled) {
            grid->addWidget(preview, 1, 1);
            restoreMapAfterQuad = !mapDock->isHidden() && !mapDock->isFloating() && !previewDock->isFloating();
            if (restoreMapAfterQuad) mapDock->hide();
            previewDock->show();
            previewDock->raise();
        } else {
            grid->addWidget(preview, 0, 0, 1, 2);
            if (restoreMapAfterQuad) mapDock->show();
            restoreMapAfterQuad = false;
        }
        grid->setRowStretch(1, enabled ? 1 : 0);
        syncViewChoice();
        freeLabel->setVisible(enabled);
        for (auto *view : sceneViews)
            if (view != preview && view != windowView)
                view->setVisible(enabled);
        grid->activate();
        for (auto *view : sceneViews)
            if (view != preview && view != windowView)
                view->syncFixedPane();
        preview->setFocus();
    });

    connect(viewChoice,&QComboBox::activated,this,&Editor::changeView);
    for (auto *d : {mapDock,previewDock})
        connect(d,&QDockWidget::visibilityChanged,this,[this] { syncViewChoice(); });
    connect(list, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem *item) {
        if (list->row(item)==selected+1 && eventButton->isEnabled()) openNodes();
    });
    connect(list, &QListWidget::itemSelectionChanged, this, [this] {
        QSet<int> rows;
        for (const auto *item : list->selectedItems()) {
            const int index = list->row(item) - 1;
            if (index >= 0 && scene.objects.at(index).selectable()) rows.insert(index);
        }
        if (rows.isEmpty()) {
            select(list->item(0)->isSelected() ? -1 : -2);
        } else {
            const int current = list->currentRow() - 1;
            selection = rows;
            showSelection(rows.contains(current) ? current : *std::max_element(rows.begin(), rows.end()));
        }
    });
    connect(addToScene, &QPushButton::clicked, this, [this] {
        if (assets->currentItem() && libraryTarget)
            placeAsset(assets->currentKey(), *libraryTarget);
    });
    connect(remove, &QPushButton::clicked, this, [this] {
        if (selected < 0)
            return;
        layoutView->cancelDrag();
        const bool removingLand=std::any_of(selection.cbegin(),selection.cend(),[&](int i){return bool(scene.objects.at(i).terrain);});
        if (removingLand && QMessageBox::question(this,"Remove Terrain",
            "Remove the selected objects, including terrain? Grounded props will resnap. Library assets are kept.",
            QMessageBox::Yes|QMessageBox::Cancel,QMessageBox::Cancel)!=QMessageBox::Yes) return;
        const Scene previous=scene;
        beforeEdit("delete selection");
        auto indices = selection.values();
        std::sort(indices.begin(), indices.end(), std::greater<int>());
        for (int i : indices) scene.objects.removeAt(i);
        if (removingLand) resnap(previous);
        selected = std::min(selected, int(scene.objects.size()) - 1);
        refreshList();
        edit(true);
    });
    layoutView->select = [this](int index) {
        if (selection.contains(index)) showSelection(index);
        else select(index);
    };
    layoutView->assetMenu = [this](int index, QPoint global) { showPie(index,global,layoutView); };
    layoutView->move = [this](QPointF p) {
        if (selected == -1) {
            if (p.x() != scene.spawn.x()) p.setX(snapped(p.x()));
            if (p.y() != scene.spawn.y()) p.setY(snapped(p.y()));
            if (p == scene.spawn) return;
            beforeEdit("move player start", true);
            scene.spawn = p;
            select(-1);
            edit();
        } else if (selected >= 0) {
            moveSelection(selected, p, scene.objects[selected].height);
        }
    };
    layoutView->gizmo.apply = [this](int index, const Object &updated) {
        if (index==-1) {
            if (selected!=-1 || scene.heading==updated.angle) return;
            beforeEdit("rotate player start",true);
            scene.heading=updated.angle;
            showSelection(-1);
            edit();
            return;
        }
        if (updated.position != scene.objects[index].position || updated.height != scene.objects[index].height)
            moveSelection(index, updated.position, updated.height);
        else
            applyTransform(index, updated);
    };
    setupSelection(layoutView);
    auto *frameMap = new QShortcut(QKeySequence(Qt::Key_F), layoutView);
    frameMap->setContext(Qt::WidgetShortcut);
    connect(frameMap, &QShortcut::activated, layoutView, &LayoutView::frameSelection);
    for (auto *view : sceneViews) setupPreview(view);
    auto positionField = [this](QDoubleSpinBox *field) {
        connect(field, &QDoubleSpinBox::valueChanged, this, [this, field](double value) {
            if (selected == -2) return;
            QPointF target = selected == -1 ? scene.spawn : scene.objects.at(selected).position;
            if (field == x) target.setX(value);
            if (field == z) target.setY(value);
            if (selected == -1) {
                beforeEdit("move player start");
                scene.spawn = target;
                if (field == y) scene.eyeHeight = value;
                edit();
            } else {
                const double height = field == y ? value : scene.objects.at(selected).height;
                moveSelection(selected, target, height, false);
            }
        });
    };
    positionField(x);
    positionField(y);
    positionField(z);
    connect(rotationX, &QDoubleSpinBox::valueChanged, this, [this](double v) {
        beforeEdit("edit transform");
        scene.objects[selected].rotationX = v;
        edit();
    });
    connect(rotationZ, &QDoubleSpinBox::valueChanged, this, [this](double v) {
        beforeEdit("edit transform");
        scene.objects[selected].rotationZ = v;
        edit();
    });
    connect(angle, &QDoubleSpinBox::valueChanged, this, [this](double v) {
        beforeEdit("edit transform");
        const Scene old=scene;
        (selected < 0 ? scene.heading : scene.objects[selected].angle) = v;
        const bool terrain=selected>=0 && scene.objects.at(selected).terrain;
        if (terrain) resnap(old);
        edit(terrain);
    });
    for (int axis = 0; axis < 3; ++axis)
        connect(scale[axis], &QDoubleSpinBox::valueChanged, this, [this,axis](double v) {
            beforeEdit("edit transform");
            const Scene old=scene;
            scene.objects[selected].scale[axis] = v;
            const bool terrain=bool(scene.objects.at(selected).terrain);
            if (terrain) resnap(old);
            edit(terrain);
        });
    auto toggle = [this] {
        if (tileWorkspace) {tileWorkspace->togglePlay();return;}
        if (!playView()->isPlaying() && !applyNodes(false)) return;
        changeMode(playView()->isPlaying() ? Preview::Paused : Preview::Playing);
    };
    connect(play, &QToolButton::clicked, this, toggle);
    togglePlayAction = new QAction(this);
    togglePlayAction->setShortcut(Qt::Key_F5);
    addAction(togglePlayAction);
    connect(togglePlayAction, &QAction::triggered, this, toggle);
    connect(stop, &QPushButton::clicked, this, [this] { if (tileWorkspace) tileWorkspace->stop(); else changeMode(Preview::Editing); });
    preview->changed = [this] {
        projection->setText(preview->isPlaying() ? "Game Camera" :
                            preview->isOrthographic() ? "Switch to Perspective" : "Switch to Orthographic");
        projection->setEnabled(!preview->isPlaying());
        const auto &camera = playView()->isPlaying() ? playView()->view() : preview->view();
        if (layoutView->eye != camera.eye || layoutView->heading != camera.heading) {
            layoutView->eye = camera.eye;
            layoutView->heading = camera.heading;
            layoutView->update();
        }
    };
    connect(previewDock, &QDockWidget::visibilityChanged, this, [this](bool visible) {
        if (visible || !preview->isPlaying()) return;
        // Floating or re-docking can hide the panel briefly during reparenting.
        QTimer::singleShot(0, this, [this] {
            if (!previewDock->isVisible() && preview->isPlaying()) changeMode(Preview::Paused);
        });
    });
    setupTerrain();
    resetScene();
    title();
    resize(1320, 700);
    mapDock->hide();
    previewDock->installEventFilter(this);
    mapDock->installEventFilter(this);
    commands->installEventFilter(this);
    const auto defaultLayout = saveState(1);
    viewMenu->addSeparator();
    viewMenu->addAction("Restore Default Layout", this, [this, defaultLayout] {
        quad->setChecked(false);
        restoreState(defaultLayout, 1);
        initializedSplit = false;
        for (auto *panel : panels) panel->resetPanel();
        arrangePanels();
    });
    QSettings settings("PicoGameEngine", "SceneStudio");
    auto restoreWorkspace = [this](const QByteArray &state, bool four, bool restoreMap, bool migratePanels) {
        quad->setChecked(false);
        if (!restoreState(state, 1)) return;
        // Qt can recover the visibility and floating window of each old dock by its saved name.
        if (migratePanels) {
            for (auto *panel : panels) {
                QDockWidget oldDock(this);
                oldDock.setObjectName(panel->objectName());
                if (restoreDockWidget(&oldDock)) {
                    const bool visible = !oldDock.isHidden();
                    const auto geometry = oldDock.isFloating() ? oldDock.saveGeometry() : QByteArray();
                    removeDockWidget(&oldDock);
                    panel->restoreDock(visible, geometry);
                }
            }
        }
        const bool mapHidden=mapDock->isHidden(), previewHidden=previewDock->isHidden();
        quad->setChecked(four);
        mapDock->setHidden(mapHidden); previewDock->setHidden(previewHidden);
        restoreMapAfterQuad=restoreMap;
        syncViewChoice();
    };
    if (settings.contains("workspace/docks")) {
        viewMenu->addAction("Restore Previous Layout",this,[restoreWorkspace,settingsState=settings.value("workspace/docks").toByteArray(),
            four=settings.value("workspace/quad").toBool(),map=settings.value("workspace/restoreMap").toBool()] {
            restoreWorkspace(settingsState,four,map,true);
        });
    }
    for (auto *action : viewMenu->actions())
        if (action != windowPlayAction && action != nodePanel->toggleAction() && action != helpPanel->toggleAction())
            meshCommands << action;
    meshCommands << duplicateAction << deleteAction << toggleSelection;
    for (auto *panel : panels)
        panel->restore(settings.value("panels/" + panel->objectName()).toMap());
    if (settings.contains("canvas/docks"))
        restoreWorkspace(settings.value("canvas/docks").toByteArray(),settings.value("canvas/quad").toBool(),
                         settings.value("canvas/restoreMap").toBool(), !settings.contains("panels/SceneObjects"));
    nodePanel->syncDock();
    helpPanel->syncDock();
    syncViewChoice();
    arrangePanels();
}
void Editor::arrangePanels() {
    if (auto *workspace = findChild<QWidget *>("AssetWorkspace", Qt::FindDirectChildrenOnly);
        workspace && workspace->isVisible()) return;
    // Raising a child changes QObject child order. Preserve the stacking order chosen by the user.
    if (!panels.isEmpty()) {
        auto *browser = panels.first();
        const bool compact = width() <= 1100 && browser->isCanvasOverlay() && libraryPanel->isExpandedOverlay();
        browser->setCompactLibraryOpen(compact);
    }
    const auto stacked = children();
    for (auto *child : stacked) {
        auto *panel = dynamic_cast<CanvasPanel *>(child);
        if (panel && !panel->isWindow() && !panel->isHidden()) {
            panel->fitToCanvas();
            panel->raise();
        }
    }
}

bool Editor::eventFilter(QObject *watched, QEvent *event) {
    // Let Escape dismiss the guide without stopping a tile playtest behind it.
    if (watched==helpPanel && (event->type()==QEvent::ShortcutOverride || event->type()==QEvent::KeyPress)
        && static_cast<QKeyEvent *>(event)->key()==Qt::Key_Escape) {
        event->accept();
        if (event->type()==QEvent::KeyPress) helpPanel->toggleAction()->setChecked(false);
        return true;
    }
    if (event->type() == QEvent::Show || event->type() == QEvent::Hide || event->type() == QEvent::ZOrderChange ||
        ((event->type() == QEvent::Resize || event->type() == QEvent::Move) &&
         (qobject_cast<QToolBar *>(watched) || qobject_cast<QDockWidget *>(watched) || watched == libraryPanel)))
        QTimer::singleShot(0, this, &Editor::arrangePanels);
    return QMainWindow::eventFilter(watched, event);
}

void Editor::resizeEvent(QResizeEvent *event) {
    QMainWindow::resizeEvent(event);
    arrangePanels();
}

void Editor::addSelectionMenus(QMenu *editMenu, QMenu *selectMenu) {
    auto *arrangeMenu = editMenu->addMenu("Arrange");
    visibilityMenu = editMenu->addMenu("Visibility");
    selectMenu->addSeparator();
    for (auto *menu : {arrangeMenu, visibilityMenu}) {
        selectMenu->addMenu(menu);
        meshCommands << menu->menuAction();
    }
    using C = arrangement::Command;
    auto add = [&](QString label, C command) {
        return arrangeMenu->addAction(label, this, [this, command] { arrange(command); });
    };
    alignActions={add("Align X to Active", C::AlignX),add("Align Y to Active", C::AlignY),
                  add("Align Z to Active", C::AlignZ)};
    arrangeMenu->addSeparator();
    distributeActions={add("Distribute along X", C::DistributeX),add("Distribute along Y", C::DistributeY),
                       add("Distribute along Z", C::DistributeZ)};
    arrangeMenu->addSeparator();
    groupTransform=add("Transform Group…", C::Transform);
    connect(arrangeMenu,&QMenu::aboutToShow,this,&Editor::updateArrangeActions);

    auto visibility = [&](QString label, Visibility command) {
        visibilityActions[command]=visibilityMenu->addAction(label,this,[this,command]{setVisibility(command);});
    };
    connect(visibilityMenu,&QMenu::aboutToShow,this,&Editor::updateVisibilityActions);
    visibility("Hide Selection", Visibility::Hide);
    visibility("Isolate Selection", Visibility::Isolate);
    visibility("Show All", Visibility::ShowAll);
    visibilityMenu->addSeparator();
    visibility("Lock Selection", Visibility::Lock);
    visibility("Unlock All", Visibility::UnlockAll);
}

void Editor::updateArrangeActions() {
    const bool group=selection.size()>=2 && allFreeProps();
    groupTransform->setEnabled(group);
    for (auto *action:alignActions) action->setEnabled(group);
    for (auto *action:distributeActions) action->setEnabled(group && selection.size()>=3);
}

void Editor::updateVisibilityActions() {
    for (auto command:{Visibility::Hide,Visibility::Isolate,Visibility::Lock})
        visibilityActions.value(command)->setEnabled(!selection.isEmpty());
    visibilityActions.value(Visibility::ShowAll)->setEnabled(std::any_of(scene.objects.cbegin(),scene.objects.cend(),
        [](const Object &o){return o.editor->hidden;}));
    visibilityActions.value(Visibility::UnlockAll)->setEnabled(std::any_of(scene.objects.cbegin(),scene.objects.cend(),
        [](const Object &o){return o.editor->locked;}));
}

bool Editor::allFreeProps() const {
    return !selection.isEmpty() && std::all_of(selection.begin(), selection.end(), [this](int i) {
        const auto &obj = scene.objects.at(i);
        return !obj.placement && obj.selectable();
    });
}

void Editor::arrange(arrangement::Command command) {
    using C = arrangement::Command;
    const bool distribute = arrangement::distributes(command);
    if (selection.size() < (distribute ? 3 : 2) || !allFreeProps()) return;
    auto draft = scene.objects;
    if (command == C::Transform) {
        QDialog dialog(this);
        dialog.setWindowTitle("Transform Group");
        QFormLayout form(&dialog);
        form.addRow(new QLabel(QString("Rotate and resize %1 props around their average position.").arg(selection.size())));
        const bool canTilt = std::all_of(selection.begin(), selection.end(), [this](int i) {
            return !scene.objects.at(i).terrain && library.constFind(scene.objects.at(i).asset)->billboard.isEmpty();
        });
        auto angleField = [&](const QString &label, bool enabled) {
            auto *box = field(-360, 360, 15);
            box->setSuffix("°");
            box->setEnabled(enabled);
            form.addRow(label, box);
            return box;
        };
        auto *pitch = angleField("Rotation X", canTilt);
        auto *yaw = angleField("Rotation Y", true);
        auto *roll = angleField("Rotation Z", canTilt);
        if (!canTilt) form.addRow(new QLabel("Groups with billboards can rotate only around Y."));
        auto *factor = field(.01, 80., .1);
        factor->setValue(1.);
        form.addRow("Scale factor", factor);
        QDialogButtonBox buttons(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
        form.addRow(&buttons);
        connect(&buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
        connect(&buttons, &QDialogButtonBox::accepted, &dialog, [&] {
            draft = scene.objects;
            const auto error = arrangement::transform(draft, selection, pitch->value(), yaw->value(),
                                                      roll->value(), factor->value());
            if (!error.isEmpty()) QMessageBox::information(&dialog, dialog.windowTitle(), error);
            else dialog.accept();
        });
        if (dialog.exec() != QDialog::Accepted) return;
    } else {
        arrangement::lineUp(draft, selection.values(), selected, command);
    }
    for (int i : selection) if (draft.at(i).terrain && (draft.at(i).height<0 || draft.at(i).height>terrainBaseLimit)) {
        statusBar()->showMessage("Terrain base height must stay between 0 and 16.",4000);
        return;
    }
    const bool changed = std::any_of(selection.begin(), selection.end(), [&](int i) {
        const auto &a = scene.objects.at(i), &b = draft.at(i);
        return a.position != b.position || a.height != b.height || a.angle != b.angle ||
               a.rotationX != b.rotationX || a.rotationZ != b.rotationZ || a.scale != b.scale;
    });
    if (!changed) return;
    beforeEdit(command == C::Transform ? "transform group" : distribute ? "distribute objects" : "align objects");
    const Scene old=scene;
    scene.objects = std::move(draft);
    showSelection(selected);
    if (scene.hasTerrain()) {
        resnap(old,selection);
        edit(true);
    } else for (auto *view : sceneViews) view->updateObjects(selection);
    layoutView->invalidateSurface();
}

void Editor::setVisibility(Visibility command) {
    if (selection.isEmpty() && command != Visibility::ShowAll && command != Visibility::UnlockAll) return;
    layoutView->cancelDrag();
    for (int i = 0; i < scene.objects.size(); ++i) {
        auto &state = *scene.objects.at(i).editor;
        switch (command) {
        case Visibility::Hide: if (selection.contains(i)) state.hidden = true; break;
        case Visibility::Isolate: state.hidden = !selection.contains(i); break;
        case Visibility::ShowAll: state.hidden = false; break;
        case Visibility::Lock: if (selection.contains(i)) state.locked = true; break;
        case Visibility::UnlockAll: state.locked = false; break;
        }
    }
    layoutView->invalidateSurface();
    for (auto *view : sceneViews) {
        view->syncVisibility();
        view->refreshFrame();
    }
    refreshList(selection);
}

void Editor::setupSelection(SelectionView *view) {
    view->addAction(deleteAction);
    view->setAcceptDrops(true);
    view->place = [this](const QString &key, QVector3D point) { return placeAsset(key, point); };
    view->duplicate = [this] { return duplicateSelection(true); };
    view->editingGesture = [this, view](bool active) {
        if (active || gestureView == view) {
            gestureView = active ? view : nullptr;
            gestureRecorded = false;
        }
    };
    view->selectRegion = [this](const QSet<int> &hits, SelectOperation op) { changeSelection(hits, op); };
}

void Editor::setupPreview(Preview *view) {
    view->setShading(editShading);
    setupSelection(view);
    auto *frame = new QShortcut(QKeySequence(Qt::Key_F), view);
    frame->setContext(Qt::WidgetShortcut);
    connect(frame, &QShortcut::activated, view, &Preview::frameSelection);
    view->select = layoutView->select;
    view->moveStart = layoutView->move;
    view->assetMenu = [this,view](int index,QPoint global) { showPie(index,global,view); };
    view->gizmo.apply = layoutView->gizmo.apply;
    view->moveObject = [this](int index, QPointF p, double h) { moveSelection(index, p, h); };
}

void Editor::openPlayWindow() {
    if (!stop->isEnabled() && !applyNodes(false)) return;
    if (tileWorkspace) { tileWorkspace->separatePlay(); return; }
    if (playWindow) {
        if (playWindow->isMinimized()) playWindow->showNormal();
        playWindow->raise();
        playWindow->activateWindow();
        windowView->setFocus();
        return;
    }
    playWindow = new QDialog(this, Qt::Window);
    playWindow->setWindowTitle("Play — Pico Scene Studio");
    playWindow->resize(640, 690);
    auto *column = new QVBoxLayout(playWindow);
    windowView = new Preview(scene, library);
    windowView->setAccessibleName("Game view");
    column->addWidget(windowView, 1);
    auto *controls = new QHBoxLayout;
    windowPause = new QPushButton("Pause");
    auto *end = new QPushButton("Stop");
    windowPause->setAutoDefault(false);
    end->setAutoDefault(false);
    controls->addStretch();
    controls->addWidget(windowPause);
    controls->addWidget(end);
    column->addLayout(controls);
    setupPreview(windowView);
    windowView->setSelectTool(preview->selectTool());
    windowView->gizmo.setTool(preview->gizmo.currentTool());
    windowView->gizmo.angleStep = preview->gizmo.angleStep;
    windowView->resetScene();
    pickedInPlayWindow = false;
    playRecovery = nullptr;
    connect(&history, &QUndoStack::indexChanged, windowView, [this] { playRecovery = nullptr; });
    windowView->setSelected(-2, {});
    windowView->select = [this](int index) {
        if (pickedInPlayWindow && selection.contains(index)) showSelection(index);
        else select(index);
        pickedInPlayWindow = index >= 0;
        windowView->setSelected(selected, selection);
    };
    windowView->selectRegion = [this](const QSet<int> &hits, SelectOperation operation) {
        if (!pickedInPlayWindow && operation == SelectOperation::Subtract) return;
        changeSelection(hits, pickedInPlayWindow ? operation : SelectOperation::Replace);
        pickedInPlayWindow = !selection.isEmpty();
        windowView->setSelected(selected, selection);
    };
    sceneViews.append(windowView);
    connect(windowPause, &QPushButton::clicked, togglePlayAction, &QAction::trigger);
    playWindow->addActions({togglePlayAction, toggleSelection});
    windowView->removeAction(deleteAction);
    for (QAction *command : {deleteAction, duplicateAction, undo, redo}) {
        auto *shortcut = new QShortcut(windowView);
        shortcut->setKeys(command->shortcuts());
        shortcut->setContext(Qt::WidgetShortcut);
        connect(shortcut, &QShortcut::activated, windowView, [this, command] {
            if ((!pickedInPlayWindow && playRecovery != command) || windowView->visiting() || !command->isEnabled())
                return;
            const int prior = history.index();
            command->trigger();
            // The deleted object can no longer be selected. Keep its immediate Undo/Redo available.
            if (prior != history.index()) playRecovery = command == undo ? redo : undo;
        });
    }
    connect(end, &QPushButton::clicked, playWindow, &QDialog::reject);
    connect(playWindow, &QDialog::finished, this, [this] { changeMode(Preview::Editing); });
    connect(new QShortcut(QKeySequence(Qt::Key_Escape), playWindow), &QShortcut::activated,
            playWindow, &QDialog::reject);
    windowView->changed = preview->changed;
    changeMode(Preview::Playing);
    if (windowView && windowView->isPlaying()) {
        playWindow->show();
        playWindow->activateWindow();
        windowView->setFocus();
    }
}

void Editor::releasePlayWindow() {
    if (!playWindow) return;
    sceneViews.removeOne(windowView);
    if (gestureView == windowView) gestureView = nullptr;
    windowView->endSession();
    playWindow->hide();
    playWindow->deleteLater();
    playWindow = nullptr;
    windowView = nullptr;
    windowPause = nullptr;
}

void Editor::openAsset(QString key, int instance, AssetTool tool) {
    if (tileWorkspace || !applyNodes()) return;
    if (playView()->isPlaying() || playView()->isPaused()) changeMode(Preview::Editing);
    if (instance >= 0 && scene.arena && key == "humanoid") instance = -1;
    if (key=="terrain" || library.value(key).terrain) {
        if (scene.arena || tool==AssetTool::Blender) return;
        if (instance<0) {
            if (!placeAsset(key,libraryTarget.value_or(QVector3D()))) return;
            instance=selected;
        }
        select(instance);
        showTerrain();
        return;
    }
    author::Workspace workspace(this, library, key, instance);
    if (tool == AssetTool::Generate) QTimer::singleShot(0, &workspace, &author::Workspace::startGenerator);
    if (tool == AssetTool::Blender) QTimer::singleShot(0, &workspace, &author::Workspace::editInBlender);
    const auto saved = workspace.run(library);
    arrangePanels();
    if (saved.isEmpty()) {
        refreshAssets();
        return;
    }
    refreshAssets(saved);
    if (workspace.scope == author::LibraryOnly || instance < 0 || saved == key) {
        if (libraryPanel->isHidden()) openLibrary();
        else libraryPanel->open();
        return;
    }
    beforeEdit("edit asset");
    for (int i = 0; i < scene.objects.size(); ++i) {
        auto &object = scene.objects[i];
        if (object.asset == key && !object.placement && !object.editor->locked &&
            (i == instance || workspace.scope == author::All))
            object.asset = saved;
    }
    refreshList(selection);
    edit(true);
}

void Editor::importFiles(const QStringList &files) {
    if (files.isEmpty())
        return;
    QStringList errors, warnings;
    const auto keys = importAssets(files, library, errors, &warnings);
    qInfo() << "Asset import:" << files.size() << "files," << keys.size() << "assets,"
            << errors.size() << "errors," << warnings.size() << "warnings";
    if (!keys.isEmpty()) {
        refreshAssets(keys.first());
        statusBar()->showMessage(QString("%1 asset(s) available in the library").arg(keys.size()), 4000);
    }
    errors.append(warnings);
    if (!errors.isEmpty())
        QMessageBox::warning(this, "Asset import", errors.join("\n"));
}
void Editor::changeView(int i) {
    const bool enteringSplit = i == 2 && (mapDock->isHidden() || previewDock->isHidden() || quad->isChecked());
    quad->setChecked(i==3);
    if (i != 3) mapDock->setVisible(i == 1 || i == 2);
    previewDock->setVisible(i!=1);
    if (enteringSplit && !initializedSplit && !mapDock->isFloating() && !previewDock->isFloating()) {
        initializedSplit = true;
        const int half = (mapDock->width() + previewDock->width()) / 2;
        resizeDocks({mapDock, previewDock}, {half, half}, Qt::Horizontal);
    }
    (i==1 ? static_cast<QWidget*>(layoutView) : static_cast<QWidget*>(preview))->setFocus();
    syncViewChoice();
}

void Editor::syncViewChoice() {
    const bool map = !mapDock->isHidden(), mesh = !previewDock->isHidden();
    int index = -1;
    if (mesh) index = quad->isChecked() ? 3 : (map ? 2 : 0);
    else if (map) index = 1;
    const QSignalBlocker guard(viewChoice);
    viewChoice->setCurrentIndex(index);
}

QToolButton *Editor::makeContextTool(QWidget *view) {
    auto *button=new QToolButton(view);
    button->setObjectName("CanvasContext");
    button->setToolTip("Edit exact values, properties and events for the selection");
    connect(button,&QToolButton::clicked,this,[this,button] {
        QMenu menu(button);
        if (layoutView->selectTool() != SelectTool::Pointer) {
            menu.addAction("Return to " + lastTransformTool->text(), lastTransformTool, &QPushButton::click);
            menu.exec(button->mapToGlobal(QPoint(0,button->height())));
            return;
        }
        if (selected < -1) return;
        const bool grid=selected>=0 && scene.objects[selected].placement.has_value();
        if (grid) menu.addAction(editGrid);
        else {
            auto *panel = new QWidget;
            auto *form = new QFormLayout(panel);
            const auto tool=preview->gizmo.currentTool();
            const auto fields=tool==TransformTool::Move || (selected<0 && tool!=TransformTool::Rotate)
                ? std::array<QDoubleSpinBox*,3>{x,y,z}
                : tool==TransformTool::Rotate ? std::array<QDoubleSpinBox*,3>{rotationX,angle,rotationZ} : scale;
            for (int i=0;i<3;++i) {
                auto *source=fields[i];
                if (selected==-1 && tool==TransformTool::Rotate && source!=angle) continue;
                auto *input=field(source->minimum(),source->maximum(),source->singleStep());
                input->setValue(source->value()); input->setEnabled(source->isEnabled());
                form->addRow(source==angle ? "Rotation Y" : QStringLiteral("XYZ").mid(i,1),input);
                connect(input,&QDoubleSpinBox::valueChanged,source,&QDoubleSpinBox::setValue);
            }
            auto *values=new QWidgetAction(&menu);
            values->setDefaultWidget(panel); menu.addAction(values);
            if (eventButton->isEnabled()) {
                menu.addAction("Nodes",this,&Editor::openNodes);
                menu.addAction(eventButton->text(),this,&Editor::editEvent);
            }
        }
        menu.addAction("Show Transform panel",this,[this]{ inspectorPanel->open(); });
        menu.exec(button->mapToGlobal(QPoint(0,button->height())));
    });
    return button;
}

void Editor::updateContextTools() {
    for (auto *button : {contextMap, context3D}) {
        const bool selecting = layoutView->selectTool() != SelectTool::Pointer;
        button->setVisible((selecting || selected >= -1) && (button != context3D || !preview->isPlaying()));
        if (selecting) {
            button->setText(lastSelectionTool->text() + (selection.isEmpty() ? QString() :
                            QString("  ·  %1 selected").arg(selection.size())));
            button->setToolTip(lastSelectionTool->toolTip());
            continue;
        }
        button->setToolTip("Edit exact values, properties and events for the selection");
        if (selected < -1) continue;
        QString tool = preview->gizmo.currentTool()==TransformTool::Rotate ? "Rotate" : "Position", item = "Player start";
        if (selected >= 0) {
            const auto &active = scene.objects[selected];
            tool = active.placement ? "Placement" : lastTransformTool->text();
            item = library.constFind(active.asset)->name;
            if (selection.size() > 1 && !active.placement && preview->gizmo.currentTool() == TransformTool::Move)
                item = QString("%1 selected").arg(selection.size());
        }
        button->setText(tool + "  ·  " + button->fontMetrics().elidedText(item, Qt::ElideRight, 140) + "  ▾");
    }
}

void Editor::showPie(int index, QPoint global, SelectionView *view) {
    auto *camera = dynamic_cast<Preview *>(view);
    if (camera && camera->visiting()) return;

    using C = PieCommand;
    QMenu commands;
    QHash<C, QAction *> actions;
    // Both views report -1 for Player start and -2 for empty space.
    if (index>=-1) {
        if (view==windowView) windowView->select(index);
        else if (selection.contains(index)) showSelection(index);
        else select(index);
    }
    const auto context = index==-2 ? PieContext::Canvas : index==-1 ? PieContext::Start :
        selection.size()>1 ? PieContext::Multiple :
        scene.objects[index].placement ? PieContext::Placement : PieContext::Object;
    const bool canFrame = !camera || !camera->isPlaying();
    auto *frame = commands.addAction("Frame", view, [this,camera] {
        if (camera) camera->frameSelection();
        else layoutView->frameSelection();
    });
    frame->setEnabled(canFrame && (camera ? camera->hasFrameSelection() : selected != -2));
    actions[C::Frame] = frame;
    if (context!=PieContext::Canvas) {
        actions[C::Properties] = commands.addAction("Properties", this, [this] { inspectorPanel->open(); });
        const std::array tools{C::Move, C::Rotate, C::Scale};
        for (size_t i = 0; i < tools.size(); ++i) {
            auto *button = gizmoButtons.at(i);
            actions[tools[i]] = commands.addAction(button->text(), view, [view,button] {
                button->click();
                view->setFocus();
            });
        }
    }
    if (context==PieContext::Start) {
        actions[C::ResetDirection]=commands.addAction("Reset Direction",this,[this]{angle->setValue(0);});
    } else if (index>=0) {
        actions[C::Duplicate] = duplicateAction;
        updateVisibilityActions();
        actions[C::Hide]=visibilityActions.value(Visibility::Hide);
        actions[C::Lock]=visibilityActions.value(Visibility::Lock);
        actions[C::Isolate]=visibilityActions.value(Visibility::Isolate);
        if (context==PieContext::Multiple) {
            updateArrangeActions();
            actions[C::Move]->setEnabled(!scene.objects[index].placement);
            actions[C::TransformGroup]=groupTransform;
            auto axes=[&](C cmd,const QList<QAction *> &choices) {
                actions[cmd]=commands.addAction("Axis",this,[this,global,choices]{
                    QMenu menu(this);
                    menu.addActions(choices);
                    menu.exec(global);
                });
                actions[cmd]->setEnabled(choices.first()->isEnabled());
            };
            axes(C::Align,alignActions);
            axes(C::Distribute,distributeActions);
        } else if (context == PieContext::Placement) {
            actions[C::Placement] = editGrid;
        } else {
            actions[C::Nodes] = commands.addAction("Nodes", this, &Editor::openNodes);
            actions[C::EditAsset] = commands.addAction(scene.objects[index].terrain ? "Terrain Editor…" : "Edit Asset…", this, [this,index] {
                openAsset(scene.objects[index].asset, index);
            });
            actions[C::Nodes]->setEnabled(eventButton->isEnabled());
            actions[C::EditEvent] = commands.addAction("Edit event…", eventButton, &QPushButton::click);
            actions[C::EditEvent]->setEnabled(eventButton->isEnabled());
            actions[C::ResetRotation] = commands.addAction("Reset rotation", this, [this] { resetTransform(ResetPart::Rotation); });
        }
        actions[C::Remove] = deleteAction;
        actions[C::More] = commands.addAction("More…", this, [this,index,global] { showAssetMenu(index,global); });
    } else {
        // Resolve the original click before the wheel opens or a dock resizes the view.
        const auto ground = view->groundAt(view->mapFromGlobal(global));
        actions[C::AddAsset] = commands.addAction("Add Asset", this, [this, ground] {
            openLibrary(ground);
        });
        actions[C::FrameScene] = commands.addAction("Frame Scene", view, [this,camera] {
            if (camera) camera->frameScene();
            else layoutView->frameContents();
        });
        actions[C::FrameScene]->setEnabled(canFrame);
        actions[C::Quad] = quad;
        actions[C::More] = commands.addAction("More…", this, [this,frame,global] {
            QMenu menu(this);
            menu.addAction(libraryPanel->toggleAction());
            menu.addAction(frame);
            menu.addMenu(visibilityMenu);
            menu.addAction(quad);
            menu.exec(global);
        });
        actions[C::Select] = commands.addAction(lastSelectionTool->text(), lastSelectionTool, &QPushButton::click);
        actions[C::SceneNodes]=commands.addAction("Scene Nodes",this,[this]{
            nodeEditor->showSceneRules();
            nodePanel->open();
            nodeEditor->setFocus();
        });
        actions[C::View]=commands.addAction("View",this,[this,global]{
            QMenu menu(this);
            for (int i=0;i<viewChoice->count();++i) {
                auto *action=menu.addAction(viewChoice->itemText(i),this,[this,i]{changeView(i);});
                action->setCheckable(true);
                action->setChecked(i==viewChoice->currentIndex());
            }
            menu.exec(global);
        });
        updateVisibilityActions();
        actions[C::ShowAll]=visibilityActions.value(Visibility::ShowAll);
        actions[C::UnlockAll]=visibilityActions.value(Visibility::UnlockAll);
    }
    showPieMenu(view, global, context, actions, index >= 0 ? selection.size() : 1);
}

void Editor::showAssetMenu(int index, QPoint global) {
    if (selection.contains(index)) showSelection(index);
    else select(index);
    QMenu menu(this);
    if (selection.size() > 1) {
        auto *duplicate = menu.addAction(QString("Duplicate %1 objects").arg(selection.size()), duplicateAction, &QAction::trigger);
        duplicate->setEnabled(duplicateAction->isEnabled());
        menu.addMenu(visibilityMenu);
        menu.addAction(remove->text(), remove, &QPushButton::click);
        menu.exec(global);
        return;
    }
    if (scene.objects[index].placement) {
        menu.addAction(editGrid);
        menu.addAction("Remove", remove, &QPushButton::click);
        menu.exec(global);
        return;
    }
    auto *transform = menu.addAction("Edit transform…");
    const bool terrain=bool(scene.objects[index].terrain);
    menu.addAction(terrain ? "Terrain Editor…" : "Edit Asset…",this,[this,index]{openAsset(scene.objects[index].asset,index);});
    if (terrain) menu.addAction("Save Terrain to Library…",terrainPanel,&TerrainPanel::promptSave);
    menu.addAction("Nodes",this,&Editor::openNodes)->setEnabled(eventButton->isEnabled());
    menu.addAction(eventButton->text(),this,&Editor::editEvent)->setEnabled(eventButton->isEnabled());
    menu.addMenu(resetMenu);
    menu.addMenu(visibilityMenu);
    auto *replace = menu.addMenu("Replace sprite");
    replace->menuAction()->setVisible(!terrain);
    for (const QString &asset : library.keys()) {
        if (terrain || asset=="terrain" || library.constFind(asset)->terrain || assets->removed.contains(asset)) continue;
        auto *action = replace->addAction(library.constFind(asset)->name);
        action->setData(asset);
        action->setCheckable(true);
        action->setChecked(asset == scene.objects[index].asset);
    }
    menu.addSeparator();
    menu.addAction(duplicateAction);
    auto *erase = menu.addAction("Remove");
    auto *choice = menu.exec(global);
    if (!choice)
        return;
    if (choice == transform) {
        editTransform(index);
    } else if (choice == erase) {
        remove->click();
    } else if (choice->data().isValid() &&
               choice->data().toString() != scene.objects[index].asset) {
        if (choice->data().toString()=="humanoid" && !canAddRivals(1)) return;
        beforeEdit("replace asset");
        scene.objects[index].asset = choice->data().toString();
        refreshList();
        edit(true);
    }
}
// Grid roads already supply their own elevation. Leave the underlying cells
// level at their banks and at building lots, including the shared corner samples.
static void gradeCity(Terrain &t, const Object &surface, const QVector<Object> &objects) {
    if (!t.active() || surface.height>0) return;
    const auto inverse=surface.terrainTransform().inverted();
    bool changed=false;
    for (const auto &obj : objects) {
        if (!obj.placement) continue;
        const auto &p=*obj.placement;
        double edge=p.kind==pico_studio::GridKind::Road && roadShape(p)==pico_studio::RoadShape::Hill ? 18 : 6.5;
        double w=p.index ? 42 : edge, d=p.index ? edge : 42;
        if (p.kind==pico_studio::GridKind::Lot) {
            w=obj.scale[int(obj.angle)%180 ? 2 : 0]*.5;
            d=obj.scale[int(obj.angle)%180 ? 0 : 2]*.5;
        }
        auto corner=[&](double v,double extent,bool upper) {
            double sample=(v/extent+.5)*t.cells;
            return qBound(0,upper ? qCeil(sample) : qFloor(sample),t.cells);
        };
        const auto bounds=inverse.mapRect(QRectF(obj.position-QPointF(w,d),QSizeF(2*w,2*d)));
        int x0=corner(bounds.left(),t.width,false), x1=corner(bounds.right(),t.width,true);
        int z0=corner(bounds.top(),t.depth,false), z1=corner(bounds.bottom(),t.depth,true);
        for (int j=z0;j<=z1;++j) for (int i=x0;i<=x1;++i) {
            auto &h=t.heights[t.index(i,j)];
            if (h) { h=0; changed=true; }
        }
    }
    if (changed) t.rebuild();
}

static void followGround(Object &o, const Scene &old, const Scene &room, QPointF previous) {
    if (!o.terrain && !o.placement && !o.editor->locked && std::abs(o.height-old.ground(previous))<.001)
        o.height=room.ground(o.position);
}

void Editor::resnap(const Scene &previous, const QSet<int> &skip) {
    for (int i=0;i<scene.objects.size();++i) {
        if (skip.contains(i)) continue;
        auto &o=scene.objects[i];
        followGround(o,previous,scene,o.position);
    }
}

void Editor::showTerrain() {
    terrainPanel->sync(selected);
    terrainPanel->show();
    terrainPanel->raise();
    if (!terrainPanel->isFloating()) resizeDocks({terrainPanel},{300},Qt::Horizontal);
}

void Editor::setupTerrain() {
    terrainPanel = new TerrainPanel(this,scene,library);
    splitDockWidget(previewDock,terrainPanel,Qt::Horizontal);
    terrainPanel->setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);
    terrainPanel->hide();
    terrainPanel->watch(layoutView);
    for (auto *view : sceneViews) terrainPanel->watch(view);
    terrainPanel->select = [this](int i) { select(i); };
    terrainPanel->saveAsset = [this](QString name) {
        const int i=terrainPanel->current();
        if (i<0) return;
        Asset asset;
        asset.name=name;
        asset.terrain=scene.objects.at(i).terrain;
        const auto key=asset.key();
        const bool fresh=!library.contains(key);
        QString error;
        if (!storeAsset(asset,library,error)) {
            QMessageBox::warning(this,"Save Terrain to Library",error);
            return;
        }
        if (fresh) assets->categories.assign(key,"Terrain");
        if (scene.objects.at(i).asset!=key) {
            beforeEdit("save terrain instance");
            scene.objects[i].asset=key;
            scene.objects[i].terrain=library.value(key).terrain;
            refreshList(selection);
        }
        refreshAssets(key);
        libraryPanel->open();
        statusBar()->showMessage("Saved a reusable terrain. Placed copies can be sculpted independently.",5000);
    };
    terrainPanel->add = [this](Terrain next) {
        if (scene.arena || scene.tiles || scene.objects.size()>=objectLimit) {
            statusBar()->showMessage("Choose a 3D room with room for another object.",4000);
            return;
        }
        const Scene previous=scene;
        beforeEdit("generate terrain");
        Object object{"terrain"};
        gradeCity(next,object,scene.objects);
        object.terrain=std::make_shared<Terrain>(std::move(next));
        selected=scene.objects.size();
        scene.objects.append(object);
        resnap(previous);
        refreshList();
        edit(true);
        layoutView->frameContents();
        for (auto *view : sceneViews) if (view->isVisible()) view->frameScene();
    };
    terrainPanel->replace = [this](Terrain next,bool stroke,bool frame) {
        const int index=terrainPanel->current();
        if (index<0) return;
        if (!next.active()) {
            select(index);
            remove->click();
            return;
        }
        const Scene previous=scene;
        gradeCity(next,scene.objects.at(index),scene.objects);
        beforeEdit(stroke ? "sculpt terrain" : "regenerate terrain",stroke);
        scene.objects[index].terrain=std::make_shared<Terrain>(std::move(next));
        resnap(previous);
        if (!stroke) {
            selected=index;
            refreshList();
            edit(true);
        } else {
            QSet<int> moved{index};
            for (int i=0;i<scene.objects.size();++i)
                if (scene.objects.at(i).height!=previous.objects.at(i).height) moved.insert(i);
            layoutView->invalidateSurface();
            for (auto *view : sceneViews) view->updateObjects(moved);
        }
        if (frame) {
            layoutView->frameContents();
            for (auto *view : sceneViews) if (view->isVisible()) view->frameScene();
        }
    };
    terrainPanel->snap = [this](bool align) {
        QSet<int> props;
        for (int i : selection) {
            const auto &obj=scene.objects.at(i);
            if (!obj.terrain && !obj.placement && obj.selectable()) props.insert(i);
        }
        if (props.isEmpty()) {
            statusBar()->showMessage("Select one or more unlocked free props.",4000);
            return;
        }
        beforeEdit(align ? "align to slope" : "snap to terrain");
        for (int i : props) {
            auto &obj=scene.objects[i];
            obj.height=scene.ground(obj.position);
            if (align && library.constFind(obj.asset)->billboard.isEmpty()) {
                auto tilt=QQuaternion::rotationTo({0,1,0},scene.normal(obj.position));
                obj.setOrientation(tilt*QQuaternion::fromAxisAndAngle(0,1,0,-obj.angle));
            }
        }
        showSelection(selected);
        edit(true);
    };
    terrainPanel->bake = [this](int col,int row,QString name) {
        const int index=terrainPanel->current();
        if (index<0) return;
        const auto surface=scene.objects.at(index);
        const auto &land=*surface.terrain;
        const int across=land.cells/Terrain::chunkCells;
        if (!land.active() || col>=across || row>=across) return;
        Asset section;
        section.faces=land.chunks[row*across+col];
        auto doc=author::Document::fromAsset(section);
        QVector3D center(((col+.5)/across-.5)*land.width,0,((row+.5)/across-.5)*land.depth);
        for (auto &face : doc.mesh) for (auto &v : face.v) v.p-=center;
        try {
            auto asset=doc.compile(name,false);
            QString error;
            bool fresh=!library.contains(asset.key());
            if (!storeAsset(asset,library,error)) throw error;
            if (fresh) assets->categories.assign(asset.key(),"Terrain");
            refreshAssets(asset.key());
            libraryPanel->open();
            statusBar()->showMessage("Saved a static terrain mesh. The walkable surface stays in the scene.",5000);
        } catch (const QString &error) {
            QMessageBox::warning(this,"Bake Chunk to Library",error);
        }
    };
    terrainPanel->scatter = [this](bool category,int seed,int count,double low,double high,double slope) {
        const int index=terrainPanel->current();
        if (index<0) return;
        const auto surface=scene.objects.at(index);
        const auto &land=*surface.terrain;
        QStringList pool;
        const auto key=assets->currentKey(), group=assets->categories.get(key);
        for (auto it=library.cbegin();it!=library.cend();++it) {
            if (it.key()=="terrain" || it->terrain || assets->removed.contains(it.key()) || it->roadSurface() || it->blankBillboard) continue;
            if (category ? !group.isEmpty() && assets->categories.get(it.key())==group : it.key()==key)
                pool.append(it.key());
        }
        if (pool.isEmpty() || low>high) {
            statusBar()->showMessage(low>high ? "Min height exceeds Max height." : "Choose a library asset with a valid source category.",5000);
            return;
        }
        QRandomGenerator random(seed);
        QSet<int> placed;
        const double minUp=std::cos(qDegreesToRadians(slope));
        for (int attempt=0;attempt<count*30 && placed.size()<count && scene.objects.size()<objectLimit;++attempt) {
            double u=random.generateDouble(), v=random.generateDouble();
            QPointF local((u-.5)*land.width,(v-.5)*land.depth);
            QPointF p=surface.terrainTransform().map(local);
            double h=surface.height+land.height(local)*surface.scale[1];
            if (std::abs(p.x())>worldRadius || std::abs(p.y())>worldRadius || scene.ground(p)>h+.001) continue;
            auto color=land.paint[int(v*land.cells)*land.cells+int(u*land.cells)];
            if (color==5 || (!color && land.water && h==surface.height) || h<low || h>high ||
                scene.normal(p).y()<minUp || QLineF(p,scene.spawn).length()<2) continue;
            if (std::any_of(scene.objects.cbegin(),scene.objects.cend(),[&](const Object &obj) {
                    return !obj.terrain && QLineF(p,obj.position).length()<1.5;
                })) continue;
            Object obj{pool.at(random.bounded(int(pool.size()))),p};
            obj.angle=random.generateDouble()*360;
            obj.height=h;
            if (placed.isEmpty()) beforeEdit("scatter terrain assets");
            placed.insert(scene.objects.size());
            scene.objects.append(obj);
        }
        if (!placed.isEmpty()) {
            selected=scene.objects.size()-1;
            refreshList(placed);
            edit(true);
        }
        statusBar()->showMessage(QString("Placed %1 of %2 props.").arg(placed.size()).arg(count),5000);
    };
}

void Editor::beforeEdit(const QString &label, bool gesture) {
    if (gesture && gestureView && gestureRecorded) return;
    gestureRecorded = gesture && gestureView;
    history.push(new SceneEdit(label, [this, saved = scene, active = selected, items = selection]() mutable {
        std::swap(scene, saved);
        terrainPanel->sync();
        nodeEditor->sync();
        std::swap(selected, active);
        std::swap(selection, items);
        gestureView = nullptr;
        gestureRecorded = false;
        layoutView->cancelDrag();
        groundShadows->setChecked(scene.shadows);
        if (tileWorkspace) tileWorkspace->refresh();
        else { edit(true); refreshList(selection); }
    }));
}

bool Editor::canAddRivals(int count) {
    if (!scene.arena || !count) return true;
    const auto existing=std::count_if(scene.objects.cbegin(),scene.objects.cend(),
                                     [](const Object &o){return o.asset=="humanoid";});
    if (existing+count<=5) return true;
    statusBar()->showMessage("An arena supports up to five humanoid opponents.",4000);
    return false;
}

bool Editor::placeAsset(const QString &key, QVector3D point) {
    if (key=="humanoid" && !canAddRivals(1)) return false;
    if (key=="terrain" || !library.contains(key) || assets->removed.contains(key)) return false;
    const auto land=library.constFind(key)->terrain;
    if (land && (scene.arena || scene.tiles)) {
        statusBar()->showMessage("Place terrain in a 3D room.",4000);
        return false;
    }
    if (scene.objects.size() >= objectLimit) {
        statusBar()->showMessage("Scene object limit reached", 3000);
        return false;
    }
    setLibraryTarget();
    const Scene previous=scene;
    beforeEdit("place asset");
    Object object{key, {std::clamp(snapped(point.x()), -double(worldRadius), double(worldRadius)),
                        std::clamp(snapped(point.z()), -double(worldRadius), double(worldRadius))}};
    object.height = std::clamp(snapped(point.y()), -double(heightLimit), double(heightLimit));
    if (land) {
        object.terrain=land;
        object.height=0;
    } else if (scene.hasTerrain() && point.y()>=-.001 && point.y() <= scene.ground({point.x(),point.z()})+.001)
        object.height=scene.ground(object.position);
    scene.objects.append(object);
    if (land) resnap(previous);
    selected = scene.objects.size() - 1;
    refreshList();
    edit(true);
    return true;
}

int Editor::duplicateSelection(bool dragging) {
    if (!duplicateAction->isEnabled()) {
        statusBar()->showMessage("Copy free objects within the scene object limit.", 3000);
        return -1;
    }
    if (scene.arena && !canAddRivals(std::count_if(selection.cbegin(),selection.cend(),
                [&](int i){return scene.objects.at(i).asset=="humanoid";}))) return -1;
    const Scene previous=scene;
    beforeEdit("duplicate selection", dragging);
    auto indices = selection.values();
    std::sort(indices.begin(), indices.end());
    double offset = snapStep ? snapStep : 1.;
    if (dragging) offset = 0.;
    if (std::any_of(indices.begin(), indices.end(), [&](int i) {
            return scene.objects.at(i).position.x() + offset > worldRadius;
        })) offset = -offset;
    for (int i : indices)
        offset = std::clamp(offset, -worldRadius - scene.objects.at(i).position.x(),
                            worldRadius - scene.objects.at(i).position.x());
    QSet<int> copies;
    const int original = selected;
    for (int i : indices) {
        Object copy = scene.objects.at(i);
        copy.editor = std::make_shared<Object::EditorState>();
        if (!copy.event.id.isEmpty()) copy.event.id=QUuid::createUuid().toString(QUuid::WithoutBraces);
        copy.position.rx() += offset;
        if (previous.hasTerrain()) followGround(copy,previous,scene,previous.objects.at(i).position);
        if (i == original) selected = scene.objects.size();
        copies.insert(scene.objects.size());
        scene.objects.append(copy);
    }
    if (std::any_of(indices.cbegin(),indices.cend(),[&](int i){return bool(previous.objects[i].terrain);})) resnap(previous,copies);
    refreshList(std::move(copies));
    edit(true);
    return selected;
}

void Editor::applyTransform(int index, const Object &updated) {
    if (index != selected || index < 0 || index >= scene.objects.size())
        return;
    auto &object = scene.objects[index];
    if (object.position == updated.position && object.angle == updated.angle &&
        object.rotationX == updated.rotationX && object.rotationZ == updated.rotationZ &&
        object.height == updated.height && object.scale == updated.scale)
        return;
    if (object.terrain && (updated.rotationX || updated.rotationZ || updated.height<0 || updated.height>terrainBaseLimit)) return;
    const Scene old=scene;
    beforeEdit("transform object", true);
    auto previous = object.position;
    bool horizontal = object.height==updated.height;
    scene.objects[index] = updated;
    if (updated.terrain) resnap(old);
    else if (horizontal && scene.hasTerrain()) followGround(scene.objects[index],old,scene,previous);
    showSelection(index);
    edit(bool(updated.terrain));
}

void Editor::resetTransform(ResetPart part) {
    if (selected < 0 || selected >= scene.objects.size())
        return;
    Object updated = scene.objects[selected];
    if (part == ResetPart::Position || part == ResetPart::All) {
        updated.position = {};
        updated.height = 0;
    }
    if (part == ResetPart::Rotation || part == ResetPart::All)
        updated.rotationX = updated.angle = updated.rotationZ = 0;
    if (part == ResetPart::Scale || part == ResetPart::All)
        updated.scale = {1, 1, 1};
    applyTransform(selected, updated);
}

void Editor::editTransform(int index) {
    QDialog dialog(this);
    dialog.setWindowTitle("Edit transform · " + library.constFind(scene.objects[index].asset)->name);
    auto *form = new QFormLayout(&dialog);
    auto addField = [&](const QString &name, const QDoubleSpinBox *source) {
        auto *box = field(source->minimum(), source->maximum(), source->singleStep());
        box->setEnabled(source->isEnabled());
        box->setSuffix(source->suffix());
        box->setValue(source->value());
        form->addRow(name, box);
        return box;
    };
    auto *posX = addField("X", x);
    auto *posY = addField("Y (height)", y);
    auto *posZ = addField("Z", z);
    auto *pitch = addField("Rotation X", rotationX);
    auto *rotation = addField("Rotation Y", angle);
    auto *roll = addField("Rotation Z", rotationZ);
    std::array<QDoubleSpinBox *, 3> sizes;
    for (int axis = 0; axis < 3; ++axis)
        sizes[axis] = addField(QString("Scale %1").arg(QStringLiteral("XYZ")[axis]), scale[axis]);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    form->addRow(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() != QDialog::Accepted)
        return;
    if (posX->value() == x->value() && posY->value() == y->value() && posZ->value() == z->value() &&
        pitch->value() == rotationX->value() && roll->value() == rotationZ->value() &&
        rotation->value() == angle->value() &&
        std::equal(sizes.begin(), sizes.end(), scale.begin(), [](auto a, auto b){ return a->value() == b->value(); }))
        return;
    const Scene old=scene;
    beforeEdit("edit transform");
    auto &object = scene.objects[index];
    if (posX->value() != x->value())
        object.position.setX(posX->value());
    if (posZ->value() != z->value())
        object.position.setY(posZ->value());
    if (posY->value() != y->value())
        object.height = posY->value();
    if (pitch->value() != rotationX->value())
        object.rotationX = pitch->value();
    if (roll->value() != rotationZ->value())
        object.rotationZ = roll->value();
    if (rotation->value() != angle->value())
        object.angle = rotation->value();
    for (int axis = 0; axis < 3; ++axis)
        if (sizes[axis]->value() != scale[axis]->value()) object.scale[axis] = sizes[axis]->value();
    if (object.terrain) resnap(old);
    select(index);
    edit(bool(object.terrain));
}
bool Editor::importCityModels() {
    const QString path = QFileDialog::getExistingDirectory(this, "Choose PicoGTA’s src/assets folder");
    if (path.isEmpty()) return false;
    QDir dir(path);
    QStringList files;
    for (const QString &name : {"house", "shop", "office", "garage", "warehouse", "road-flat-straight",
                                "road-flat-bend", "road-flat-hill-0"})
        files << dir.filePath(name + ".sprite3d");
    importFiles(files);
    return true;
}
void Editor::openCityWorld() {
    Scene world;
    QString error = generateCityWorld(world, assets->available(library));
    if (!error.isEmpty()) {
        if (!importCityModels()) return;
        error = generateCityWorld(world, assets->available(library));
        if (!error.isEmpty()) {
            QMessageBox::information(this, "Open full PicoGTA map", error);
            return;
        }
    }
    if (!canReplace()) return;
    scene = std::move(world);
    project.clear();
    file.clear();
    layoutView->frameContents();
    resetScene();
    history.resetClean();
    title();
    statusBar()->showMessage(QString("PicoGTA map · %1 objects · Save as a .picoscene to keep your edits.")
                             .arg(scene.objects.size()));
}
void Editor::cityDialog(CityTool tool, int index) {
    using namespace pico_studio;
    const bool road = tool == CityTool::Road;
    const bool block = tool == CityTool::Block;
    CityPlacement p{road ? GridKind::Road : GridKind::Lot, 0, 0, 0};
    if (index >= 0) p = *scene.objects[index].placement;
    QDialog dialog(this);
    dialog.setWindowTitle(block ? "Generate PicoGTA block" : road ? "Road segment" : "Building lot");
    QFormLayout form(&dialog);
    auto spin = [&](QString label, int low, int high, int value) {
        auto *box = new QSpinBox;
        box->setRange(low, high);
        box->setValue(value);
        form.addRow(label, box);
        return box;
    };
    QComboBox axis, choice;
    axis.addItems({"Along Z", "Along X"});
    if (road) {
        axis.setCurrentIndex(p.index);
        form.addRow("Street direction", &axis);
    }
    auto *col = spin("Grid column (X)", -5, road && p.index == 0 ? 5 : 4, p.col);
    auto *row = spin("Grid row (Z)", -5, road && p.index == 1 ? 5 : 4, p.row);
    connect(&axis, &QComboBox::currentIndexChanged, &dialog, [=](int direction) {
        col->setMaximum(direction == 0 ? 5 : 4);
        row->setMaximum(direction == 1 ? 5 : 4);
    });
    QSpinBox *slot = nullptr;
    if (!block) {
        if (road) choice.addItems({"PicoGTA default", "Straight", "Bend (+)", "Bend (−)", "Hill"});
        else {
            slot = spin("Lot (1–20)", 1, 20, p.index+1);
            choice.addItems({"PicoGTA default", "House", "Shop", "Office", "Warehouse", "Garage"});
        }
        choice.setCurrentIndex(p.choice);
        form.addRow(road ? "Road profile" : "Building model", &choice);
    }
    QDialogButtonBox buttons(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    form.addRow(&buttons);
    connect(&buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(&buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() != QDialog::Accepted) return;
    p.col = col->value();
    p.row = row->value();
    p.index = road ? axis.currentIndex() : slot ? slot->value()-1 : 0;
    p.choice = block ? 0 : choice.currentIndex();

    int last;
    Scene updated = scene;
    const QString error = placeCity(updated, assets->available(library), p, block, index, last);
    if (!error.isEmpty()) {
        QMessageBox::information(this, dialog.windowTitle(), error);
        return;
    }
    if (last < 0) {
        statusBar()->showMessage("This block is already present.", 3000);
        return;
    }
    if (updated.hasTerrain()) {
        for (auto &obj : updated.objects) if (obj.terrain) {
            auto grid=std::make_shared<Terrain>(*obj.terrain);
            gradeCity(*grid,obj,updated.objects);
            obj.terrain=grid;
        }
        for (auto &obj : updated.objects) followGround(obj,scene,updated,obj.position);
    }
    beforeEdit("edit city placement");
    scene = std::move(updated);
    selected = last;
    refreshList();
    edit(true);
    if (block) {
        layoutView->frameContents();
        for (auto *view : sceneViews) if (view->isVisible() && !view->isPlaying()) view->frameScene();
    }
}
void Editor::refreshList(QSet<int> objects) {
    if (terrainPanel) terrainPanel->sync(selected);
    const QSignalBlocker guard(list);
    list->clear();
    list->addItem("Player start");
    for (const auto &obj : std::as_const(scene.objects)) {
        const auto name = obj.terrain && obj.asset=="terrain" ?
            Terrain::presets().at(obj.terrain->preset)+" terrain" : library.constFind(obj.asset)->name;
        const auto label = obj.placement ? cityLabel(*obj.placement) + " · " + name :
                           scene.arena && obj.asset=="humanoid" ? name+" · Rival" : name;
        QString text = QString("%1  #%2").arg(label).arg(list->count());
        if (obj.editor->hidden) text += " · Hidden";
        if (obj.editor->locked) text += " · Locked";
        auto *item = new QListWidgetItem(text, list);
        if (!obj.event.trigger.isEmpty()) item->setIcon(viewportIcon(ViewportIcon::Nodes));
        if (!obj.selectable()) item->setFlags(Qt::NoItemFlags);
    }
    if (selected >= 0) objects.insert(selected);
    objects.removeIf([this](int i) { return !scene.objects.at(i).selectable(); });
    if (selected >= 0 && !objects.contains(selected))
        selected = objects.isEmpty() ? -2 : *std::max_element(objects.begin(), objects.end());
    selection = std::move(objects);
    showSelection(selected);
    nodeEditor->refreshObjects();
}
void Editor::select(int index) {
    if (index >= 0 && !scene.objects.at(index).selectable()) index = -2;
    selection.clear();
    if (index >= 0) selection.insert(index);
    showSelection(index);
}
void Editor::changeSelection(const QSet<int> &hits, SelectOperation operation) {
    if (operation == SelectOperation::Replace) selection = hits;
    else if (operation == SelectOperation::Add) selection.unite(hits);
    else selection.subtract(hits);
    const int active = selection.isEmpty() ? -2 : selection.contains(selected)
        ? selected : *std::max_element(selection.begin(), selection.end());
    showSelection(active);
}
void Editor::moveSelection(int active, QPointF position, double height, bool useGrid) {
    const auto &anchor = scene.objects[active];
    if (useGrid && position.x() != anchor.position.x()) position.setX(snapped(position.x()));
    if (useGrid && position.y() != anchor.position.y()) position.setY(snapped(position.y()));
    if (useGrid && height != anchor.height) height = snapped(height);
    QPointF delta = position - anchor.position;
    double lift = height - anchor.height;
    for (int i : selection) {
        const auto &obj = scene.objects[i];
        if (obj.placement) continue;
        delta.setX(std::clamp(delta.x(), -worldRadius-obj.position.x(), worldRadius-obj.position.x()));
        delta.setY(std::clamp(delta.y(), -worldRadius-obj.position.y(), worldRadius-obj.position.y()));
        lift = obj.terrain ? std::clamp(lift,-obj.height,terrainBaseLimit-obj.height)
                           : std::clamp(lift,-heightLimit-obj.height,heightLimit-obj.height);
    }
    if (delta.isNull() && lift == 0) {
        if (!useGrid) showSelection(active);
        return;
    }
    const Scene old=scene;
    bool landMoved=false;
    beforeEdit("move selection", useGrid);
    QSet<int> moved;
    for (int i : selection) {
        auto &obj = scene.objects[i];
        if (obj.placement) continue;
        auto previous = obj.position;
        obj.position += delta;
        obj.height += lift;
        if (obj.terrain) landMoved=true;
        else if (lift==0 && old.hasTerrain()) followGround(obj,old,old,previous);
        moved.insert(i);
    }
    if (landMoved) {
        resnap(old,selection);
        for (int i=0;i<scene.objects.size();++i)
            if (scene.objects.at(i).height!=old.objects.at(i).height) moved.insert(i);
    }
    showSelection(active);
    for (auto *view : sceneViews) view->updateObjects(moved);
    layoutView->invalidateSurface();
}
void Editor::showSelection(int index) {
    if (layoutView->selected != index || layoutView->selectedObjects != selection)
        pickedInPlayWindow = false;
    if (layoutView->selected != index)
        layoutView->gizmo.release();
    selected = index;
    if (terrainPanel) terrainPanel->choose(index);
    const QSignalBlocker b0(list), b1(x), b2(z), b3(angle), b5(y), b6(rotationX), b7(rotationZ);
    list->setCurrentRow(index + 1, QItemSelectionModel::NoUpdate);
    for (int row = 0; row < list->count(); ++row) {
        const bool highlight = row == 0 ? index == -1 : selection.contains(row - 1);
        if (list->item(row)->isSelected() != highlight) list->item(row)->setSelected(highlight);
    }
    objectHeading->setText(QString("%1 selected").arg(index == -1 ? 1 : selection.size()));
    const bool group = selection.size() > 1;
    const int movable = std::count_if(selection.begin(), selection.end(),
        [this](int i) { return !scene.objects.at(i).placement; });
    objectHeading->setVisible(group);
    remove->setVisible(index >= 0);
    positionScope->setText(group ? QString("Position · %1 movable").arg(movable) : "Position");
    activeTransform->setVisible(group);
    if (group)
        activeTransform->setText(QString("Rotation, scale and reset · %1").arg(list->item(index + 1)->text()));
    const auto p = index < 0 ? scene.spawn : scene.objects[index].position;
    x->setValue(p.x());
    const bool grid = index >= 0 && scene.objects[index].placement.has_value();
    editGrid->setEnabled(grid);
    const bool terrain = index>=0 && scene.objects.at(index).terrain;
    const bool opponent = index >= 0 && scene.arena && scene.objects[index].asset == "humanoid";
    const bool hasEvent = index >= 0 && !scene.objects[index].event.trigger.isEmpty();
    for (auto *button : {eventButton, toolbarEvent}) {
        button->setEnabled(index >= 0 && !grid && !group && !opponent && !terrain);
        button->setText(hasEvent ? "Edit event…" : "Add event…");
        button->setToolTip(opponent ? "Use Gameplay → Visual Rules for opponent settings." :
                           button->isEnabled() ? button->text()+"  Edit touch and interaction events for this object." :
                           "Select one free object to edit its event.");
    }
    if (index>=0) {
        auto *item=list->item(index+1);
        if (hasEvent && item->icon().isNull()) item->setIcon(viewportIcon(ViewportIcon::Nodes));
        if (!hasEvent && !item->icon().isNull()) item->setIcon(QIcon());
        item->setToolTip(eventButton->isEnabled() ? "Double-click to edit object logic" : QString());
    }
    nodeEditor->target(eventButton->isEnabled() ? index : -1,
                       index>=0 ? list->item(index+1)->text() : QString(),project);
    frameMapSelection->setEnabled(index != -2);
    frame3DSelection->setEnabled(index != -2);
    x->setEnabled(!grid && index != -2);
    z->setEnabled(!grid && index != -2);
    angle->setEnabled(!grid && index != -2);
    y->setRange(index == -1 ? .3 : terrain ? 0 : -heightLimit, index == -1 ? 3.0 : terrain ? terrainBaseLimit : heightLimit);
    y->setEnabled(index != -2 && !grid);
    y->setToolTip(index == -1 ? "First-person eye height above the ground" : "Object height above the ground");
    y->setValue(index >= 0 ? scene.objects[index].height : scene.eyeHeight);
    z->setValue(p.y());
    const auto model = index >= 0 ? library.constFind(scene.objects[index].asset) : library.cend();
    const bool mesh = !terrain && !grid && model != library.cend() && model->billboard.isEmpty();
    const bool editable = mesh && !group && !opponent && scene.objects[index].selectable();
    editBlender->setEnabled(editable && !model->animatedMesh);
    editBlender->setToolTip(editBlender->isEnabled() ? "Edit in Blender…" :
                            editable ? Blender::staticMeshHint :
                            "Edit in Blender… · Select one unlocked, free-standing mesh.");
    rotationX->setEnabled(mesh);
    rotationZ->setEnabled(mesh);
    rotationX->setValue(index >= 0 ? scene.objects[index].rotationX : 0);
    rotationZ->setValue(index >= 0 ? scene.objects[index].rotationZ : 0);
    angle->setValue(index < 0 ? scene.heading : scene.objects[index].angle);
    for (int axis = 0; axis < 3; ++axis) {
        const QSignalBlocker guard(scale[axis]);
        scale[axis]->setMaximum(grid ? 32 : 8);
        scale[axis]->setValue(index < 0 ? 1 : scene.objects[index].scale[axis]);
        scale[axis]->setEnabled(index >= 0 && !grid);
    }
    remove->setText(selection.size() > 1 ? QString("Remove %1 objects").arg(selection.size()) : QString("Remove object"));
    remove->setEnabled(index >= 0);
    deleteAction->setEnabled(index >= 0);
    duplicateAction->setEnabled(index >= 0 && scene.objects.size() + selection.size() <= objectLimit &&
        allFreeProps());
    resetButton->setEnabled(index >= 0 && !grid);
    resetMenu->menuAction()->setEnabled(index >= 0 && !grid);
    for (auto *action : resetMenu->actions())
        action->setEnabled(index >= 0 && !grid);
    for (auto *view : sceneViews) {
        if (view == windowView && !pickedInPlayWindow) view->setSelected(-2, {});
        else view->setSelected(index, selection);
    }
    layoutView->selectedObjects = selection;
    layoutView->selected = index;
    updateContextTools();
    layoutView->update();
}
void Editor::edit(bool objectsChanged) {
    if (objectsChanged && windowView) {
        pickedInPlayWindow = false;
        windowView->setSelected(-2, {});
    }
    layoutView->invalidateSurface();
    for (auto *view : sceneViews) {
        if (objectsChanged)
            view->rebuild(scene);
        else if (selected >= 0)
            view->updateObjects({selected});
        else view->update();
    }
}
void Editor::setUpWorkspace() {
    // Switching documents also discards any play session and its snapshot.
    const bool wasTiles = tileWorkspace != nullptr;
    const QSize helpSize=helpPanel->size();
    if (wasTiles) {
        tileWorkspace->stop();
        delete takeCentralWidget();
        tileWorkspace = nullptr;
    }
    const bool tiles = scene.tiles.has_value();
    if (wasTiles != tiles) {
        taskTabs->setCurrentIndex(designTab);
        taskTabs->setTabText(designTab, tiles ? "Tile Map" : "Design");
        taskTabs->setTabVisible(viewTab, !tiles);
        viewChoice->setVisible(!tiles);
        designTools->setVisible(!tiles);
        sceneGameplay->setVisible(!tiles);
        tileCommands->setVisible(tiles);
    }
    if (!scene.tiles) {
        if (wasTiles) {
            for (auto *action : hiddenCommands) action->setVisible(true);
            hiddenCommands.clear();
            for (auto *panel : panels) panel->setWorkspaceActive(true);
            restoreState(meshLayout, 1);
            nodePanel->syncDock();
            helpPanel->syncDock();
            syncViewChoice();
            statusBar()->showMessage("Editing");
        }
        return;
    }
    if (!wasTiles) {
        meshLayout = saveState(1);
        for (auto *panel : panels) if (panel != nodePanel && panel != helpPanel) panel->setWorkspaceActive(false);
        for (auto *dock : findChildren<QDockWidget *>(QString(), Qt::FindDirectChildrenOnly))
            if (!nodePanel->ownsDock(dock) && !helpPanel->ownsDock(dock)) dock->hide();
        for (auto *action : meshCommands) {
            if (action->isVisible()) { action->setVisible(false); hiddenCommands.append(action); }
        }
    }
    tileWorkspace = new TileWorkspace(*scene.tiles, [this]{ beforeEdit("edit tile game"); }, this, tileCommands);
    tileWorkspace->applyNodes=[this]{return applyNodes(false);};
    setCentralWidget(tileWorkspace);
    // Without the 3D docks Qt can grow the guide to fill the whole workspace.
    QTimer::singleShot(0,tileWorkspace,[this,helpSize]{helpPanel->restoreDockExtent(helpSize);});
    tileWorkspace->controlsChanged = [this](const QString &label, bool active, bool allowWindow, const QString &hint) {
        statusBar()->showMessage(hint);
        sceneTools->setVisible(allowWindow);
        play->setText(label); stop->setVisible(active);
        play->setIcon(author::icon(label=="Pause" ? author::Icon::Pause : author::Icon::Play, true));
        stop->setEnabled(active); windowPlayAction->setEnabled(allowWindow);
    };
    tileWorkspace->refresh();
    connect(new QShortcut(QKeySequence(Qt::Key_Escape), tileWorkspace), &QShortcut::activated,
            tileWorkspace, &TileWorkspace::stop);
}

void Editor::resetScene() {
    recovery.clear();
    recovered = false;
    terrainPanel->stopBrush();
    terrainPanel->sync();
    if (scene.arena || scene.tiles) terrainPanel->hide();
    layoutView->cancelDrag();
    setLibraryTarget();
    layoutView->invalidateSurface();
    releasePlayWindow();
    history.clear();
    gestureView = nullptr;
    gestureRecorded = false;
    groundShadows->setChecked(scene.shadows);
    selected = -2;
    for (auto *view : sceneViews)
        view->resetScene();
    refreshList();
    changeMode(Preview::Editing);
    setUpWorkspace();
    if (!openingFlowLevel) nodeEditor->flowEditor->reset(project);
    nodeEditor->reload();
}
void Editor::changeMode(Preview::Mode next) {
    if (next == Preview::Editing) releasePlayWindow();
    auto *view = playView();
    auto warnBlocked = [this](const QString &message) {
        statusBar()->showMessage(message);
        QMessageBox::warning(playWindow ? static_cast<QWidget *>(playWindow) : this,
                             "Cannot start Play", message);
    };
    if (next==Preview::Playing && !view->isPlaying() && !view->isPaused()) {
        PlayWorld world;
        auto error=loadPlayWorld(project,file,scene,file,scene,library,world);
        // setMode checks the current room and selects its blocker in the editor.
        if (error.isEmpty()) error = checkPlayerStarts(world, library, false);
        if (!error.isEmpty()) {
            releasePlayWindow();
            QMessageBox::warning(this,"Play",error);
            return;
        }
        view->world=std::move(world);
    }
    if (const auto blocker = view->setMode(next)) {
        if (view->isPaused() && view->currentRoom!=view->world.entry) {
            const auto &room = view->world.rooms.constFind(view->currentRoom).value();
            warnBlocked(QString("The paused player overlaps %1 in the destination room. Stop and edit that room.")
                            .arg(room.objects.at(*blocker).asset));
            return;
        }
        const QString name = list->item(*blocker + 1)->text();
        if (!scene.objects.at(*blocker).selectable()) {
            if (!playView()->isPaused()) releasePlayWindow();
            warnBlocked(QString("The player overlaps %1. Use Edit → Visibility to show or unlock it, then move it before playing.").arg(name));
        } else if (playView()->isPaused()) {
            select(*blocker);
            warnBlocked(QString("Paused player overlaps %1. Move the object or stop and reposition Player start.").arg(name));
        } else {
            releasePlayWindow();
            select(-1);
            warnBlocked(QString("Player start overlaps %1. Move Player start to open ground and press Play.").arg(name));
        }
        return;
    }
    if (next != Preview::Editing) {
        terrainPanel->stopBrush();
        if (terrainPanel->isVisible()) {
            reopenTerrain=true;
            terrainPanel->hide();
        }
    } else if (reopenTerrain) {
        reopenTerrain=false;
        if (!scene.arena && !scene.tiles) terrainPanel->show();
    }
    terrainPanel->setEnabled(next==Preview::Editing && !scene.arena);
    // Only change the workspace once the player has passed the clearance check.
    if (next == Preview::Playing && !windowView) {
        editLayout = EditLayout{!mapDock->isHidden(), !previewDock->isHidden(), quad->isChecked(), restoreMapAfterQuad};
        if (QSettings("PicoGameEngine", "SceneStudio").value("play/expand", true).toBool()) {
            quad->setChecked(false);
            if (!mapDock->isFloating() && !previewDock->isFloating()) mapDock->hide();
        }
        previewDock->show();
        previewDock->raise();
        if (previewDock->isFloating()) previewDock->activateWindow();
        preview->setFocus();
    } else if (editLayout) {
        quad->setChecked(editLayout->quadEnabled);
        restoreMapAfterQuad = editLayout->restoreMap;
        mapDock->setVisible(editLayout->mapVisible);
        previewDock->setVisible(editLayout->previewVisible);
        editLayout.reset();
    }
    syncViewChoice();
    preview->changed();
    viewNavigation->setVisible(!preview->isPlaying());
    updateContextTools();
    play->setText(next == Preview::Playing ? "Pause" : next == Preview::Paused ? "Resume" : "Play");
    play->setIcon(author::icon(next==Preview::Playing ? author::Icon::Pause : author::Icon::Play, true));
    stop->setVisible(next != Preview::Editing);
    stop->setEnabled(next != Preview::Editing);
    if (windowPause) windowPause->setText(play->text());
    windowPlayAction->setEnabled(windowView || next == Preview::Editing);
    editorCameraActions->setEnabled(!preview->isPlaying());
    statusBar()->showMessage(next == Preview::Playing ? "Playing" : next == Preview::Paused ? "Paused" : "Editing");
}
void Editor::title() {
    openingSceneAction->setEnabled(!project.isEmpty());
    for (auto *action : projectActions) action->setEnabled(!project.isEmpty());
    setWindowTitle((project.isEmpty() ? QString() : QFileInfo(project).completeBaseName() + " / ") +
                   (file.isEmpty() ? QString("Untitled") : QFileInfo(file).fileName()) +
                   "[*] — Pico Scene Studio");
}
bool Editor::applyNodes(bool includeFlow) {
    if (nodeEditor->apply()) {
        if (!includeFlow || nodeEditor->flowEditor->apply()) return true;
        nodeEditor->showFlow();
    }
    nodePanel->open();
    nodeEditor->setFocus();
    return false;
}

void Editor::commitGameplay(const QJsonArray &rules, const QJsonArray &layout,
                            const std::optional<ArenaRules> &arena) {
    if (tileWorkspace) tileWorkspace->stop();
    else if (playView()->isPlaying() || playView()->isPaused()) changeMode(Preview::Editing);
    beforeEdit("edit gameplay");
    scene.nodeLayout=layout;
    if (scene.tiles) scene.tiles->rules=rules;
    else { scene.rules=rules; scene.arena=arena; }
    statusBar()->showMessage("Gameplay updated. Press F5 to test.",4000);
}

bool Editor::canReplace() {
    if (!isWindowModified() || (openingFlowLevel && history.isClean() && !recovered))
        return true;
    const auto answer = QMessageBox::question(
        this, "Save scene", "Save your changes?",
        QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Save);
    return answer == QMessageBox::Discard || (answer == QMessageBox::Save && save(false));
}
void Editor::playGame() {
    if (project.isEmpty() || !applyNodes()) return;
    if (stop->isEnabled()) stop->click();
    PlayWorld world;
    Library assets=library;
    auto error=flow::load(project,file,scene,assets,world);
    if (error.isEmpty()) error=checkPlayerStarts(world,assets,true);
    if (!error.isEmpty()) { QMessageBox::warning(this,"Play Game",error);return; }
    flow::play(this,world,assets);
}

void Editor::openNodes() {
    nodeEditor->target(eventButton->isEnabled() ? selected : -1,
                       selected>=0 ? list->item(selected+1)->text() : QString(),project,true);
    nodePanel->open();
    nodeEditor->setFocus();
}

void Editor::changeObjectEvent(int index,const ObjectEvent &next,bool continuing,bool rename) {
    if (scene.objects.at(index).terrain) return;
    if (playView()->isPlaying() || playView()->isPaused()) changeMode(Preview::Editing);
    const auto previous=scene.objects.at(index).event;
    if (!continuing || objectTextEdit!=history.index() || history.isClean()) {
        beforeEdit("edit object logic");
        objectTextEdit=history.index();
        itemConsumers.clear();
        originalItem=previous.give;
        // Capture references once. Intermediate keystrokes may be empty or
        // coincide with another pickup name and must never capture its doors.
        if (rename && !previous.give.isEmpty() && previous.give!=next.give) {
            for (int i=0;i<scene.objects.size();++i) {
                const auto &ev=scene.objects.at(i).event;
                if (i==index || ev.trigger.isEmpty()) continue;
                if (ev.give==previous.give) {itemConsumers.clear();break;}
                if (ev.required==previous.give) itemConsumers.append(i);
            }
            for (const auto &row:scene.rules) {
                const auto rule=row.toArray();
                if (rule.at(3)=="give" && rule.at(4)==previous.give) itemConsumers.clear();
            }
        }
    }
    const bool membershipChanged=previous.trigger.isEmpty()!=next.trigger.isEmpty();
    if (rename && !next.trigger.isEmpty()) {
        const auto &item=next.give.isEmpty() ? originalItem : next.give;
        for (int i:itemConsumers) scene.objects[i].event.required=item;
    }
    scene.objects[index].event=next;
    if (membershipChanged) edit(true);
    if (membershipChanged || !continuing) showSelection(index);
}

void Editor::editEvent() {
    if (selected<0 || scene.objects[selected].placement || scene.objects[selected].terrain) return;
    if (scene.arena && scene.objects[selected].asset=="humanoid") {
        statusBar()->showMessage("Edit opponent settings in Project → Gameplay and Logic…",4000);
        return;
    }
    auto event=scene.objects[selected].event;
    bool fromPreset=false;
    if (!editObjectEvent(this,event,scene,project,fromPreset)) return;
    // Replacing a pickup with another behavior is independent of renaming its item.
    changeObjectEvent(selected,event,false,!fromPreset);
}

bool Editor::updateManifest(const QString &manifest, const QString &key, QJsonValue value) {
    QFile f(manifest);
    if (!f.open(QIODevice::ReadOnly)) { QMessageBox::warning(this,"Project",f.errorString()); return false; }
    auto header=QJsonDocument::fromJson(f.readAll()).object();
    if (header["version"]!=1) { QMessageBox::warning(this,"Project","Invalid project manifest."); return false; }
    f.close(); header[key]=value;
    const auto bytes = QJsonDocument(header).toJson();
    if (bytes.size()>flow::manifestLimit) { QMessageBox::warning(this,"Project","The project manifest is too large."); return false; }
    return write(manifest,bytes);
}

void Editor::editHud() {
    auto hud=scene.hud;
    if (!project.isEmpty()) {
        QFile f(project);
        if (!f.open(QIODevice::ReadOnly)) { QMessageBox::warning(this,"Project HUD",f.errorString()); return; }
        auto header=QJsonDocument::fromJson(f.readAll()).object();
        if (header.contains("hud") && !ItemIndicator::read(header["hud"].toObject(),hud)) {
            QMessageBox::warning(this,"Project HUD","Invalid HUD item indicator."); return;
        }
    }
    if (!editIndicator(this,hud,scene)) return;
    if (project.isEmpty()) { beforeEdit("edit HUD"); scene.hud=hud; }
    else if (!updateManifest(project,"hud",hud.json())) return;
    playView()->world.hud=hud; playView()->update();
}

void Editor::newProject(bool useCurrent, Starter starter, QString folder) {
    if (folder.isEmpty()) folder = QFileDialog::getSaveFileName(this, "Name the new project folder");
    if (folder.isEmpty() || !(useCurrent ? applyNodes() : canReplace())) return;
    QString manifest, error;
    PlayWorld source;
    if (!useCurrent) source = starterWorld(starter);
    else if (!project.isEmpty()) error = loadPlayWorld(project, file, scene, file, scene, library, source);
    else {
        source.entry = "scenes/main.picoscene";
        source.hud = scene.hud;
        source.rooms.insert(source.entry, scene);
    }
    if (error.isEmpty()) error = createProject(folder, source, library, manifest);
    if (!error.isEmpty()) {
        QMessageBox::warning(this, "Create project", error);
        return;
    }
    setDocument(source.rooms.take(source.entry), QDir(folder).absoluteFilePath(source.entry), manifest);
}

void Editor::chooseOpeningScene() {
    const auto start = QFileInfo(project).absoluteDir().filePath("scenes");
    const auto path = QFileDialog::getOpenFileName(this, "Choose the project's opening scene", start,
                                                  "Pico scenes (*.picoscene)");
    if (path.isEmpty()) return;
    if (relativeProjectScene(project, path).isEmpty()) {
        QMessageBox::information(this, "Opening scene", "Save the scene inside this project's folder first.");
        return;
    }
    openScene(path, project, true);
}

void Editor::openDocument(const QString &path) {
    if (!path.endsWith(".picoproject", Qt::CaseInsensitive)) { openScene(path, !project.isEmpty() && !relativeProjectScene(project,path).isEmpty() ? project : QString()); return; }
    QString opening;
    const auto error = projectOpeningScene(path, opening);
    if (!error.isEmpty()) { QMessageBox::warning(this, "Open project", error); return; }
    openScene(opening, path);
}

static QString writeBytesToFile(const QString &path, const QByteArray &bytes) {
    QSaveFile f(path);
    if (bytes.isEmpty()) return "There is no data to write.";
    if (!f.open(QIODevice::WriteOnly) || f.write(bytes) != bytes.size() || !f.commit())
        return f.errorString();
    return {};
}

void Editor::welcome(bool startup) {
    const auto copies = SceneRecovery::available();
    if (startup && copies.isEmpty() && !QSettings("PicoGameEngine","SceneStudio").value("files/welcome",true).toBool()) return;
    const auto choice = welcomeScreen(this,copies);
    switch (choice.action) {
    case StartAction::NewGame: startGame->trigger(); break;
    case StartAction::Open: openFile->trigger(); break;
    case StartAction::Recent: openDocument(choice.path); break;
    case StartAction::Guide: firstSteps->trigger(); break;
    case StartAction::Recover: {
        if (!canReplace()) return;
        SceneRecovery copy;
        QString original, manifest, error;
        Scene incoming;
        if (!copy.claim(choice.path,original,manifest,library,incoming,error)) {
            QMessageBox::warning(this,"Recover scene",error);
            return;
        }
        refreshAssets();
        setDocument(std::move(incoming),original,manifest);
        recovery = std::move(copy);
        recovered = true;
        history.resetClean();
        statusBar()->showMessage("Recovered unsaved scene. Save to choose where to keep it.");
        break;
    }
    case StartAction::Close: break;
    }
}

void Editor::archiveProject() {
    if (isWindowModified()) {
        if (QMessageBox::question(this,"Archive Project","Save the current scene before archiving the project?",
            QMessageBox::Save|QMessageBox::Cancel)!=QMessageBox::Save || !save(false) || project.isEmpty()) return;
    }
    const auto files = projectScenes(project);
    const QFileInfo source(project);
    QMessageBox confirm(QMessageBox::Question,"Archive Project",
        QString("Include %1 and all %2 saved scenes under the project folder?").arg(source.fileName()).arg(files.size()),
        QMessageBox::Save|QMessageBox::Cancel,this);
    confirm.setTextFormat(Qt::PlainText);
    confirm.setDetailedText(files.join('\n'));
    if (confirm.exec()!=QMessageBox::Save) return;
    const auto path = chooseSavePath(this,"Archive Project",
        source.absoluteDir().filePath(source.completeBaseName()+"-project.zip"),"Editable project (*.zip)");
    if (path.isEmpty()) return;
    const auto error = GamePackage::archiveProject(path,project,files);
    lastOutput = error.isEmpty() ? path : QString();
    buildLog = error.isEmpty() ? "Editable project archived\n"+path+"\n"+files.join('\n') :
                                 "Archive failed\n"+error;
    showBuildOutput();
}

void Editor::showBuildOutput() {
    if (!buildWindow) {
        buildWindow = new QDialog(this, Qt::Window);
        buildWindow->setWindowTitle("Build Output");
        buildWindow->resize(580,310);
        auto *layout = new QVBoxLayout(buildWindow);
        buildText = new QPlainTextEdit;
        buildText->setReadOnly(true);
        buildText->setPlaceholderText("Build an app or package a game to see its output here.");
        layout->addWidget(buildText);
        auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close);
        outputFolder = buttons->addButton("Open output folder", QDialogButtonBox::ActionRole);
        connect(outputFolder,&QPushButton::clicked,this,[this] {
            QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(lastOutput).absolutePath()));
        });
        connect(buttons,&QDialogButtonBox::rejected,buildWindow,&QDialog::close);
        layout->addWidget(buttons);
    }
    buildText->setPlainText(buildLog);
    outputFolder->setEnabled(!lastOutput.isEmpty());
    buildWindow->show();
    buildWindow->raise();
    buildWindow->activateWindow();
}

void Editor::buildApp(BuildTarget targetKind) {
    if (!applyNodes()) return;
    const bool package = targetKind == BuildTarget::Package;
    const QFileInfo source(project.isEmpty() ? file : project);
    QString name = source.completeBaseName();
    if (name.isEmpty())
        name = targetKind == BuildTarget::AppFile ? QStringLiteral("OneRoom") : QStringLiteral("Untitled");
    QStringList report{QString("Target   %1").arg(GamePackage::target),
                       "Source   " + (source.fileName().isEmpty() ? "Current scene" : source.fileName())};
    auto fail = [&](const QString &reason) {
        qWarning().noquote() << "Build failed:" << reason;
        report << "" << "Build failed" << reason;
        lastOutput.clear();
        buildLog = report.join('\n');
        statusBar()->showMessage("Build failed · See Build Output");
        showBuildOutput();
    };
    QString error;
    Library assets = library;
    PlayWorld world;
    error=project.isEmpty() ? loadPlayWorld({},file,scene,file,scene,assets,world)
                            : flow::load(project,file,scene,assets,world);
    if (!error.isEmpty()) { fail(error); return; }
    const auto &opening=world.rooms.constFind(world.entry).value();
    if (!world.flow.isEmpty()) report << QString("Game Flow   %1 nodes").arg(world.flow.size());
    report << "Opening scene   " + world.entry;
    for (auto room=world.rooms.cbegin(); room!=world.rooms.cend(); ++room) {
        const auto &level = room.value();
        const QString content = level.tiles
            ? QString("%1 × %2 tiles, %3 gems").arg(level.tiles->rows.first().size()).arg(level.tiles->rows.size()).arg(level.tiles->gemCount())
            : QString("%1 objects").arg(level.objects.size());
        report << QString("  %1   (%2)").arg(room.key(), content);
    }
    if (targetKind == BuildTarget::Check) {
        report << "" << "Current scene" << sceneStats(scene,library,playView()->lastRenderMs);
        if (!project.isEmpty() && !world.rooms.contains(relativeProjectScene(project,file)))
            report << "The current scene is unreachable from the opening scene and will be omitted.";
    }
    const auto warning = largeRoomWarning(world,assets);
    if (!warning.isEmpty()) {
        report << "" << "Device memory warning" << warning;
        if (targetKind==BuildTarget::Check) {
            lastOutput.clear();
            buildLog = report.join('\n');
            showBuildOutput();
            return;
        }
        if (QMessageBox::warning(this,"Device memory warning",warning+"\nContinue building anyway?",
            QMessageBox::Yes|QMessageBox::Cancel,QMessageBox::Cancel)!=QMessageBox::Yes) return;
    }
    QStringList bakedAssets;
    const auto bytes = buildPicoCalcApp(world, assets, error, &bakedAssets);
    if (!error.isEmpty()) { fail(error); return; }
    if (!bakedAssets.isEmpty()) {
        report << "" << "Textures baked to face colors (PicoCalc only)" << bakedAssets;
        qInfo().noquote() << "PicoCalc textures baked to face colors:" << bakedAssets.join(", ");
    }
    qInfo() << "PicoCalc app generated," << bytes.size() << "bytes";
    if (targetKind == BuildTarget::Check) {
        lastOutput.clear();
        report << "" << "Build check passed" << QString("SD app size   %1 bytes").arg(bytes.size())
               << "Device heap and frame time require testing on PicoCalc.";
        buildLog = report.join('\n');
        showBuildOutput();
        return;
    }
    if (targetKind == BuildTarget::Device) {
        const QString app = GamePackage::appName(name);
        const auto install = installOnPicoCalc(this,app,bytes);
        if (install.cancelled) return;
        if (!install.device.isEmpty()) report << "Device   " + install.device;
        lastOutput.clear();
        if (install.error.isEmpty()) {
            report << "" << "Installed and verified" << "SD game   " + QString::fromLatin1(GamePackage::gamesDir) + app + ".py"
                   << "Open " + app + " under Applications → Games.";
            statusBar()->showMessage("Installed. Open " + app + " under Applications → Games.");
        } else {
            qWarning().noquote() << "Device install failed:" << install.error;
            report << "" << "Install incomplete" << install.error;
            statusBar()->showMessage("Install incomplete · See Build Output");
        }
        buildLog = report.join('\n');
        showBuildOutput();
        return;
    }
    const auto suggested = package ? name + ".zip" : GamePackage::appName(name) + ".py";
    const auto output = chooseSavePath(this, package ? "Package Game — PicoCalc (Pico 2 W)" : "Build PicoCalc app",
        source.absoluteDir().filePath(suggested), package ? "Game packages (*.zip)" : "Picoware apps (*.py)", !package);
    if (output.isEmpty()) return;
    const QFileInfo target(output);
    const QString app = package ? GamePackage::appName(name) : target.completeBaseName();
    error = package ? GamePackage::write(output,app,bytes,opening.tiles.has_value(),opening.arena.has_value(),projectInfo(project),!world.flow.isEmpty()) : writeBytesToFile(output,bytes);
    if (!error.isEmpty()) { fail(output + ": " + error); return; }
    report << "" << (package ? "Package ready" : "App built")
           << QString("SD game   %1%2.py (%3 bytes)").arg(GamePackage::gamesDir,app).arg(bytes.size());
    if (package) report << "Install instructions   README.txt";
    report << "Saved to   " + QDir::toNativeSeparators(output);
    lastOutput = output;
    buildLog = report.join('\n');
    statusBar()->showMessage((package ? "Packaged " : "Built ") + output);
    showBuildOutput();
}

void Editor::openScene(const QString &path, const QString &manifest, bool changeOpening) {
    if (changeOpening && QFileInfo(file) == QFileInfo(path)) {
        if (applyNodes() && updateManifest(manifest, "openingScene", relativeProjectScene(manifest, path)))
            nodeEditor->flowEditor->reset(project);
        return;
    }
    // Saving a modified scene while reopening it must happen before the file is read.
    const bool reopening = QFileInfo(file) == QFileInfo(path);
    if (reopening && !canReplace()) return;
    Scene incoming;
    Library incomingLibrary = library;
    const auto error = readSceneFile(path, incomingLibrary, incoming);
    if (!error.isEmpty()) {
        QMessageBox::warning(this, "Open scene", error);
        return;
    }
    if (!reopening && !canReplace())
        return;
    if (changeOpening && !updateManifest(manifest, "openingScene", relativeProjectScene(manifest, path))) return;
    library = std::move(incomingLibrary);
    refreshAssets();
    setDocument(std::move(incoming), path, manifest);
    qInfo().noquote() << "Scene opened:" << QFileInfo(path).fileName();
}
void Editor::setDocument(Scene incoming, const QString &path, const QString &manifest) {
    scene = std::move(incoming);
    layoutView->frameContents();
    file = path;
    project = manifest;
    rememberDocument(project.isEmpty() ? file : project);
    resetScene();
    setWindowModified(nodeEditor->pending());
    title();
}
bool Editor::write(const QString &path, const QByteArray &bytes) {
    const auto error = writeBytesToFile(path,bytes);
    if (!error.isEmpty()) {
        QMessageBox::warning(this, "Write failed", error);
        return false;
    }
    return true;
}
bool Editor::save(bool choose) {
    if (!applyNodes(!openingFlowLevel)) return false;
    QString path = file;
    if (choose || recovered || path.isEmpty())
        path = chooseSavePath(this, "Save scene", path, "Pico scenes (*.picoscene)");
    if (path.isEmpty())
        return false;
    const auto bytes = serialize(scene, library);
    if (bytes.size() > 32 * 1024 * 1024) {
        QMessageBox::warning(this, "Save scene", "The embedded scene exceeds 32 MiB.");
        return false;
    }
    if (!write(path, bytes))
        return false;
    qInfo().noquote() << "Scene saved:" << QFileInfo(path).fileName() << bytes.size() << "bytes";
    if (!project.isEmpty() && relativeProjectScene(project, path).isEmpty()) {
        project.clear();
        nodeEditor->flowEditor->reset({});
        // Rebind the available destinations and clipboard without discarding the graph.
        showSelection(selected);
    }
    file = path;
    recovered = false;
    recovery.clear();
    rememberDocument(project.isEmpty() ? file : project);
    history.setClean();
    gestureRecorded = false;
    setWindowModified(false);
    title();
    statusBar()->showMessage("Scene saved", 2000);
    return true;
}
void Editor::exportHeader() {
    QString path =
        chooseSavePath(this, "Export C++ header", "level.hpp", "C++ header (*.hpp)");
    if (path.isEmpty())
        return;
    const QFileInfo target(path);
    QString error;
    if (writeMaterials(target.absolutePath(), scene, library, error))
        error = writeBytesToFile(path, generateHeader(scene, library, target.completeBaseName()));
    if (error.isEmpty()) {
        lastOutput = path;
        buildLog = "C++ header exported\nSaved to   " + QDir::toNativeSeparators(path);
        qInfo().noquote() << "C++ header exported:" << target.fileName();
        statusBar()->showMessage("Exported " + target.fileName(), 3000);
    } else {
        lastOutput.clear();
        buildLog = "C++ header export failed\n" + path + "\n" + error;
        qWarning().noquote() << "C++ header export failed:" << error;
        statusBar()->showMessage("Export failed · See Build Output");
    }
    showBuildOutput();
}
#ifndef STUDIO_TESTS
int main(int argc, char **argv) {
    QApplication app(argc, argv);
    app.setApplicationName("Pico Scene Studio");
    app.setApplicationVersion(STUDIO_VERSION);
    app.setWindowIcon(QIcon(":/packaging/studio.png"));
    const auto paths = app.arguments().mid(1);
    if (paths == QStringList{"--version"}) {
        QTextStream(stdout) << "Pico Scene Studio " << app.applicationVersion() << Qt::endl;
        return 0;
    }
    StudioLog::start(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation));
    Editor editor;
    if (paths == QStringList{"--check-install"}) {
        QString error;
        const auto game = buildPicoCalcApp(starterWorld(Starter::Exploration),readLibrary(),error);
        return game.isEmpty() || !error.isEmpty() || !QFile::exists(":/help/00-start.html") ||
               !QFile::exists(":/packaging/studio.png") || !QFile::exists(":/scene/bridge.zip") ||
               !QFile::exists(":/scene/blender_session.py") ? 1 : 0;
    }
    if (paths.size() == 1 && (paths.first().endsWith(".picoscene", Qt::CaseInsensitive) ||
                              paths.first().endsWith(".picoproject", Qt::CaseInsensitive)))
        editor.openDocument(paths.first());
    else if (!paths.isEmpty())
        editor.importFiles(paths);
    editor.show();
    if (paths.isEmpty()) QTimer::singleShot(0,&editor,[&editor]{editor.welcome(true);});
    return app.exec();
}
#endif
