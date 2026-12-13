#include "save_path.hpp"
#include "blender.hpp"
#include "studio_log.hpp"
#include "asset_workspace.hpp"
#include "asset_generator.hpp"
#include <QRandomGenerator>
#include <QScrollBar>
#include "command_strip.hpp"
#include "asset_icons.hpp"
#include "asset_catalog.hpp"
#include <QActionGroup>
#include "canvas_panel.hpp"
#include "help_reader.hpp"
#include <QApplication>
#include <QButtonGroup>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDockWidget>
#include <QMenuBar>
#include <QSettings>
#include <QStatusBar>
#include <QCheckBox>
#include <QColorDialog>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QImageReader>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSaveFile>
#include <QScopeGuard>
#include <QScrollArea>
#include <QStackedWidget>
#include <QTabBar>
#include <QTabWidget>
#include <QVBoxLayout>
#include <QtMath>

namespace author {
namespace {
QHBoxLayout *row(QBoxLayout *parent) {
    auto *r = new QHBoxLayout;
    r->setSpacing(4);
    parent->addLayout(r);
    return r;
}
template <class F> QPushButton *button(QBoxLayout *layout, QString text, F fn) {
    auto *b = new QPushButton(text);
    layout->addWidget(b);
    QObject::connect(b, &QPushButton::clicked, b, fn);
    return b;
}
// Keep the transform labels visible before secondary commands expand.
template <class F> QPushButton *command(QBoxLayout *row, const QIcon &glyph, QString text, int expandAt, F fn) {
    auto *b = new CompactCommand(glyph, text);
    b->setAccessibleName(text);
    if (expandAt) b->setProperty("expandAt", expandAt);
    row->addWidget(b);
    QObject::connect(b, &QPushButton::clicked, b, fn);
    return b;
}
QToolButton *actionButton(QBoxLayout *row, QAction *action) {
    auto *b = new QToolButton;
    b->setDefaultAction(action);
    b->setFocusPolicy(Qt::NoFocus);
    b->setAccessibleName(action->text());
    row->addWidget(b);
    return b;
}
QToolButton *iconMenu(QHBoxLayout *row, QMenu *menu, Icon glyph) {
    auto *b = menuButton(menu->title(), menu, icon(glyph));
    b->setToolButtonStyle(Qt::ToolButtonIconOnly);
    b->setToolTip(menu->title());
    b->setAccessibleName(menu->title());
    row->addWidget(b);
    return b;
}
template <class F> QAction *panelCommand(QMenu *menu, QBoxLayout *row, QString text, F fn) {
    auto *b = button(row, text, fn);
    auto *action = menu->addAction(text, b, &QPushButton::click);
    QObject::connect(action, &QAction::changed, b, [action, b] { b->setEnabled(action->isEnabled()); });
    return action;
}
QLabel *label(QBoxLayout *layout, QString text) {
    auto *l = new QLabel(text);
    l->setWordWrap(true);
    l->setTextFormat(Qt::PlainText);
    layout->addWidget(l);
    return l;
}
void title(QVBoxLayout *layout, QString text) {
    auto *l = label(layout, text);
    auto f = l->font();
    f.setBold(true);
    l->setFont(f);
    l->setContentsMargins(0, 5, 0, 1);
}
QComboBox *combo(QBoxLayout *layout, QStringList items, QString name) {
    auto *c = new QComboBox;
    c->addItems(items);
    layout->addWidget(c);
    c->setAccessibleName(name);
    c->setToolTip(name);
    c->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    c->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    c->setFocusPolicy(Qt::StrongFocus);
    return c;
}
QCheckBox *check(QBoxLayout *layout, QString name, bool active = false) {
    auto *c = new QCheckBox(name);
    layout->addWidget(c);
    c->setChecked(active);
    c->setFocusPolicy(Qt::StrongFocus);
    return c;
}
QDoubleSpinBox *number(QBoxLayout *layout, QString text, double initial = 0, double min = -1000000,
                       double max = 1000000, int decimals = 3) {
    auto *h = row(layout);
    auto *l = label(h, text);
    l->setWordWrap(false);
    h->addStretch();
    auto *s = new QDoubleSpinBox;
    s->setDecimals(decimals);
    s->setRange(min, max);
    s->setValue(initial);
    s->setSingleStep(decimals ? .1 : 1);
    s->setMinimumWidth(75);
    s->setMaximumWidth(110);
    s->setKeyboardTracking(false);
    s->setAccessibleName(text);
    s->setFocusPolicy(Qt::StrongFocus);
    h->addWidget(s);
    return s;
}
QVBoxLayout *panel(QStackedWidget *stack) {
    auto *scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto *body = new QWidget;
    scroll->setWidget(body);
    auto *v = new QVBoxLayout(body);
    v->setContentsMargins(9, 5, 9, 9);
    v->setSpacing(5);
    stack->addWidget(scroll);
    return v;
}
const QStringList sides{"8", "16", "32", "64", "96", "128"}, directions{"1", "4", "8"}, axes{"X", "Y", "Z"};
QImage blank(int n) {
    QImage result(n, n, QImage::Format_ARGB32);
    result.fill(Qt::transparent);
    return result;
}
bool confirm(QWidget *host, QString message) {
    return QMessageBox::question(host, "Asset Editor", message, QMessageBox::Yes | QMessageBox::Cancel,
                                 QMessageBox::Cancel) == QMessageBox::Yes;
}
} // namespace
Workspace::Workspace(QWidget *host, const Library &source, QString key, int object)
    : QMainWindow(host), library(source), initialKey(key), instance(object) {
    setWindowFlags(Qt::Widget);
    setObjectName("AssetWorkspace");
    setAutoFillBackground(true);
    setFocusPolicy(Qt::StrongFocus);
    setDockNestingEnabled(true);
    canvas = new Canvas(this);
    setCentralWidget(canvas);
    auto *file = menuBar()->addMenu("&File");
    auto *fresh = file->addAction(icon(Icon::New), "New", this, [this] {
        if (discard()) load(nullptr);
    });
    file->addAction(icon(Icon::Mesh), "Generate Asset…", this, &Workspace::startGenerator);
    auto *open = file->addAction(icon(Icon::Open), "Open Library Asset…", this, [this] {
        QDialog dialog(this);
        dialog.setWindowTitle("Open Library Asset");
        auto *body = new QVBoxLayout(&dialog);
        auto *browser = new AssetCatalog(false); // Walkable surfaces use the Terrain Editor.
        body->addWidget(browser);
        browser->assets->setDragEnabled(false);
        browser->refresh(library, currentKey);
        auto *buttons = new QDialogButtonBox(QDialogButtonBox::Open | QDialogButtonBox::Cancel);
        body->addWidget(buttons);
        auto *accept = buttons->button(QDialogButtonBox::Open);
        accept->setAutoDefault(false);
        accept->setEnabled(browser->assets->currentItem() != nullptr);
        if (destination) {
            browser->enableMenu(*destination, [&dialog](QMenu &menu, const QString &) {
                menu.setDefaultAction(menu.addAction(icon(Icon::Open), "Open", &dialog, &QDialog::accept));
            });
        }
        connect(browser->assets, &QListWidget::currentItemChanged, accept,
                [accept](QListWidgetItem *item) { accept->setEnabled(item != nullptr); });
        connect(browser->assets, &QListWidget::itemActivated, &dialog, &QDialog::accept);
        connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
        connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
        dialog.resize(380, 480);
        browser->focusSearch();
        if (!dialog.exec()) return;
        auto it = library.constFind(browser->assets->currentKey());
        if (it != library.cend() && discard()) load(&it.value(), it.key());
    });
    open->setEnabled(!library.isEmpty());
    blenderAction = file->addAction(blenderIcon(), "Edit in Blender…", this, &Workspace::editInBlender);
    file->addSeparator();
    projectAction = file->addAction(icon(Icon::Save), "Save Project…", this, [this] { exportFile(true); });
    libraryAction = file->addAction(viewportIcon(ViewportIcon::Library), "Save to Library", this, &Workspace::saveAsset);
    libraryAction->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_S));
    exportAction = file->addAction(icon(Icon::Export), "Export…", this, [this] { exportFile(false); });
    file->addSeparator();
    file->addAction("Return to Scene", this, [this] { leave(); });
    auto *edit = menuBar()->addMenu("&Edit");
    undo = edit->addAction(icon(Icon::Undo), "Undo", this, [this] { history(false); });
    redo = edit->addAction(icon(Icon::Redo), "Redo", this, [this] { history(true); });
    undo->setShortcuts(QKeySequence::Undo);
    redo->setShortcuts(QKeySequence::Redo);
    for (auto *action : {undo, redo})
        action->setToolTip(action->text() + " (" + action->shortcut().toString(QKeySequence::NativeText) + ")");
    auto *viewMenu = menuBar()->addMenu("&View");
    auto *help = menuBar()->addMenu("&Help");
    showGuide = help->addAction("Asset Editor Guide", this, [this] {
        if (!guide)
            guide = new CanvasPanel(this, "Help", "AssetHelp", createHelpReader(this, "24-asset-editor.html"),
                                    CanvasPanel::Position::Help);
        guide->open();
    });
    showGuide->setShortcut(QKeySequence::HelpContents);
    StudioLog::addMenuActions(help);
    projectAction->setShortcut(QKeySequence::Save);
    auto *document = new QWidget;
    auto *top = new QHBoxLayout(document);
    top->setContentsMargins(0, 1, 6, 1);
    top->setAlignment(Qt::AlignRight);
    top->setSpacing(3);
    for (auto *action : {fresh, open, projectAction, exportAction, blenderAction})
        actionButton(top, action);
    top->addSpacing(5);
    for (auto *action : {undo, redo})
        actionButton(top, action);
    top->addSpacing(8);
    heading = label(top, "Asset Editor");
    heading->setObjectName("PanelHeading");
    heading->setWordWrap(false);
    heading->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Preferred);
    name = new QLineEdit;
    name->setAccessibleName("Asset name");
    name->setMaxLength(255);
    name->setFixedWidth(185);
    top->addWidget(name);
    apply = combo(top, {"Save as new asset"}, "Apply changes");
    apply->setFixedWidth(fontMetrics().horizontalAdvance("Apply to all matching objects") + 42);
    if (instance >= 0) {
        apply->addItems({"Apply to this object", "Apply to all matching objects"});
        apply->setCurrentIndex(1);
        apply->setToolTip("Only matching unlocked free props in this scene are updated.");
    }
    back = new QToolButton;
    back->setText("Return to Scene");
    back->setToolTip(back->text());
    back->setAccessibleName(back->text());
    back->setIcon(icon(Icon::Return));
    back->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    connect(back, &QToolButton::clicked, this, [this] { leave(); });
    top->addWidget(back);
    menuBar()->setCornerWidget(document);
    auto *root = new QWidget;
    auto *bar = new QHBoxLayout(root);
    bar->setContentsMargins(4, 3, 4, 3);
    bar->setSpacing(3);
    camera = combo(
        bar,
        {"Perspective", "Orthographic", "Top", "Left", "Front", "Quad View", "Right", "Back", "Bottom", "Isometric"},
        "Camera");
    camera->setFixedWidth(fontMetrics().horizontalAdvance("Orthographic") + 35);
    direction = combo(bar, {}, "Billboard direction");
    direction->setFixedWidth(camera->width());
    connect(direction, &QComboBox::currentIndexChanged, this, [this](int i) {
        if (!syncing && i >= 0) {
            state.direction = i;
            updateUi();
        }
    });
    connect(camera, &QComboBox::currentIndexChanged, this, [this](int i) {
        canvas->view = i;
        canvas->imageActive = false;
        canvas->update();
    });
    auto *pages = commandTabs(bar, tabs);
    for (auto text : {"Model", "Texture", "Animation", "Billboard"})
        tabs->addTab(text);
    bar->addStretch();
    bar->addWidget(commandDivider());
    save = new QToolButton;
    save->setObjectName("play");
    connect(save, &QToolButton::clicked, libraryAction, &QAction::trigger);
    save->setIcon(viewportIcon(ViewportIcon::Library, true));
    save->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    bar->addWidget(save);
    bar->addWidget(commandDivider());
    auto *panels = viewMenu->addMenu("Panels");
    panelButton = menuButton("Panels", panels, icon(Icon::Panels));
    panelButton->setToolTip("Panels");
    bar->addWidget(panelButton);
    auto *commands = addToolBar("Asset tools");
    commands->setObjectName("AssetTools");
    commands->setMovable(false);
    commands->addWidget(root);

    auto *toolsBody = new QWidget;
    auto *column = new QVBoxLayout(toolsBody);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(0);
    colors = new QWidget;
    auto *palette = new QVBoxLayout(colors);
    palette->setContentsMargins(9, 8, 9, 0);
    auto *colorRow = row(palette);
    swatch = button(colorRow, "Color…", [this] {
        auto c = QColorDialog::getColor(QColor::fromRgb(ink), this, "Paint color");
        if (c.isValid()) chooseColor(c.rgb());
    });
    auto *swatches = row(palette);
    swatches->setSpacing(2);
    for (QRgb c : {0x172b38u, 0x596473u, 0xa9bbc0u, 0xffffffu, 0xe45648u, 0xeb9639u, 0xffd25au, 0x8cc954u, 0x2da88du,
                   0x4295deu, 0x644dabu, 0xcb6594u}) {
        auto *b = button(swatches, "", [this, c] { chooseColor(c); });
        b->setAccessibleName(QColor(c).name());
        b->setToolTip(QColor(c).name());
        b->setFixedSize(15, 18);
        b->setStyleSheet("background:" + QColor(c).name() + ";border:1px solid #718189;border-radius:3px;");
    }
    column->addWidget(colors);
    left = new QStackedWidget;
    right = new QStackedWidget;
    column->addWidget(left);
    auto *modelTools = panel(left);
    generatorPanel = new QWidget;
    auto *generatorLayout = new QVBoxLayout(generatorPanel);
    generatorLayout->setContentsMargins(0, 0, 0, 0);
    generatorLayout->setSpacing(5);
    generatorUi(generatorLayout);
    modelTools->addWidget(generatorPanel);
    modelUi(commandPage(pages), modelTools, panel(right));
    pixelsUi(commandPage(pages), panel(left), panel(right), false);
    animationUi(commandPage(pages), panel(left), panel(right));
    pixelsUi(commandPage(pages), panel(left), panel(right), true);
    toolsPanel = new CanvasPanel(this, "Tools", "AssetToolsPanel", toolsBody, CanvasPanel::Position::Browser);
    inspector = new CanvasPanel(this, "Inspector", "AssetInspector", right, CanvasPanel::Position::Inspector);
    for (auto *panel : {toolsPanel, inspector}) {
        panels->addAction(panel->toggleAction());
        connect(panel->toggleAction(), &QAction::toggled, canvas, qOverload<>(&QWidget::update));
    }
    panels->addSeparator();
    panels->addAction("Restore Default Layout", this, &Workspace::resetPanels);
    context = new QToolButton(canvas);
    context->setObjectName("CanvasContext");
    connect(context, &QToolButton::clicked, this, [this] {
        QMenu menu(context);
        for (auto *panel : {toolsPanel, inspector})
            menu.addAction(panel->windowTitle(), panel, &CanvasPanel::open);
        menu.exec(context->mapToGlobal(QPoint(0, context->height())));
    });
    auto *nav = new QToolBar("Asset view tools");
    nav->setIconSize(QSize(22, 22));
    nav->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
    canvasOverlays(canvas, context, nav);
    orbit = nav->addAction(icon(Icon::Orbit), "Orbit");
    panView = nav->addAction(icon(Icon::Pan), "Pan");
    auto *navigation = new QActionGroup(this);
    navigation->setExclusionPolicy(QActionGroup::ExclusionPolicy::ExclusiveOptional);
    for (auto *action : {orbit, panView}) {
        action->setCheckable(true);
        navigation->addAction(action);
        viewMenu->addAction(action);
        connect(action, &QAction::toggled, this, [this] {
            // Suspend the edit tool during navigation. Restore it without resetting transform inputs.
            if (orbit->isChecked() || panView->isChecked()) {
                if (orbit->isChecked()) canvas->imageActive = false;
                if (auto *button = tools->checkedButton()) {
                    suspendedTool = tools->checkedId();
                    tools->setExclusive(false);
                    button->setChecked(false);
                    tools->setExclusive(true);
                }
                if (auto *action = brush->checkedAction()) {
                    suspendedBrush = action;
                    action->setChecked(false);
                }
            } else {
                if (!tools->checkedButton() && suspendedTool >= 0) {
                    QSignalBlocker blocker(tools);
                    tools->button(suspendedTool)->setChecked(true);
                }
                if (!brush->checkedAction() && suspendedBrush) suspendedBrush->setChecked(true);
                suspendedTool = -1;
                suspendedBrush = nullptr;
            }
            updateContext();
            canvas->update();
            canvas->setFocus();
        });
    }
    orbit->setToolTip("Orbit · Left-drag in 3D or hold Shift and middle-drag. Esc returns to editing.");
    panView->setToolTip("Pan · Left-drag or middle-drag. Esc returns to editing.");
    connect(tools, &QButtonGroup::idClicked, this, &Workspace::resetNavigation);
    connect(tools, &QButtonGroup::idToggled, this, [this](int, bool checked) {
        if (checked) resetNavigation();
    });
    nav->addSeparator();
    for (bool in : {true, false}) {
        nav->addAction(viewportIcon(in ? ViewportIcon::ZoomIn : ViewportIcon::ZoomOut), in ? "Zoom In" : "Zoom Out",
                       this, [this, in] { canvas->zoomBy(in ? 1.25 : .8, canvas->imageActive); });
    }
    frameSelection =
        nav->addAction(viewportIcon(ViewportIcon::Selection), "Frame Selection", this, [this] { canvas->fit(true); });
    nav->addAction(zoomToSceneIcon(), "Fit", this, [this] { canvas->fitActive(); });
    nav->addSeparator();
    auto *display = viewMenu->addMenu("Display");
    addShadingChoices(
        display, "assetWorkspace/shading", false,
        [this](auto mode) {
            canvas->shading = *mode;
            canvas->update();
        },
        "textured-edges");
    display->addSeparator();
    connect(display, &QMenu::aboutToShow, this, [this, shading = display->actions()] {
        for (auto *action : shading)
            action->setVisible(mode() != BillboardMode);
    });
    auto option = [this, display](QString name, bool checked = false) {
        auto *action = display->addAction(name);
        action->setCheckable(true);
        action->setChecked(checked);
        connect(action, &QAction::toggled, canvas, qOverload<>(&QWidget::update));
        return action;
    };
    grid = option("Show Grid", true);
    orientation = option("Orientation", true);
    vertexInfo = option("Vertex info");
    normals = option("Normals");
    lengths = option("Edge lengths");
    culling = option("Backface culling");
    uvOverlay = option("UV outlines", true);
    nav->addWidget(menuButton("Display", display));
    connect(xray, &QCheckBox::toggled, canvas, qOverload<>(&QWidget::update));
    connect(name, &QLineEdit::textChanged, this, &Workspace::updateContext);
    status = new QLabel;
    status->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    stats = new QLabel;
    statusBar()->addWidget(status, 1);
    statusBar()->addPermanentWidget(stats);
    auto *playbackBar = new QWidget;
    auto *r = new QHBoxLayout(playbackBar);
    r->setContentsMargins(2, 0, 2, 0);
    strip = nav->insertWidget(nav->actions().first(), playbackBar);

    playback.setTimerType(Qt::PreciseTimer);
    play = button(r, "Play", [this] {
        if (playback.isActive())
            playback.stop();
        else {
            if (mode() == BillboardMode && state.doc.sheet.frames.isEmpty()) return;
            if ((mode() == AnimationMode ? state.pose : state.frame) ==
                (mode() == AnimationMode ? state.doc.clip.poses.size() : state.doc.sheet.count()) - 1)
                setFrame(0);
            playback.start();
        }
        updateUi();
    });
    prev = button(r, "", [this] { step(-1); });
    prev->setIcon(icon(Icon::Previous));
    prev->setAccessibleName("Previous pose");
    prev->setToolTip("Previous pose");
    timeline = label(r, "");
    timeline->setWordWrap(false);
    timeline->setAlignment(Qt::AlignCenter);
    r->setStretchFactor(timeline, 1);
    next = button(r, "", [this] { step(1); });
    next->setIcon(icon(Icon::Next));
    next->setAccessibleName("Next pose");
    next->setToolTip("Next pose");
    connect(&playback, &QTimer::timeout, this, [this] {
        bool a = mode() == AnimationMode;
        if (!(a ? state.doc.clip.loop : state.doc.sheet.loop) &&
            (a ? state.pose : state.frame) + 1 >= (a ? state.doc.clip.poses.size() : state.doc.sheet.count())) {
            playback.stop();
            updateUi();
        } else
            step(1);
    });
    connect(tabs, &QTabBar::currentChanged, this, [this](int) {
        resetNavigation();
        playback.stop();
        canvas->imageActive = mode() == TextureMode || mode() == BillboardMode;
        canvas->zoom = 1;
        canvas->pan = {};
        chooseColor(ink);
        if (hasTarget) {
            const bool convert = mode() == BillboardMode && library.value(initialKey).billboard.isEmpty();
            apply->setCurrentIndex(convert ? conversionScope : lastScope);
        }
        updateUi();
        if (mode() == TextureMode && state.doc.mapped) reportUVs();
    });
    connect(apply, &QComboBox::activated, this, [this](int index) {
        if (mode() == BillboardMode && library.value(initialKey).billboard.isEmpty()) conversionScope = index;
        else lastScope = index;
    });
    chooseColor(ink);
    auto it = library.constFind(key);
    load(it == library.cend() ? nullptr : &it.value(), key);
}
Mode Workspace::mode() const {
    return Mode(tabs->currentIndex());
}
QString Workspace::paintTool() const {
    auto *action = brush->checkedAction();
    return action ? action->text() : suspendedBrush->text();
}
void Workspace::resetNavigation() {
    orbit->setChecked(false);
    panView->setChecked(false);
}
void Workspace::updateContext() {
    QString tool = mode() == ModelMode       ? (tools->checkedButton() ? tools->checkedButton()->text() : "Select")
                   : mode() == AnimationMode ? state.doc.clip.parts[state.part].name
                                             : paintTool();
    if (orbit->isChecked()) tool = "Orbit";
    if (panView->isChecked()) tool = "Pan";
    context->setText(tool + "  ·  " + fontMetrics().elidedText(name->text(), Qt::ElideRight, 140) + "  ▾");
}
void Workspace::sizePanels() {
    static constexpr int toolHeights[] = {486, 224, 532, 382};
    static constexpr int inspectorHeights[] = {368, 524, 504, 390};
    toolsPanel->setDefaultSize({244, toolHeights[mode()]});
    inspector->setDefaultSize({248, inspectorHeights[mode()]});
}
void Workspace::resetPanels() {
    if (guide) guide->resetPanel();
    for (auto *panel : {toolsPanel, inspector}) {
        panel->resetPanel();
        panel->toggleAction()->setChecked(true);
    }
    sizePanels();
}
QString Workspace::run(Library &target) {
    destination = &target;
    auto focus = QPointer<QWidget>(QApplication::focusWidget());
    setGeometry(parentWidget()->rect());
    show();
    raise();
    QSettings settings("PicoGameEngine", "SceneStudio");
    settings.beginGroup("assetWorkspace");
    resetPanels();
    for (auto *panel : {toolsPanel, inspector})
        panel->restore(settings.value(panel->objectName()).toMap());
    restoreState(settings.value("layout").toByteArray(), 1);
    sizePanels();
    canvas->setFocus();
    qApp->installEventFilter(this);
    loop.exec();
    qApp->removeEventFilter(this);
    playback.stop();
    for (auto *panel : {toolsPanel, inspector})
        settings.setValue(panel->objectName(), panel->state());
    settings.setValue("layout", saveState(1));
    hide();
    if (focus) focus->setFocus();
    return savedKey;
}
void Workspace::resizeEvent(QResizeEvent *event) {
    QMainWindow::resizeEvent(event);
    bool compact = width() < 1080;
    heading->setVisible(!compact);
    back->setToolButtonStyle(compact ? Qt::ToolButtonIconOnly : Qt::ToolButtonTextBesideIcon);
    save->setToolButtonStyle(compact ? Qt::ToolButtonIconOnly : Qt::ToolButtonTextBesideIcon);
    panelButton->setToolButtonStyle(width() < 1120 ? Qt::ToolButtonIconOnly : Qt::ToolButtonTextBesideIcon);
    name->setFixedWidth(width() < 1120 ? 128 : 185);
    for (auto *b : findChildren<QPushButton *>()) {
        int expandAt = b->property("expandAt").toInt();
        if (expandAt) b->setMaximumWidth(width() < expandAt ? b->minimumSizeHint().width() : QWIDGETSIZE_MAX);
    }
}
bool Workspace::eventFilter(QObject *o, QEvent *e) {
    if (o == canvas && (e->type() == QEvent::Resize || e->type() == QEvent::Move)) {
        for (auto *panel : {toolsPanel, inspector, guide})
            if (panel) panel->fitToCanvas();
    }
    if ((o == toolsPanel || o == inspector) && (e->type() == QEvent::Resize || e->type() == QEvent::Move))
        canvas->update();
    if (o == parentWidget()) {
        if (e->type() == QEvent::WindowDeactivate && !canvas->before && canvas->gesture != Canvas::Idle)
            canvas->stopGesture();
        if (e->type() == QEvent::Resize) setGeometry(parentWidget()->rect());
        if (e->type() == QEvent::Close) {
            e->ignore();
            if (cancelBlender) cancelBlender->click();
            else leave();
            return true;
        }
    }
    if (!isVisible() || QApplication::activeModalWidget() || QApplication::activePopupWidget()) return false;
    auto *widget = qobject_cast<QWidget *>(o);
    if (widget && widget != this && !isAncestorOf(widget) && parentWidget()->isAncestorOf(widget)) {
        if (e->type() == QEvent::MouseButtonPress || e->type() == QEvent::Wheel || e->type() == QEvent::KeyPress)
            return true;
    }
    if (e->type() == QEvent::Shortcut && (!widget || !isAncestorOf(widget))) return true;
    if (e->type() == QEvent::ShortcutOverride && widget && (widget == this || isAncestorOf(widget))) {
        e->accept();
        return true;
    }
    if (e->type() == QEvent::KeyPress && widget && (widget == this || isAncestorOf(widget))) {
        auto *k = static_cast<QKeyEvent *>(e);
        if (cancelBlender) {
            if (k->key() != Qt::Key_Escape) return false;
            if (!k->isAutoRepeat()) cancelBlender->click();
            return true;
        }
        if (canvas->before) {
            if (k->key() == Qt::Key_Escape) {
                state = *canvas->before;
                canvas->before.reset();
                canvas->gizmo.release();
                canvas->stopGesture();
                updateUi();
            }
            return true;
        }
        if (k->matches(QKeySequence::Undo) || k->matches(QKeySequence::Redo)) {
            auto *focus = QApplication::focusWidget();
            if (qobject_cast<QLineEdit *>(focus) || qobject_cast<QAbstractSpinBox *>(focus))
                return widget != focus && !focus->isAncestorOf(widget);
        }
        if (k->matches(QKeySequence::Undo))
            history(false);
        else if (k->matches(QKeySequence::Redo))
            history(true);
        else if (k->matches(QKeySequence::Save)) {
            if (mode() == BillboardMode)
                message(projectAction->toolTip());
            else
                projectAction->trigger();
        } else if (QKeySequence(k->keyCombination()) == libraryAction->shortcut())
            libraryAction->trigger();
        else if (k->key() == Qt::Key_F1)
            showGuide->trigger();
        else if (k->key() == Qt::Key_Escape) {
            if (guide && guide->isVisible()) {
                guide->toggleAction()->setChecked(false);
                canvas->setFocus();
            } else if (canvas->gesture != Canvas::Idle || orbit->isChecked() || panView->isChecked()) {
                canvas->stopGesture();
                resetNavigation();
            } else if (playback.isActive()) {
                playback.stop();
                updateUi();
            } else
                leave();
        } else
            return false;
        return true;
    }
    return false;
}
void Workspace::startGenerator() {
    if (!discard()) return;
    load(nullptr);
    regenerate(generators().first().defaults());
    toolsPanel->open();
}

void Workspace::regenerate(QJsonObject recipe) {
    if (syncing || recipe == state.doc.generator || !generatorFor(recipe)) return;
    playback.stop();
    State before = state;
    state = State{};
    state.doc = generate(recipe);
    state.suggestedName = recipe["kind"].toString() + " " + QString::number(recipe["seed"].toInt());
    displayedPart = -1;
    canvas->fit();
    record(std::move(before), true);
}

void Workspace::generatorUi(QVBoxLayout *layout) {
    title(layout, "Procedural Generator");
    auto *kind = combo(layout, {}, "Generator");
    kind->setObjectName("GeneratorKind");
    auto *seed = number(layout, "Seed", 42, 0, 999999, 0);
    seed->setObjectName("GeneratorSeed");
    auto *actions = row(layout);
    button(actions, "Randomize", [seed] {
        seed->setValue((int(seed->value()) + QRandomGenerator::global()->bounded(1, 1000000)) % 1000000);
    });
    auto *presets = new QMenu(this);
    presets->setObjectName("GeneratorPresets");
    auto *presetButton = new QPushButton("Presets");
    presetButton->setMenu(presets);
    actions->addWidget(presetButton);
    connect(presets, &QMenu::aboutToShow, this, [this, presets] {
        presets->clear();
        const QString path = "assetWorkspace/generatorPresets";
        const auto saved = QSettings("PicoGameEngine", "SceneStudio").value(path).toMap();
        presets->addAction("Save Preset…", this, [this, path, saved]() {
            auto text = QInputDialog::getText(this, "Save Preset", "Preset name").trimmed();
            if (text.isEmpty()) return;
            if (saved.contains(text) && !confirm(this, "Replace this preset?")) return;
            auto entries = saved;
            entries.insert(text, state.doc.generator.toVariantMap());
            QSettings("PicoGameEngine", "SceneStudio").setValue(path, entries);
        });
        presets->addAction("Reset to Defaults", this, [this] {
            if (auto *g = generatorFor(state.doc.generator)) regenerate(g->defaults());
        });
        presets->addSeparator();
        for (auto it = saved.cbegin(); it != saved.cend(); ++it) {
            auto recipe = QJsonObject::fromVariantMap(it.value().toMap());
            if (auto *g = generatorFor(recipe))
                presets->addAction(g->name + " · " + QString(it.key()).replace("&", "&&"),
                                   this, [this, recipe] { regenerate(recipe); });
        }
    });
    auto update = [this](const QString &field, QJsonValue value) {
        if (syncing || state.doc.generator.isEmpty()) return;
        auto recipe = state.doc.generator;
        recipe.insert(field, value);
        regenerate(recipe);
    };
    connect(kind, &QComboBox::activated, this, [this, seed](int index) {
        regenerate(generators().at(index).defaults(int(seed->value())));
    });
    connect(seed, &QDoubleSpinBox::valueChanged, this, [update](double value) { update("seed", value); });
    auto *forms = new QStackedWidget;
    QVector<std::function<void(const QJsonObject &)>> refresh;
    layout->addWidget(forms);
    for (const auto &g : generators()) {
        kind->addItem(g.name);
        auto *page = new QWidget;
        forms->addWidget(page);
        auto *fields = new QVBoxLayout(page);
        fields->setContentsMargins(0, 0, 0, 0);
        fields->setSpacing(4);
        for (const auto &p : g.fields) {
            if (p.choices.isEmpty()) {
                auto *box = number(fields, p.label, p.initial, p.minimum, p.maximum, p.decimals);
                connect(box, &QDoubleSpinBox::valueChanged, this,
                        [update, key = p.key](double v) { update(key, v); });
                box->setObjectName(p.key);
                refresh << [box, key = p.key, page, forms](const QJsonObject &r) {
                    if (forms->currentWidget() == page) box->setValue(r[key].toDouble());
                };
            } else {
                auto *line = row(fields);
                label(line, p.label);
                auto *box = combo(line, p.choices, p.label);
                connect(box, &QComboBox::activated, this, [update, key = p.key](int v) { update(key, v); });
                box->setObjectName(p.key);
                refresh << [box, key = p.key, page, forms](const QJsonObject &r) {
                    if (forms->currentWidget() == page) box->setCurrentIndex(r[key].toInt());
                };
            }
        }
    }
    auto *uv = check(layout, "Generate UVs", true);
    connect(uv, &QCheckBox::toggled, this, [update](bool on) { update("uv", on); });
    auto *estimate = label(layout, {});
    button(layout, "Bake to Mesh", [this] { change([this] { state.pick.all(state.doc.mesh); }); })
        ->setToolTip("Finish generating and edit the mesh. Undo restores the controls.");
    label(layout, "Manual edits bake the mesh. Save first to keep a reusable generator.");
    syncGenerator = [this, kind, seed, forms, uv, estimate, refresh] {
        const auto &r = state.doc.generator;
        kind->setCurrentText(r["kind"].toString());
        seed->setValue(r["seed"].toInt());
        forms->setCurrentIndex(kind->currentIndex());
        for (const auto &field : refresh) field(r);
        uv->setChecked(r["uv"].toBool());
        int count = state.doc.mesh.size();
        estimate->setText(QString("%1 triangles · %2 KiB raw").arg(count)
                          .arg(count * (state.doc.mapped ? 64 : 40) / 1024., 0, 'f', 1));
        estimate->setToolTip("Mesh and UV bytes before compression. Runtime memory varies by target.");
    };
}

void Workspace::load(const Asset *asset, QString key) {
    resetNavigation();
    playback.stop();
    state = State{};
    displayedPart = -1;
    canvas->zoom = 1;
    canvas->pan = {};
    past.clear();
    future.clear();
    clean = revision = 0;
    if (asset)
        state.doc = Document::fromAsset(*asset);
    else
        primitive(state.doc.mesh, "Box", 1, {}, 0xffff);
    apply->setCurrentIndex(key == initialKey && instance >= 0 ? 1 : 0);
    hasTarget = key == initialKey && instance >= 0;
    currentKey = key;
    lastScope = 1;
    conversionScope = 0;
    savedName = asset ? asset->name + " copy" : "New asset";
    state.suggestedName = savedName;
    name->setText(savedName);
    tools->button(0)->setChecked(true);
    for (auto *value : values)
        value->setValue(0);
    syncTextureSize();
    syncSheetControls();
    if (state.doc.generator.isEmpty()) state.pick.all(state.doc.mesh);
    tabs->setCurrentIndex(asset && !asset->billboard.isEmpty() ? BillboardMode : ModelMode);
    canvas->fit();
    updateUi();
}
bool Workspace::discard() {
    return (revision == clean && name->text() == savedName) || confirm(this, "Discard unsaved asset changes?");
}
void Workspace::leave() {
    if (discard()) loop.quit();
}
void Workspace::message(const QString &s) {
    status->setText(s);
    status->setToolTip(s);
}
void Workspace::record(State before, bool generated) {
    if (!generated) state.doc.generator = {};
    else if (name->text() == before.suggestedName) name->setText(state.suggestedName);
    if (before.doc.mesh.size() != state.doc.mesh.size()) state.uvPick.reset();
    if (mode() != BillboardMode) {
        state.modelEdited = true;
        if (state.baked) state.staleBake = true;
    }
    if (clean > revision) clean = -1;
    past << std::move(before);
    if (past.size() > 50) past.removeFirst();
    future.clear();
    revision++;
    updateUi();
}
void Workspace::change(const std::function<void()> &fn) {
    playback.stop();
    State old = state;
    try {
        fn();
        record(old);
    } catch (const QString &error) {
        state = old;
        qWarning().noquote() << "Asset edit cancelled:" << error;
        updateUi();
        message(error);
    }
}
void Workspace::history(bool forward) {
    playback.stop();
    auto &src = forward ? future : past;
    if (src.isEmpty()) return;
    (forward ? past : future) << state;
    bool generating = !state.doc.generator.isEmpty() || !src.last().doc.generator.isEmpty();
    if (generating && name->text() == state.suggestedName) name->setText(src.last().suggestedName);
    state = src.takeLast();
    if (generating) canvas->fit();
    syncTextureSize();
    syncSheetControls();
    displayedPart = -1;
    revision += forward ? 1 : -1;
    updateUi();
}
void Workspace::chooseColor(QRgb c) {
    ink = QColor::fromRgb(c).rgb();
    const bool bb = mode() == BillboardMode;
    const int code = bb ? pack332(ink) : pack565(ink);
    QRgb preview = bb ? unpack332(code) : unpack565(code);
    swatch->setStyleSheet("background:" + QColor(preview).name() +
                          "; color:" + QString(qGray(preview) > 130 ? "black" : "white") + ";");
    swatch->setText(QString(bb ? "RGB332 · %1" : "RGB565 · %1").arg(code, bb ? 2 : 4, 16, QChar('0')).toUpper());
    swatch->setToolTip("Choose paint color");
}
Pick &Workspace::currentPick() {
    if (mode() != TextureMode) return state.pick;
    if (!state.uvPick) state.uvPick = Pick{Triangles, {}};
    return *state.uvPick;
}
void Workspace::limitSelection() {
    if (mode() != ModelMode || state.isolation.isEmpty()) return;
    state.pick.items.removeIf(
        [this](int k) { return !state.isolation.contains(state.pick.mode >= Edges ? k / 3 : k); });
}
void Workspace::useTool(const QString &type) {
    if (!state.isolation.isEmpty() &&
        !QStringList{"Paint faces", "Wireframe", "Flip winding", "Recalculate normals"}.contains(type)) {
        message("Show all faces before changing topology.");
        return;
    }
    change([&] { modelTool(state.doc, state.pick, type, amount->value(), axis->currentIndex(), pack565(ink)); });
}

void Workspace::modelUi(QHBoxLayout *page, QVBoxLayout *l, QVBoxLayout *r) {
    auto *create = commandGroup(page, "Create");
    primitiveType = combo(create,
                          {"Box", "Plane", "Triangle", "Pyramid", "Cone", "Torus", "Sphere", "Cylinder", "Capsule",
                           "Wedge", "Octahedron"},
                          "Primitive");
    primitiveType->setFixedWidth(fontMetrics().horizontalAdvance("Octahedron") + 34);
    primitiveSize = number(create, "Size", 1, .001, 10000);
    primitiveSize->setFixedWidth(78);
    for (bool replace : {false, true})
        command(create, replace ? icon(Icon::Replace) : viewportIcon(ViewportIcon::AddAsset),
                replace ? "Replace" : "Add", replace ? 1280 : 1180,
                [this, replace] {
                    change([&] {
                        auto &m = state.doc.mesh;
                        require(!state.doc.clip.active(), "Clear parts and poses before adding geometry.");
                        require(state.isolation.isEmpty(), "Show all faces before adding geometry.");
                        if (replace) {
                            m.clear();
                            state.uvPick.reset();
                            state.doc.pivot.reset();
                        }
                        int start = m.size();
                        V origin = replace ? V() : V(values[0]->value(), values[1]->value(), values[2]->value());
                        primitive(m, primitiveType->currentText(), primitiveSize->value(), origin, pack565(ink));
                        state.pick = {Triangles, {}};
                        for (int i = start; i < m.size(); i++)
                            state.pick.items.insert(i);
                        canvas->fit();
                    });
                })
            ->setToolTip(replace ? "Replace the entire model" : "Add at the X, Y, Z values in Inspector");
    auto *modify = commandGroup(page, "Modify");
    auto *select = commandGroup(page, "Select");
    tools = new QButtonGroup(this);
    auto addTool = [&](QHBoxLayout *group, int id, const QString &name, ViewportIcon icon) {
        auto *b = new CompactCommand(viewportIcon(icon), name);
        b->setCheckable(true);
        b->setFocusPolicy(Qt::NoFocus);
        tools->addButton(b, id);
        group->addWidget(b);
    };
    addTool(modify, 1, "Move", ViewportIcon::Move);
    addTool(modify, 2, "Rotate", ViewportIcon::Rotate);
    addTool(modify, 3, "Scale", ViewportIcon::Scale);
    addTool(select, 0, "Select", ViewportIcon::Box);
    selection = combo(select, {"Model", "Islands", "Quads", "Triangles", "Edges", "Vertices"}, "Selection mode");
    selection->setFixedWidth(fontMetrics().horizontalAdvance("Triangles") + 33);
    connect(selection, &QComboBox::currentIndexChanged, this, [this](int i) {
        if (syncing) return;
        resetNavigation();
        state.pick = {Selection(i), {}};
        if (!i) state.pick.all(state.doc.mesh);
        updateUi();
    });
    auto *snap = new QMenu("Snapping", this);
    auto *snapButton = iconMenu(modify, snap, Icon::Snap);
    auto *steps = new QActionGroup(snap);
    for (double step : {0., .01, .1, .25, .5, 1.}) {
        auto *choice =
            snap->addAction(step ? QString::number(step) + " units" : "Off", this, [this, step, snapButton] {
                snapStep = step;
                canvas->gizmo.angleStep = step ? 15 : 0;
                snapButton->setChecked(step > 0);
                snapButton->setToolTip(step ? QString("Snap movement to %1 units and rotation to 15°").arg(step)
                                            : "Snapping");
            });
        choice->setCheckable(true);
        steps->addAction(choice);
        choice->setChecked(!step);
    }
    snapButton->setCheckable(true);
    auto *mesh = new QMenu("Mesh tools", this);
    iconMenu(modify, mesh, Icon::Mesh);
    auto *paintFaces = command(modify, icon(Icon::Paint), "Paint faces", 1360, [this] { useTool("Paint faces"); });
    paintFaces->setToolTip("Paint faces with the color in Tools");
    auto *selectionMenu = mesh->addMenu("Selection");
    title(l, "Selection");
    auto *sel = row(l);
    panelCommand(selectionMenu, sel, "All", [this] {
        state.pick.all(state.doc.mesh);
        updateUi();
    });
    panelCommand(selectionMenu, sel, "None", [this] {
        state.pick.items.clear();
        updateUi();
    });
    panelCommand(selectionMenu, sel, "Invert", [this] {
        auto old = state.pick.items;
        state.pick.all(state.doc.mesh);
        state.pick.items.subtract(old);
        updateUi();
    });
    isolate = button(l, "Isolate selection", [this] {
        if (state.isolation.isEmpty()) {
            state.isolation = state.pick.faces(state.doc.mesh);
            if (state.isolation.isEmpty()) {
                message("Select faces to isolate.");
                return;
            }
        } else
            state.isolation.clear();
        updateUi();
    });
    linked = check(l, "Linked vertices", true);
    xray = check(l, "X-ray selection");
    auto *isolateAction = selectionMenu->addAction(isolate->text(), isolate, &QPushButton::click);
    connect(selectionMenu, &QMenu::aboutToShow, this,
            [this, isolateAction] { isolateAction->setText(isolate->text()); });
    auto *pivotMenu = mesh->addMenu("Pivot");
    pivotMenu->addAction("Show Inspector", this, [this] { inspector->open(); });
    mesh->addSeparator();
    title(l, "Mesh tools");
    operation = combo(l,
                      {"Extrude",
                       "Inset",
                       "Mirror",
                       "Duplicate",
                       "Delete",
                       "Merge Vertices",
                       "Face from vertices",
                       "Subdivide",
                       "Bevel",
                       "Fill Hole",
                       "Bridge",
                       "Join as Quad",
                       "Split into Triangles",
                       "Wireframe",
                       "Flip winding",
                       "Recalculate normals",
                       "Cleanup",
                       "Decimate",
                       "Union",
                       "Difference",
                       "Intersection"},
                      "Operation");
    for (int i = 0; i < operation->count(); ++i) {
        auto *action = mesh->addAction(operation->itemText(i), this, [this, i] {
            operation->setCurrentIndex(i);
            toolsPanel->open();
            if (auto *scroll = qobject_cast<QScrollArea *>(left->currentWidget()))
                scroll->ensureWidgetVisible(operation, 0, 110);
            operation->setFocus();
        });
        action->setCheckable(true);
        connect(mesh, &QMenu::aboutToShow, action,
                [this, i, action] { action->setChecked(operation->currentIndex() == i); });
        if (i == 2 || i == 10 || i == 17) mesh->addSeparator();
    }
    amount = number(l, "Amount", .1, -10000, 10000);
    axis = combo(l, axes, "Mirror plane or duplicate axis");
    auto *hint = label(l, "Select a flat region. Amount is the distance.");
    connect(operation, &QComboBox::currentTextChanged, this, [this, hint](QString op) {
        QString text = "Select faces and apply.";
        if (op == "Extrude" || op == "Inset") text = "Select a flat region. Amount is the distance.";
        if (op == "Duplicate" || op == "Mirror")
            text = op == "Mirror" ? "Amount locates the mirror plane along the axis."
                                  : "Amount offsets the copy along the axis.";
        if (op == "Bevel") text = "Pick one shared edge. Amount is the width.";
        if (op == "Merge Vertices" || op == "Face from vertices") text = "Select vertices. Shift-click to add.";
        if (op == "Bridge" || op == "Fill Hole") text = "Select complete boundary loops using Edges.";
        if (op == "Union" || op == "Intersection" || op == "Difference")
            text = "Select solid A. The remaining faces form B. Difference cuts B from A.";
        if (op == "Decimate") {
            text = "Amount is the percentage to keep.";
            amount->setValue(50);
        } else if (amount->value() == 50)
            amount->setValue(.1);
        hint->setText(text);
    });
    button(l, "Apply tool", [this] { useTool(operation->currentText()); });
    l->addStretch();
    title(r, "Transform selection");

    for (int i = 0; i < 3; i++)
        values[i] = number(r, axes[i]);
    connect(tools, &QButtonGroup::idToggled, this, [this](int i, bool checked) {
        if (!checked) return;
        updateContext();
        if (i) canvas->gizmo.setTool(TransformTool(i - 1));
        for (auto *v : values)
            v->setValue(i == 3 ? 1 : 0);
        canvas->update();
    });
    auto xyz = [this] { return V(values[0]->value(), values[1]->value(), values[2]->value()); };
    button(r, "Apply transform", [this, xyz] {
        change([&] {
            int i = tools->checkedId();
            V v = xyz();
            auto &d = state.doc;
            require(i > 0 && !state.pick.items.isEmpty(), "Select geometry and choose Move, Rotate or Scale.");
            require(i != 3 || (v.x() && v.y() && v.z()), "Scale cannot be zero.");
            transform(d.mesh, state.pick, linked->isChecked(), d.pivot.value_or(state.pick.center(d.mesh)),
                      i == 1 ? v : V(), i == 2 ? QQuaternion::fromEulerAngles(v) : QQuaternion(),
                      i == 3 ? v : V(1, 1, 1));
        });
    });
    title(r, "Pivot");
    panelCommand(pivotMenu, r, "Set pivot from XYZ", [this, xyz] { change([&] { state.doc.pivot = xyz(); }); });
    panelCommand(pivotMenu, r, "Use selection center", [this] { change([&] { state.doc.pivot.reset(); }); });
    panelCommand(pivotMenu, r, "Center Object", [this] {
        change([&] {
            auto &d = state.doc;
            require(!d.clip.active(), "Clear animation before centering.");
            Pick all;
            all.all(d.mesh);
            V offset = -all.center(d.mesh);
            transform(d.mesh, all, false, {}, offset, {}, V(1, 1, 1));
            if (d.pivot) *d.pivot += offset;
            canvas->fit();
        });
    });
    r->addStretch();
}

void Workspace::pixelsUi(QHBoxLayout *page, QVBoxLayout *l, QVBoxLayout *r, bool billboard) {
    auto *create = commandGroup(page, "Create");
    auto *paint = commandGroup(page, "Paint");
    auto *images = commandGroup(page, "Image");
    if (!billboard) {
        brush = new QActionGroup(this);
        auto add = [this](Icon glyph, QString text) {
            auto *action = new QAction(icon(glyph), text, this);
            action->setCheckable(true);
            brush->addAction(action);
        };
        add(Icon::Pencil, "Pencil");
        add(Icon::Brush, "Brush");
        add(Icon::Fill, "Fill");
        add(Icon::Line, "Line");
        add(Icon::Rectangle, "Rectangle");
        add(Icon::Picker, "Picker");
        add(Icon::Eraser, "Eraser");
        brush->actions().first()->setChecked(true);
        connect(brush, &QActionGroup::triggered, this, [this] {
            resetNavigation();
            updateContext();
        });
    }
    for (auto *action : brush->actions())
        actionButton(paint, action)->setFixedWidth(29);
    auto *more = new QMenu(billboard ? "Frame" : "UV mapping", this);
    iconMenu(images, more, billboard ? Icon::Frames : Icon::UV);
    more->addAction("Show Inspector", this, [this] { inspector->open(); });
    more->addSeparator();
    auto *size = number(paint, "Size", 3, 1, 32, 0);
    size->setFixedWidth(75);
    page->addStretch();
    if (!billboard) {
        brushSize = size;
        title(l, "RGB565 texture");
        textureSize = combo(create, {"64 × 64", "128 × 64", "128 × 128"}, "Texture size");
        textureSize->setItemData(0, QSize(64, 64));
        textureSize->setItemData(1, QSize(128, 64));
        textureSize->setItemData(2, QSize(128, 128));
        textureSize->setFixedWidth(fontMetrics().horizontalAdvance("128 × 128") + 36);
        connect(textureSize, &QComboBox::currentIndexChanged, canvas, qOverload<>(&QWidget::update));
        command(create, icon(Icon::Texture), "New Texture", 0, [this] {
            if (!state.doc.texture.isNull() && !confirm(this, "Replace this texture?")) return;
            change([&] {
                auto &d = state.doc;
                ensureMapping();
                d.texture = QImage(textureSize->currentData().toSize(), QImage::Format_ARGB32);
                d.texture.fill(unpack565(pack565(ink)));
            });
            reportUVs();
        });

        title(r, "UV mapping");
        label(r, "Pick faces on the model. Shift-click to add. An empty selection maps the whole mesh.");
        auto ids = [this] {
            auto pick = currentPick();
            if (pick.items.isEmpty()) pick.all(state.doc.mesh);
            return pick.faces(state.doc.mesh);
        };
        auto *projection = combo(r, {"Box", "Planar X", "Planar Y", "Planar Z"}, "Projection");
        panelCommand(more, r, "Project UVs", [this, ids, projection] {
            change([&] {
                ensureMapping();
                project(state.doc.mesh, ids(), projection->currentIndex() - 1);
            });
            reportUVs();
        });
        uvMove[0] = number(r, "Move U", 0, -100, 100);
        uvMove[1] = number(r, "Move V", 0, -100, 100);
        uvAngle = number(r, "Rotate °", 0, -360, 360);
        uvScale = number(r, "Scale", 1, .001, 100);
        panelCommand(more, r, "Apply UV transform", [this, ids] {
            const auto before = revision;
            change([&] {
                auto selected = ids();
                require(!selected.isEmpty(), "Create a mesh first.");
                ensureMapping();
                UV center;
                for (int i : selected)
                    for (auto &v : state.doc.mesh[i].v)
                        center += v.uv;
                center /= 3 * selected.size();
                double a = qDegreesToRadians(uvAngle->value());
                for (int i : selected)
                    for (auto &v : state.doc.mesh[i].v) {
                        UV p = (v.uv - center) * uvScale->value();
                        v.uv = center + UV(cos(a) * p.x() - sin(a) * p.y() + uvMove[0]->value(),
                                           sin(a) * p.x() + cos(a) * p.y() + uvMove[1]->value());
                        require(qAbs(v.uv.x()) <= 1e6f && qAbs(v.uv.y()) <= 1e6f,
                                "UV transform cancelled. Reduce Scale or Move to keep coordinates within ±1,000,000.");
                    }
            });
            if (revision != before) reportUVs();
        });
        panelCommand(more, r, "Check UVs", [this] { reportUVs(); });
        panelCommand(more, r, "Clear face tint", [this, ids] {
            change([&] {
                for (int i : ids())
                    state.doc.mesh[i].color = 0xffff;
            });
        });
        title(r, "PicoCalc");
        button(r, "Bake to face colors", [this] {
            change([&] {
                require(!state.doc.mesh.isEmpty(), "Create a model first.");
                colorsFromTexture(state.doc.mesh, state.doc.texture);
                state.doc.texture = {};
                tabs->setCurrentIndex(ModelMode);
            });
        })->setToolTip("Replace the draft texture with average face colors. Use Undo to restore it.");
        label(r, "PicoCalc builds bake a copy automatically. This button changes your draft.");
    } else {
        connect(brushSize, &QDoubleSpinBox::valueChanged, size, &QDoubleSpinBox::setValue);
        connect(size, &QDoubleSpinBox::valueChanged, brushSize, &QDoubleSpinBox::setValue);
        title(l, "PWBB billboard");
        label(l, "Pixels per side");
        sheetSize = combo(l, sides, "Pixels per side");
        sheetSize->setCurrentIndex(2);
        label(l, "Directions");
        sheetViews = combo(l, directions, "Directions");
        command(create, icon(Icon::Billboard), "New Billboard", 0, [this] { newSheet(); });
        command(create, icon(Icon::Bake), "Bake from Model…", 1230, [this] { tabs->setCurrentIndex(AnimationMode); });
        title(l, "Direction");
        auto *arrows = row(l);
        for (int d : {-1, 1})
            directionSteps << button(arrows, d < 0 ? "Previous" : "Next", [this, d] {
                int n = state.doc.sheet.views;
                state.direction = (state.direction + d + n) % n;
                updateUi();
            });
        title(r, "Frame");
        duplicatePose = panelCommand(more, r, "Duplicate pose", [this] {
            change([&] {
                auto &b = state.doc.sheet;
                require(b.count() > 0 && b.count() < 8, "Use 1–8 poses.");
                auto copy = b.frames.mid(state.frame * b.views, b.views);
                int k = ++state.frame * b.views;
                for (auto &img : copy)
                    b.frames.insert(k++, img);
            });
        });
        deletePose = panelCommand(more, r, "Delete pose", [this] {
            change([&] {
                auto &b = state.doc.sheet;
                require(b.count() > 1, "Keep one pose.");
                b.frames.remove(state.frame * b.views, b.views);
                state.frame = qMin(state.frame, b.count() - 1);
            });
        });
        auto *copy = row(r);
        copyFrame = panelCommand(more, copy, "Copy", [this] {
            if (!state.doc.sheet.frames.isEmpty())
                clipboard = state.doc.sheet.frames[state.frame * state.doc.sheet.views + state.direction];
            updateUi();
        });
        pasteFrame = panelCommand(more, copy, "Paste", [this] {
            change([&] {
                auto &b = state.doc.sheet;
                require(b.count() && !clipboard.isNull(), "Create a billboard and copy a frame first.");
                b.frames[state.frame * b.views + state.direction] = clipboard.scaled(b.side(), b.side());
            });
        });
        mirrorFrame = panelCommand(more, r, "Mirror frame", [this] {
            change([&] {
                auto &b = state.doc.sheet;
                require(b.count(), "Create a billboard first.");
                auto &img = b.frames[state.frame * b.views + state.direction];
#if QT_VERSION >= QT_VERSION_CHECK(6, 9, 0)
                img.flip(Qt::Horizontal);
#else
            img=img.mirrored(true,false);
#endif
            });
        });
        title(r, "Playback");
        sheetSpeed = number(r, "FPS", 8, .001, 60);
        sheetLoop = check(r, "Loop", true);
        worldHeight = number(r, "Height", 1, .001, 100000);
        facing = number(r, "View zero °", 0, -360, 360);
        auto adjust = [this] {
            if (!syncing)
                change([&] {
                    auto &b = state.doc.sheet;
                    b.fps = sheetSpeed->value();
                    b.loop = sheetLoop->isChecked();
                    b.height = worldHeight->value();
                    b.facing = facing->value();
                });
        };
        for (auto *s : {sheetSpeed, worldHeight, facing})
            connect(s, &QDoubleSpinBox::valueChanged, this, adjust);
        connect(sheetLoop, &QCheckBox::clicked, this, adjust);
    }

    command(images, icon(Icon::Import), "Import image…", 1120, [this] { imageFile(false); });
    (billboard ? saveFrame : saveTexture) =
        command(images, icon(Icon::ImageSave), "Save image…", 1280, [this] { imageFile(true); });
    label(l, billboard ? "Paint RGB332 pixels. Right-drag clears the mask."
                       : "RGB565 has no alpha. Right-drag paints white.");
    label(l, "Wheel to zoom. Middle-drag to pan.");
    l->addStretch();
    r->addStretch();
}
void Workspace::ensureMapping() {
    auto &doc = state.doc;
    if (doc.mapped || !doc.texture.isNull()) return;
    Pick all;
    all.all(doc.mesh);
    project(doc.mesh, all.items);
    doc.mapped = true;
}
void Workspace::reportUVs() {
    message(state.doc.mapped ? checkUVs(state.doc.mesh) : "Choose Project UVs or create a texture first.");
}
void Workspace::syncTextureSize() {
    textureSize->setCurrentIndex(qMax(0, textureSize->findData(state.doc.texture.size())));
}
void Workspace::syncSheetControls() {
    const auto &sheet = state.doc.sheet;
    sheetSize->setCurrentText(QString::number(sheet.count() ? sheet.side() : 32));
    sheetViews->setCurrentText(QString::number(sheet.views));
}

void Workspace::newSheet() {
    if (!state.doc.sheet.frames.isEmpty() && !confirm(this, "Replace the billboard frames?")) return;
    change([&] {
        state.baked = state.staleBake = false;
        auto &b = state.doc.sheet;
        b.views = sheetViews->currentText().toInt();
        b.frames.fill(blank(sheetSize->currentText().toInt()), b.views);
        state.frame = state.direction = 0;
    });
}

void Workspace::animationUi(QHBoxLayout *page, QVBoxLayout *l, QVBoxLayout *r) {
    auto *parts = commandGroup(page, "Parts");
    auto *poses = commandGroup(page, "Poses");
    auto *motionGroup = commandGroup(page, "Motion");
    auto *bake = commandGroup(page, "Create");
    page->addStretch();
    title(l, "Parts");
    part = combo(l, {}, "Active part");
    connect(part, &QComboBox::currentIndexChanged, this, [this](int i) {
        if (!syncing && i >= 0) setPart(i);
    });
    command(parts, icon(Icon::Part), "Create from selection", 0, [this] {
        change([&] {
            auto &d = state.doc;
            auto &c = d.clip;
            auto ids = state.pick.faces(d.mesh);
            require(!ids.isEmpty() && c.parts.size() < 16, "Select faces in Model. Up to 16 parts are supported.");
            int n = c.parts.size();
            V p = state.pick.center(d.mesh);
            float lo = 1e20, hi = -lo;
            for (int i : ids) {
                require(!d.mesh[i].owner, "Select faces still belonging to Model.");
                d.mesh[i].owner = n;
                for (auto v : d.mesh[i].v) {
                    lo = qMin(lo, v.p.y());
                    hi = qMax(hi, v.p.y());
                }
            }
            p.setY(lo);
            c.parts.append(Part{QString("Part %1").arg(n), 0, p, qMax(.001f, hi - lo)});
            for (auto &pose : c.poses)
                pose.append(Motion{});
            state.part = n;
        });
    });
    partName = new QLineEdit;
    partName->setAccessibleName("Part name");
    l->addWidget(partName);
    label(l, "Attach to");
    parentPart = combo(l, {}, "Parent part");
    for (int i = 0; i < 3; i++)
        pivot[i] = number(l, "Pivot " + axes[i]);
    bendLength = number(l, "Length", 1, .001, 10000);
    button(l, "Update part", [this] {
        change([&] {
            auto &c = state.doc.clip;
            auto &p = c.parts[state.part];
            p.name = partName->text().trimmed();
            require(!p.name.isEmpty() && p.name.toUtf8().size() <= 32, "Use a part name up to 32 bytes.");
            for (int i = 0; i < c.parts.size(); i++)
                require(i == state.part || p.name != c.parts[i].name, "Use a unique part name.");
            int parent = parentPart->currentData().toInt();
            for (int i = parent; i >= 0; i = c.parts[i].parent)
                require(i != state.part, "Part parenting cannot form a cycle.");
            p.parent = parent;
            p.length = bendLength->value();
            for (int j = 0; j < 3; j++)
                p.pivot[j] = pivot[j]->value();
            displayedPart = -1;
        });
    });
    button(l, "Clear parts and poses", [this] {
        if (!confirm(this, "Reset the animation and all part assignments?")) return;
        change([&] {
            displayedPart = -1;
            state.doc.clip = {};
            state.pose = state.part = 0;
            for (auto &t : state.doc.mesh)
                t.owner = 0;
        });
    });

    command(poses, icon(Icon::Duplicate), "Duplicate", 0, [this] {
        change([&] {
            auto &p = state.doc.clip.poses;
            require(p.size() < 8, "Maximum eight poses.");
            auto copy = p.at(state.pose);
            p.insert(++state.pose, copy);
        });
    });
    command(poses, icon(Icon::Delete), "Delete", 0, [this] {
        change([&] {
            auto &p = state.doc.clip.poses;
            require(p.size() > 1, "Keep one pose.");
            p.removeAt(state.pose);
            state.pose = qMin(state.pose, int(p.size()) - 1);
        });
    });
    fps = number(l, "FPS", 8, .001, 60);
    clipLoop = check(l, "Loop", true);
    title(l, "Motion preset");
    motion = combo(l, {"Sway", "Bend", "Bob", "Spin", "Flap"}, "Motion");
    motionAxis = combo(l, axes, "Motion axis");
    motionAxis->setCurrentIndex(2);
    strength = number(l, "Strength", 20);
    phase = number(l, "Phase °");
    invert = check(l, "Invert motion");
    command(motionGroup, icon(Icon::Motion), "Apply motion", 0, [this] {
        change([&] {
            auto &c = state.doc.clip;
            if (c.poses.size() == 1) {
                auto first = c.poses.first();
                c.poses.fill(first, 8);
            }
            int n = c.poses.size();
            int axis = motionAxis->currentIndex();
            double a = strength->value() * (invert->isChecked() ? -1 : 1);
            for (int i = 0; i < n; i++) {
                double t = double(i) / (c.loop ? n : n - 1),
                       delta = a * sin(2 * M_PI * t + qDegreesToRadians(phase->value()));
                auto &m = c.poses[i][state.part];
                m = {};
                switch (motion->currentIndex()) {
                case 1:
                    m.bend[axis] = delta;
                    break;
                case 2:
                    m.move[axis] = delta;
                    break;
                case 3:
                    m.rotation[axis] = a * t + phase->value();
                    break;
                default:
                    m.rotation[axis] = delta;
                }
            }
        });
    });
    auto *mirrorAxis = combo(l, {"Mirror X", "Mirror Z"}, "Mirror motion axis");
    auto *mirrorTarget = number(l, "To part #", 2, 1, 15, 0);
    auto *offset = number(l, "Pose offset", 0, 0, 7, 0);
    command(motionGroup, icon(Icon::Mirror), "Mirror motion", 1120, [this, mirrorAxis, mirrorTarget, offset] {
        change([&] {
            auto &c = state.doc.clip;
            int axis = mirrorAxis->currentIndex() * 2, to = mirrorTarget->value(), shift = offset->value();
            require(state.part > 0 && to < c.parts.size() && to != state.part,
                    "Choose two different non-root parts.");
            for (int i = 0; i < c.poses.size(); i++) {
                auto m = c.poses[i][state.part];
                m.move[axis] *= -1;
                for (int j = 0; j < 3; j++)
                    if (j != axis) {
                        m.rotation[j] *= -1;
                        m.bend[j] *= -1;
                    }
                c.poses[(i + shift) % c.poses.size()][to] = m;
            }
            c.mirror = {{"source", state.part}, {"target", to}, {"axis", axis}, {"offset", shift}, {"enabled", true}};
        });
    });
    l->addStretch();
    title(r, "Bake billboard");
    auto *resRow = row(r);
    label(resRow, "Pixels");
    resolution = combo(resRow, sides, "Resolution");
    auto *viewsRow = row(r);
    label(viewsRow, "Views");
    views = combo(viewsRow, directions, "Number of views");
    auto *frontRow = row(r);
    label(frontRow, "Front");
    front = combo(frontRow, {"+X", "+Z", "−X", "−Z"}, "Front");
    elevation = number(r, "Elevation °", 15, -45, 75);
    animated = check(r, "All poses", true);
    limited = check(r, "Pixel palette", true);
    outline = check(r, "Outline");
    auto adjust = [this] {
        if (!syncing)
            change([&] {
                auto &c = state.doc.clip;
                c.fps = fps->value();
                c.loop = clipLoop->isChecked();
                c.side = resolution->currentText().toInt();
                c.views = views->currentText().toInt();
                c.front = front->currentIndex();
                c.elevation = elevation->value();
                c.animated = animated->isChecked();
                c.palette = limited->isChecked();
                c.outline = outline->isChecked();
            });
    };
    for (auto *s : {fps, elevation})
        connect(s, &QDoubleSpinBox::valueChanged, this, adjust);
    for (auto *c : {animated, clipLoop, limited, outline})
        connect(c, &QCheckBox::clicked, this, adjust);
    for (auto *c : {resolution, views, front})
        connect(c, &QComboBox::currentIndexChanged, this, adjust);
    command(bake, icon(Icon::Bake), "Bake in Studio", 0, [this] { bakeBillboard(false); });
    command(bake, blenderIcon(), "Bake in Blender…", 0, [this] { bakeBillboard(true); })
        ->setToolTip("Bake in Blender… · Render in the background, up to 64 pixels and 45° elevation.");
    title(r, "Pose transform");
    for (int i = 0; i < 12; i++) {
        bool scale = i >= 6 && i < 9;
        auto *s = number(r, QStringList{"Move ", "Rotate ", "Scale ", "Bend "}[i / 3] + axes[i % 3], scale ? 1 : 0,
                         scale ? .001 : -100000, scale ? 1000 : 100000);
        transforms[i] = s;
        connect(s, &QDoubleSpinBox::valueChanged, this, [this, i](double value) {
            if (syncing) return;
            change([&] {
                auto &m = state.doc.clip.poses[state.pose][state.part];
                V *fields[] = {&m.move, &m.rotation, &m.scale, &m.bend};
                (*fields[i / 3])[i % 3] = value;
            });
        });
    }
    r->addStretch();
}
void Workspace::bakeBillboard(bool blender) {
    playback.stop();
    updateUi();
    if (state.doc.sheet.count() && !confirm(this, "Replace the existing billboard with this bake?")) return;
    std::optional<Asset> rendered;
    if (blender) {
        try {
            rendered = Blender::bake(this, state.doc, state.pose);
            if (!rendered) return;
        } catch (const QString &error) {
            QMessageBox::warning(this, "Bake in Blender", error);
            return;
        }
    }
    QApplication::setOverrideCursor(Qt::WaitCursor);
    change([&] {
        if (rendered) state.doc.sheet = Document::fromAsset(*rendered).sheet;
        else state.doc.bake(state.pose);
        state.baked = true;
        state.staleBake = false;
        state.frame = state.direction = 0;
        syncSheetControls();
        tabs->setCurrentIndex(BillboardMode);
    });
    QApplication::restoreOverrideCursor();
}

bool Workspace::keepStaleBake() {
    if (!state.staleBake) return true;
    playback.stop();
    QMessageBox dialog(QMessageBox::Warning, "Billboard needs review",
        "The model or animation changed after baking. Keep the existing frames, including any painted edits, "
        "or return to Animation to bake again.", QMessageBox::Cancel, this);
    auto *review = dialog.addButton("Review bake", QMessageBox::ActionRole);
    auto *keep = dialog.addButton("Keep existing frames", QMessageBox::AcceptRole);
    dialog.setDefaultButton(review);
    dialog.exec();
    if (dialog.clickedButton() == review) tabs->setCurrentIndex(AnimationMode);
    return dialog.clickedButton() == keep;
}

void Workspace::setPart(int index) {
    state.part = index;
    updateUi();
}
void Workspace::setFrame(int index) {
    (mode() == AnimationMode ? state.pose : state.frame) = index;
    updateUi();
}
void Workspace::step(int delta) {
    bool a = mode() == AnimationMode;
    int n = a ? state.doc.clip.poses.size() : state.doc.sheet.count();
    if (n) setFrame(((a ? state.pose : state.frame) + delta + n) % n);
}
void Workspace::updateUi() {
    syncing = true;
    auto &d = state.doc;
    auto &c = d.clip;
    auto &b = d.sheet;
    bool a = mode() == AnimationMode, bb = mode() == BillboardMode;
    apply->setEnabled(hasTarget && (bb || library.value(initialKey).billboard.isEmpty()));
    camera->setVisible(!bb);
    direction->setVisible(bb);
    if (direction->count() != b.views) {
        direction->clear();
        for (int i = 0; i < b.views; ++i)
            direction->addItem(QString("View %1 / %2").arg(i + 1).arg(b.views));
    }
    direction->setCurrentIndex(state.direction);
    direction->setEnabled(b.count() > 0 && b.views > 1);
    sizePanels();
    apply->setVisible(hasTarget);
    bool generating = mode() == ModelMode && !d.generator.isEmpty();
    colors->setVisible(!a && !generating);
    orbit->setVisible(!bb && (mode() != TextureMode || !d.mesh.isEmpty()));
    frameSelection->setVisible(!bb);
    limitSelection();
    frameSelection->setEnabled(!currentPick().items.isEmpty());
    bool frames = b.count() > 0;
    bool playable = (a ? c.poses.size() : b.count()) > 1;
    if (!playable) playback.stop();
    for (auto *button : {play, prev, next})
        button->setEnabled(playable);
    for (auto *button : directionSteps)
        button->setEnabled(frames && b.views > 1);
    duplicatePose->setEnabled(frames && b.count() < 8);
    deletePose->setEnabled(b.count() > 1);
    copyFrame->setEnabled(frames);
    pasteFrame->setEnabled(frames && !clipboard.isNull());
    mirrorFrame->setEnabled(frames);
    saveFrame->setEnabled(frames);
    saveTexture->setEnabled(!d.texture.isNull());
    libraryAction->setEnabled(bb ? frames : !d.mesh.isEmpty());
    save->setEnabled(libraryAction->isEnabled());
    exportAction->setEnabled(libraryAction->isEnabled());
    projectAction->setEnabled(!bb && !d.mesh.isEmpty());
    blenderAction->setEnabled(!bb && !d.mesh.isEmpty() && !c.active());
    blenderAction->setToolTip(bb || d.mesh.isEmpty() ? "Edit in Blender… · Select a model."
                              : c.active() ? Blender::staticMeshHint : "Edit in Blender…");
    projectAction->setToolTip(bb ? "Use Export… for PWBB or Save Billboard for the library"
                                 : "Save Project… (" + projectAction->shortcut().toString(QKeySequence::NativeText)
                                   + ") · Model, texture and poses");
    uvOverlay->setVisible(mode() == TextureMode);
    for (auto *action : {orientation, vertexInfo, normals, lengths, culling})
        action->setVisible(!bb);
    updateContext();
    left->setCurrentIndex(mode());
    if (generating) syncGenerator();
    bool enteringGenerator = generating && generatorPanel->isHidden();
    generatorPanel->setVisible(generating);
    if (enteringGenerator)
        if (auto *scroll = qobject_cast<QScrollArea *>(left->currentWidget()))
            scroll->verticalScrollBar()->setValue(0);
    right->setCurrentIndex(mode());
    strip->setVisible(a || bb);

    undo->setEnabled(!past.isEmpty());
    redo->setEnabled(!future.isEmpty());

    isolate->setText(state.isolation.isEmpty() ? "Isolate selection" : "Show all faces");
    selection->setCurrentIndex(state.pick.mode);
    // Pending part edits belong to the part, independent of the playback cursor.
    if (displayedPart != state.part) {
        displayedPart = state.part;
        part->clear();
        parentPart->clear();
        if (!state.part) parentPart->addItem("None", -1);
        for (int i = 0; i < c.parts.size(); i++) {
            auto text = QString("%1 · %2").arg(i).arg(c.parts[i].name);
            part->addItem(text);
            if (state.part && i != state.part) parentPart->addItem(text, i);
        }
        part->setCurrentIndex(state.part);
        auto &p = c.parts[state.part];
        partName->setText(p.name);
        parentPart->setCurrentIndex(parentPart->findData(p.parent));
        parentPart->setEnabled(state.part != 0);
        bendLength->setValue(p.length);
        for (int i = 0; i < 3; i++)
            pivot[i]->setValue(p.pivot[i]);
    }
    auto &m = c.poses[state.pose][state.part];
    int field = 0;
    for (auto v : {m.move, m.rotation, m.scale, m.bend})
        for (int i = 0; i < 3; i++)
            transforms[field++]->setValue(v[i]);
    fps->setValue(c.fps);
    clipLoop->setChecked(c.loop);
    resolution->setCurrentText(QString::number(c.side));
    views->setCurrentText(QString::number(c.views));
    front->setCurrentIndex(c.front);
    elevation->setValue(c.elevation);
    animated->setChecked(c.animated);
    limited->setChecked(c.palette);
    outline->setChecked(c.outline);
    sheetSpeed->setValue(b.fps);
    sheetLoop->setChecked(b.loop);
    worldHeight->setValue(b.height);
    facing->setValue(b.facing);

    int ms = qMax(1, qRound(qMin(2147483647., 1000. / (a ? c.fps : b.fps))));
    if (ms != playback.interval()) playback.setInterval(ms);
    play->setIcon(icon(playback.isActive() ? Icon::Pause : Icon::Play));
    play->setText(playback.isActive() ? "Pause" : "Play");
    timeline->setText(a           ? QString("Pose %1 / %2").arg(state.pose + 1).arg(c.poses.size())
                      : b.count() ? QString("Pose %1 / %2    ·    View %3 / %4")
                                        .arg(state.frame + 1)
                                        .arg(b.count())
                                        .arg(state.direction + 1)
                                        .arg(b.views)
                                  : "Empty");
    int bytes = 24 + c.views * (c.animated ? c.poses.size() : 1) * c.side * c.side * 9 / 8;
    stats->setText(bb  ? QString("%1 px   ·   %2 bytes").arg(b.side()).arg(b.bytes())
                   : a ? QString("Bake · %1 bytes").arg(bytes)
                       : QString("%1 / 2048 triangles   ·   %2 faces selected")
                             .arg(d.mesh.size())
                             .arg(currentPick().faces(d.mesh).size()));
    message(generating ? "Right-drag to orbit. Save to keep settings. Manual edits bake the mesh."
            : state.staleBake ? "Source changed since baking. Review the frames or bake again in Animation."
            : bb && hasTarget ? "Choose Save as new asset or apply the billboard to scene objects."
            : bb ? "Save Billboard adds the frames to the library. Export… writes PWBB."
            : a ? "Select faces in Model to make a moving part. Save Project… keeps the poses."
            : mode() == TextureMode
                ? "Paint in 2D and inspect the result on the model."
                : "Right-drag orbits. Middle-drag pans. F frames the selection.");
    const QString label = bb ? "Save Billboard" : "Save to Library";
    libraryAction->setText(label + " and Return to Scene");
    libraryAction->setToolTip(libraryAction->text() + " (" + libraryAction->shortcut().toString(QKeySequence::NativeText) + ")");
    save->setText(label);
    save->setAccessibleName(label);
    save->setToolTip(libraryAction->toolTip());
    canvas->update();
    syncing = false;
}

std::optional<Asset> Workspace::waitForBlender() {
    auto draft = state.doc.compile("Draft", false);
    // Keep the draft stable until the detached editor returns. Leave the host
    // window free to resize, minimize or move behind Blender.
    QList<QPointer<QWidget>> paused;
    for (auto *child : findChildren<QWidget *>(QString(), Qt::FindDirectChildrenOnly)) {
        if (child->isEnabled() && child != statusBar()) {
            paused.append(child);
            child->setEnabled(false);
        }
    }
    auto restore = qScopeGuard([&] {
        cancelBlender = nullptr;
        for (auto &child : paused)
            if (child) child->setEnabled(true);
        canvas->setFocus();
    });
    QDockWidget dock("Blender", this);
    dock.setObjectName("BlenderExchange");
    dock.setFeatures(QDockWidget::NoDockWidgetFeatures);
    dock.toggleViewAction()->setVisible(false);
    auto *title = new QWidget;
    (new QHBoxLayout(title))->setContentsMargins(0, 0, 0, 0);
    title->setFixedHeight(0);
    dock.setTitleBarWidget(title);
    auto *session = new QTabWidget;
    session->setDocumentMode(true);
    session->tabBar()->setObjectName("CommandTabs");
    auto *page = new QWidget;
    auto *line = new QHBoxLayout(page);
    line->setContentsMargins(10, 4, 10, 4);
    auto *progress = new QLabel("Starting Blender…");
    progress->setWordWrap(true);
    line->addWidget(progress, 1);
    if (!draft.texture.isEmpty()) {
        auto *texture = new QLabel("Studio keeps the original texture and imports your edited UVs.");
        texture->setWordWrap(true);
        line->addWidget(texture, 1);
    }
    cancelBlender = new QPushButton("Cancel");
    cancelBlender->setToolTip("Keep this draft and leave Blender open (Esc)");
    line->addWidget(cancelBlender);
    session->addTab(page, blenderIcon(), "Blender");
    dock.setWidget(session);
    addDockWidget(Qt::BottomDockWidgetArea, &dock);
    dock.show();
    cancelBlender->setFocus();
    message("In Blender’s right sidebar (N), choose Studio → Send to Studio. Cancel leaves Blender open.");
    return Blender::edit(std::move(draft), *progress, *cancelBlender);
}

void Workspace::editInBlender() {
    if (cancelBlender) return;
    playback.stop();
    if (state.doc.clip.active()) {
        QMessageBox::information(this, "Edit in Blender",
            "Blender edits static meshes. Save a project copy first, then use Animation → Clear parts and poses.");
        return;
    }
    try {
        auto result = waitForBlender();
        if (!result) {
            message("Blender editing ended. Your draft is unchanged.");
            return;
        }
        change([&] {
            auto edited = Document::fromAsset(*result);
            state.doc.mesh = std::move(edited.mesh);
            state.doc.mapped = edited.mapped;
            state.isolation.clear();
            state.uvPick.reset();
            state.pick.all(state.doc.mesh);
            displayedPart = -1;
        });
        tabs->setCurrentIndex(ModelMode);
        canvas->fit();
        message("Received mesh from Blender. Review the draft or use Undo.");
    } catch (const QString &error) {
        message("Blender editing failed. Your draft is unchanged.");
        QMessageBox::warning(this, "Edit in Blender", error);
    }
}

void Workspace::saveAsset() {
    try {
        bool bb = mode() == BillboardMode;
        if (!keepStaleBake()) return;
        auto asset = state.doc.compile(name->text(), bb);
        scope = apply->isEnabled() ? Apply(apply->currentIndex()) : LibraryOnly;
        QString error;
        if (bb && (state.baked || state.modelEdited) && !state.doc.mesh.isEmpty()) {
            auto source = state.doc.compile(asset.name + " source", false);
            if (!storeAsset(source, *destination, error)) throw error;
        }
        if (!bb && state.doc.sheet.count() && !state.baked &&
            !confirm(this, "Save only the model and discard the billboard draft?"))
            return;
        if (!bb && state.baked && state.doc.sheet.count()) {
            auto board = state.doc.compile(asset.name + " billboard", true);
            if (!storeAsset(board, *destination, error)) throw error;
        }
        const bool newCopy = !destination->contains(asset.key());
        if (!storeAsset(asset, *destination, error)) throw error;
        savedKey = asset.key();
        qInfo() << "Asset saved to library:" << (bb ? "billboard" : "mesh");
        if (newCopy && !state.doc.generator.isEmpty() && currentKey.isEmpty()) {
            AssetCategories groups;
            groups.assign(savedKey, state.doc.generator["kind"] == "Building" ? "Buildings" : "Nature");
        } else if (newCopy && !currentKey.isEmpty()) {
            AssetCategories groups;
            groups.reload();
            const auto category = groups.get(currentKey);
            if (!category.isEmpty()) groups.assign(savedKey, category);
        }
        loop.quit();
    } catch (const QString &error) {
        qWarning().noquote() << "Save to Library failed:" << error;
        message(error);
    }
}
void Workspace::exportFile(bool source) {
    try {
        bool bb = !source && mode() == BillboardMode;
        if (bb && !keepStaleBake()) return;
        auto a = state.doc.compile(name->text(), bb);
        QString filter = bb       ? "PWBB (*.bin)"
                         : source ? "Sprite3D project (*.sprite3d)"
                                  : "Sprite3D mesh (*.sprite3d);;Rest mesh (*.bin)";
        QString suffix = bb ? ".bin" : ".sprite3d";
        auto suggested = a.name;
        suggested.replace('/', '_');
        suggested.replace('\\', '_');
        QString path = chooseSavePath(this, source ? "Save Project" : "Export game asset",
                                                    suggested + suffix, filter);
        if (path.isEmpty()) return;
        QFileInfo info(path);
        require(path.endsWith(suffix, Qt::CaseInsensitive) || (!source && path.endsWith(".bin", Qt::CaseInsensitive)),
                "Use the indicated file extension.");
        QString base = info.dir().filePath(info.completeBaseName());
        require(source || !QFile::exists(path + ".editor"),
                "Use a separate name for game exports. This file has project metadata.");
        const bool uv = QFile::exists(base + ".uv");
        const bool textures = QFile::exists(base + ".rgb565") || QFile::exists(path + ".uv") ||
                              QFile::exists(path + ".rgb565") || QFile::exists(path + ".json");
        const bool materials = uv || textures;
        require(bb || ((!textures || !a.texture.isEmpty()) && (!uv || !a.uv.isEmpty())),
                "Use a separate name to avoid stale texture companions.");
        if (((bb && QFile::exists(path + ".json")) || (!bb && (materials || QFile::exists(path + ".editor")))) &&
            !confirm(this, "Replace matching companion files too?"))
            return;
        auto error = exportAsset(a, path, source);
        if (!error.isEmpty()) throw error;
        if (source && state.doc.sheet.frames.isEmpty()) {
            clean = revision;
            savedName = name->text();
        }
        qInfo().noquote() << "Asset exported:" << info.fileName();
        message("Saved " + path);
    } catch (const QString &error) {
        qWarning().noquote() << "Asset export failed:" << error;
        message(error);
    }
}
void Workspace::imageFile(bool write) {
    bool bb = mode() == BillboardMode;
    playback.stop();
    updateUi();
    auto &d = state.doc;
    auto current = [&]() -> QImage & {
        return bb ? d.sheet.frames[state.frame * d.sheet.views + state.direction] : d.texture;
    };
    if (write) {
        if (bb ? !d.sheet.count() : d.texture.isNull()) {
            message("Create an image first.");
            return;
        }
        QString path = chooseSavePath(this, "Save image", {},
                                                    bb ? "PNG (*.png)" : "PNG (*.png);;RGB565 (*.rgb565)");
        if (path.isEmpty()) return;
        QSaveFile file(path);
        bool ok = file.open(QIODevice::WriteOnly);
        if (ok && !bb && path.endsWith(".rgb565", Qt::CaseInsensitive)) {
            auto data = textureBytes(current());
            ok = file.write(data) == data.size();
        } else if (ok)
            ok = current().save(&file, "PNG");
        message(ok && file.commit() ? "Saved " + path : "Could not save image. " + file.errorString());
        return;
    }
    auto path =
        QFileDialog::getOpenFileName(this, "Import image", {}, bb ? "PNG (*.png)" : "Images (*.png *.rgb565)");
    if (path.isEmpty()) return;
    const auto before = revision;
    change([&] {
        QImage img;
        if (path.endsWith(".rgb565", Qt::CaseInsensitive)) {
            QFile f(path);
            require(f.open(QIODevice::ReadOnly), "Cannot read texture.");
            img = readTexture(f.read(32769));
        } else {
            QImageReader reader(path, "png");
            img = reader.read();
            require(!img.isNull(), reader.errorString());
        }
        if (bb && !d.sheet.count()) {
            d.sheet.views = sheetViews->currentText().toInt();
            d.sheet.frames.fill(blank(sheetSize->currentText().toInt()), d.sheet.views);
        }
        if (!bb) ensureMapping();
        QSize target = bb ? QSize(d.sheet.side(), d.sheet.side())
                       : path.endsWith(".rgb565", Qt::CaseInsensitive)
                           ? img.size()
                           : textureSize->currentData().toSize();
        current() = quantize(img.scaled(target, Qt::IgnoreAspectRatio, Qt::SmoothTransformation), bb);
    });
    if (!bb && revision != before) {
        syncTextureSize();
        reportUVs();
    }
}
} // namespace author
