#include "viewport_shading.hpp"
#include <QActionGroup>
#include <QMenu>
#include "appearance.hpp"
#include "blender.hpp"
#include <QFileDialog>
#include <QLineEdit>
#include <QMessageBox>
#include "gpu_raster.hpp"
#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QTabWidget>
#include <QPushButton>
#include <QApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QIconEngine>
#include <QLabel>
#include <QListWidget>
#include <QPainter>
#include <QSettings>
#include <QVBoxLayout>
#include <array>
#include <algorithm>

namespace {
struct Theme {
    const char *name, *description, *surface, *base, *button, *ink, *accent, *onAccent, *line;
};

constexpr std::array<Theme, 5> themes{{
    {"Harbor", "Dark blue-gray and sea glass", "#202d33", "#182329", "#32464b", "#e3ecea", "#8ad6b8", "#142c26", "#647a80"},
    {"Graphite", "Neutral charcoal and soft lavender", "#303036", "#25252b", "#42414a", "#e9e5ed", "#c4b8dd", "#292335", "#78737e"},
    {"Forest", "Deep moss and sage", "#25342d", "#1d2923", "#394a3e", "#e1eadc", "#b2cb96", "#243121", "#708372"},
    {"Parchment", "Warm ivory and umber", "#ebe4d5", "#f7f0e2", "#ded4c0", "#3b352b", "#785436", "#fff4e5", "#958674"},
    {"Mist", "Soft blue-gray and lake blue", "#e0e8ed", "#edf3f6", "#cfdee5", "#233946", "#3b627a", "#f3f8fa", "#8197a3"}
}};

int savedTheme() {
    const QString name = QSettings("PicoGameEngine", "SceneStudio").value("appearance/theme").toString();
    for (int i = 0; i < int(themes.size()); ++i)
        if (name == themes[i].name) return i;
    return 0;
}

void applyTheme(int index) {
    const auto &t = themes.at(index);
    QPalette p;
    p.setColor(QPalette::Window, QColor(t.surface));
    p.setColor(QPalette::WindowText, QColor(t.ink));
    p.setColor(QPalette::Base, QColor(t.base));
    p.setColor(QPalette::AlternateBase, QColor(t.surface));
    p.setColor(QPalette::Text, QColor(t.ink));
    p.setColor(QPalette::Button, QColor(t.button));
    p.setColor(QPalette::ButtonText, QColor(t.ink));
    p.setColor(QPalette::Mid, QColor(t.line));
    p.setColor(QPalette::Midlight, QColor(t.button));
    p.setColor(QPalette::Highlight, QColor(t.accent));
    p.setColor(QPalette::HighlightedText, QColor(t.onAccent));
    p.setColor(QPalette::Link, QColor(t.accent));
    p.setColor(QPalette::LinkVisited, QColor(t.accent));
    p.setColor(QPalette::ToolTipBase, QColor(t.base));
    p.setColor(QPalette::ToolTipText, QColor(t.ink));
    p.setColor(QPalette::PlaceholderText, QColor(t.line));
    for (auto role : {QPalette::Text, QPalette::WindowText, QPalette::ButtonText})
        p.setColor(QPalette::Disabled, role, QColor(t.line));
    qApp->setPalette(p);
    // Qt caches palette references in style rules. Rebuild the resolved colors for live previews.
    const QString sheet = QStringLiteral(R"(
        QWidget { color:%1; }
        QMainWindow,QDialog,QMenuBar,QMenu,QStatusBar,QToolBar { background:%2; }
        QToolTip { color:%1; background:%3; border:1px solid %7; }
        QMenu::item:selected,QMenuBar::item:selected,QListWidget::item:selected { background:%5; color:%6; }
        QLineEdit,QComboBox,QSpinBox,QDoubleSpinBox,QListWidget,QPlainTextEdit,QTextBrowser {
            color:%1; background:%3; selection-background-color:%5; selection-color:%6;
            border:1px solid %7; border-radius:4px; padding:4px;
        }
        QListWidget::item { padding:4px; }
        QPushButton,QToolButton { color:%1; background:%4; border:1px solid transparent; border-radius:4px; padding:4px 6px; }
        QPushButton { border-color:%7; padding:6px 12px; }
        QPushButton:hover,QToolButton:hover,QPushButton:focus,QToolButton:focus,QLineEdit:focus { border-color:%5; }
        QToolButton:checked:enabled,QPushButton:checked:enabled,QToolButton#play:enabled { background:%5; color:%6; }
        QToolButton#play { padding:6px 12px; }
        QToolBar#AssetTools QToolButton#play { padding:6px; }
        QTabBar#CommandTabs::tab { background:%2; color:%1; padding:2px 12px; border-bottom:2px solid transparent; }
        QTabBar#CommandTabs::tab:selected { border-bottom-color:%5; font-weight:bold; }
        QTabBar#CommandTabs::tab:hover { background:%4; }
        QFrame#CommandDivider { background:%7; border:none; }
        QToolBar#TileBrushes::separator { background:%7; width:1px; margin:3px 6px; }
        QTreeWidget#PresetTree { background:%3; border:1px solid %7; border-radius:4px; padding:2px; }
        QTreeWidget#PresetTree::item { padding:1px; }
        QTreeWidget#PresetTree::item:hover:!selected { background:%4; }
        QTreeWidget#PresetTree::item:selected { background:%5; color:%6; }
        QFrame#CommandGroup QPushButton { padding:4px 5px; }
        QWidget:disabled { color:%7; }
        QFrame[canvasPanel="true"],QToolBar#CanvasNavigation,QToolButton#CanvasContext {
            background:%2; border:1px solid %7; border-radius:6px;
        }
        QToolBar#CanvasNavigation,QToolButton#CanvasContext { padding:3px; }
        QWidget#PanelHeader,QLabel#PanelHandle,QToolButton#PanelButton,QLabel#ViewLabel { background:%4; }
        QLabel#PanelHandle { font-weight:bold; padding-left:4px; }
        QLabel#PanelHeading { font-weight:600; padding-top:5px; }
        QLabel#ViewLabel { padding:2px 6px; border-radius:3px; }
        QToolButton#PanelButton { padding:2px; }
        QToolButton#PanelButton:hover { background:%5; color:%6; }
    )").arg(t.ink, t.surface, t.base, t.button, t.accent, t.onAccent, t.line);
    qApp->setStyleSheet(sheet);
}

class ToolIcon : public QIconEngine {
  public:
    ToolIcon(const QPixmap &mask, bool accent) : mask(mask), accent(accent) {}
    QIconEngine *clone() const override { return new ToolIcon(mask, accent); }
    QPixmap pixmap(const QSize &size, QIcon::Mode mode, QIcon::State state) override {
        QPixmap icon = mask;
        QPainter tint(&icon);
        tint.setCompositionMode(QPainter::CompositionMode_SourceIn);
        const bool highlighted = accent || state == QIcon::On || mode == QIcon::Selected;
        const auto ink = mode == QIcon::Disabled ? qApp->palette().color(QPalette::Disabled, QPalette::ButtonText)
                         : qApp->palette().color(highlighted ? QPalette::HighlightedText : QPalette::ButtonText);
        tint.fillRect(icon.rect(), ink);
        tint.end();
        return icon.scaled(size, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }
    void paint(QPainter *painter, const QRect &rect, QIcon::Mode mode, QIcon::State state) override {
        painter->drawPixmap(rect, pixmap(rect.size(), mode, state));
    }
  private:
    QPixmap mask;
    bool accent;
};
}

QIcon editorToolIcon(const QPixmap &mask, bool accent) {
    return QIcon(new ToolIcon(mask, accent));
}

void loadEditorAppearance() {
    applyTheme(savedTheme());
}

void showEditorSettings(QWidget *parent, QMenu *renderer, QMenu *viewDisplay, QMenu *mapDisplay,
                        QAction *viewGrid, QAction *mapGrid) {
    QDialog dialog(parent);
    dialog.setWindowTitle("Editor Settings");
    auto *outer = new QVBoxLayout(&dialog);
    auto *tabs = new QTabWidget;
    outer->addWidget(tabs);
    auto *appearance = new QWidget;
    tabs->addTab(appearance, "Appearance");
    auto *layout = new QVBoxLayout(appearance);
    auto *label = new QLabel("&Editor theme");
    auto *list = new QListWidget;
    label->setBuddy(list);
    list->setAccessibleName("Editor theme");
    list->setIconSize(QSize(50, 26));
    layout->addWidget(label);
    layout->addWidget(list);
    for (const auto &theme : themes) {
        QPixmap swatch(50, 26);
        swatch.fill(QColor(theme.surface));
        QPainter painter(&swatch);
        painter.fillRect(6, 6, 28, 4, QColor(theme.ink));
        painter.fillRect(6, 15, 17, 5, QColor(theme.accent));
        painter.end();
        new QListWidgetItem(QIcon(swatch), QString("%1\n%2").arg(theme.name, theme.description), list);
    }
    QSettings settings("PicoGameEngine", "SceneStudio");
    list->setCurrentRow(savedTheme());
    QObject::connect(list, &QListWidget::currentRowChanged, &dialog, [](int row) {
        if (row >= 0) applyTheme(row);
    });

    auto *display = new QWidget;
    tabs->addTab(display, "Display");
    auto *form = new QFormLayout(display);
    form->setVerticalSpacing(12);
    // Use the same actions as the viewport menus so both entry points stay in sync.
    auto choices = [form, renderer](const QString &label, QMenu *menu) {
        auto *box = new QComboBox;
        for (auto *action : menu->actions()) {
            if (!action->isCheckable() || !action->actionGroup()) continue;
            if (menu != renderer && !action->data().isValid()) continue;
            box->addItem(action->text(), QVariant::fromValue(action));
            if (action->isChecked()) box->setCurrentIndex(box->count()-1);
        }
        form->addRow(label, box);
        return box;
    };
    auto *backend = choices("3D &renderer", renderer);
    auto *device = new QComboBox;
    device->setAccessibleName("Graphics card");
    device->addItem("Automatic (system default)", QString());
    const auto cards = DeviceContext::available();
    for (const auto &card : cards) {
        QString label = card.name;
        if (std::count_if(cards.begin(), cards.end(), [&](const GpuDevice &other) {
                return other.name == card.name;
            }) > 1)
            label += " · " + card.id.right(8);
        device->addItem(label, card.id);
    }
    const QString saved = GpuRaster::deviceId();
    if (!saved.isEmpty() && device->findData(saved) < 0)
        device->addItem("Unavailable GPU · " + saved.right(8), saved);
    device->setCurrentIndex(qMax(0, device->findData(saved)));
    form->addRow("&Graphics card", device);
    auto updateDevice = [backend, device] {
        device->setEnabled(backend->currentIndex() == 1 && device->count() > 1);
    };
    QObject::connect(backend, &QComboBox::currentIndexChanged, &dialog, updateDevice);
    updateDevice();
    auto *status = new QLabel(GpuRaster::instance().status());
    status->setWordWrap(true);
    form->addRow(status);
    auto *viewMode = choices("3D &shading", viewDisplay);
    auto *grid3D = new QCheckBox("Show 3D grid");
    grid3D->setChecked(viewGrid->isChecked());
    form->addRow(QString(), grid3D);
    auto *mapMode = choices("2D &layout", mapDisplay);
    auto *grid2D = new QCheckBox("Show 2D grid");
    grid2D->setChecked(mapGrid->isChecked());
    form->addRow(QString(), grid2D);

    auto *play = new QWidget;
    tabs->addTab(play, "Play");
    auto *playLayout = new QVBoxLayout(play);
    auto *expand = new QCheckBox("Expand the 3D view during Play");
    expand->setChecked(settings.value("play/expand", true).toBool());
    playLayout->addWidget(expand);
    auto *hint = new QLabel("The game uses the full scene area in Split and Quad View. "
                            "Pause or Stop restores the editing layout. F6 opens a separate game window.");
    hint->setWordWrap(true);
    playLayout->addWidget(hint);
    playLayout->addStretch();

    auto *blender = new QWidget;
    tabs->addTab(blender, "Blender");
    auto *external = new QVBoxLayout(blender);
    auto *path = new QLineEdit(settings.value(Blender::setting).toString());
    path->setObjectName("blenderPath");
    path->setClearButtonEnabled(true);
    path->setPlaceholderText("Automatic");
    auto *pathLabel = new QLabel("&Blender executable");
    pathLabel->setBuddy(path);
    external->addWidget(pathLabel);
    auto *row = new QHBoxLayout;
    external->addLayout(row);
    row->addWidget(path);
    auto *browse = new QPushButton("Browse…");
    row->addWidget(browse);
    QObject::connect(browse, &QPushButton::clicked, &dialog, [&] {
        auto file = QFileDialog::getOpenFileName(&dialog, "Choose Blender", path->text());
        if (!file.isEmpty()) path->setText(QDir::toNativeSeparators(file));
    });
    auto *detected = new QLabel;
    detected->setTextFormat(Qt::PlainText);
    detected->setWordWrap(true);
    auto detect = [=] {
        auto file = Blender::executable(path->text());
        detected->setText(file.isEmpty() ? "Blender executable not found." : QDir::toNativeSeparators(file));
    };
    QObject::connect(path, &QLineEdit::textChanged, &dialog, detect);
    detect();
    external->addWidget(detected);
    auto *instructions = new QLabel("Choose Blender 5.0 or newer, or leave this blank for automatic detection. "
        "In the Asset Editor choose File → Edit in Blender… to open a separate session with the Picoware bridge.");
    instructions->setWordWrap(true);
    external->addWidget(instructions);
    external->addStretch();
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel |
                                         QDialogButtonBox::Apply | QDialogButtonBox::RestoreDefaults);
    outer->addWidget(buttons);
    auto apply = [&] {
        if (path->text().trimmed() != settings.value(Blender::setting).toString() &&
            !path->text().trimmed().isEmpty() && Blender::executable(path->text()).isEmpty()) {
            tabs->setCurrentWidget(blender);
            QMessageBox::warning(&dialog, "Blender", "Choose an executable file or clear the path for automatic detection.");
            return false;
        }
        settings.setValue(Blender::setting, path->text().trimmed());
        settings.setValue("appearance/theme", themes.at(list->currentRow()).name);
        settings.setValue("play/expand", expand->isChecked());
        const QString requested = device->currentData().toString();
        const bool switching = requested != GpuRaster::deviceId();
        if (switching) GpuRaster::setDeviceId(requested);
        for (auto *box : {backend, viewMode, mapMode}) {
            auto *action = box->currentData().value<QAction *>();
            if (action && (!action->isChecked() || (box == backend && switching && GpuRaster::enabled())))
                action->trigger();
        }
        viewGrid->setChecked(grid3D->isChecked());
        mapGrid->setChecked(grid2D->isChecked());
        status->setText(GpuRaster::instance().status());
        return true;
    };
    QObject::connect(buttons->button(QDialogButtonBox::RestoreDefaults), &QPushButton::clicked, &dialog, [=] {
        list->setCurrentRow(0);
        for (auto *box : {backend, device, viewMode, mapMode}) box->setCurrentIndex(0);
        grid2D->setChecked(true);
        grid3D->setChecked(true);
        expand->setChecked(true);
        path->clear();
    });
    QObject::connect(buttons->button(QDialogButtonBox::Apply), &QPushButton::clicked, &dialog, apply);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] { if (apply()) dialog.accept(); });
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    dialog.resize(490, 395);
    list->setFocus();
    if (dialog.exec() != QDialog::Accepted) applyTheme(savedTheme());
}

// A null mode is the schematic footprint view, offered only for the layout map.
void addShadingChoices(QMenu *menu, const QString &setting, bool footprints,
                       std::function<void(std::optional<ViewportShading>)> apply, const QString &defaultKey) {
    auto *group = new QActionGroup(menu);
    QAction *preferred = nullptr;
    const auto saved = QSettings("PicoGameEngine", "SceneStudio").value(setting, defaultKey).toString();
    auto add = [&](const char *label, const char *key, std::optional<ViewportShading> mode) {
        QAction *action = menu->addAction(label);
        action->setCheckable(true);
        group->addAction(action);
        if (!preferred || saved == key) preferred = action;
        QObject::connect(action, &QAction::triggered, menu, [=] {
            apply(mode);
            QSettings("PicoGameEngine", "SceneStudio").setValue(setting, key);
        });
        action->setData(mode ? int(*mode) : -1);
    };
    if (footprints) add("Footprints", "footprints", {});
    add("Textured", "textured", ViewportShading::Textured);
    add("Solid", "solid", ViewportShading::Solid);
    add("Wireframe", "wireframe", ViewportShading::Wireframe);
    add("Textured + Edges", "textured-edges", ViewportShading::TexturedEdges);
    preferred->setChecked(true);
    int value = preferred->data().toInt();
    apply(value < 0 ? std::nullopt : std::optional(ViewportShading(value)));
}
