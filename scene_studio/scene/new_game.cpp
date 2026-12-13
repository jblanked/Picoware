#include "new_game.hpp"
#include <QDir>
#include <QFileDialog>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QWizard>

namespace {
struct Preset {
    Starter starter;
    const char *label, *name, *preview, *description;
};

constexpr Preset presets[] = {
    {Starter::Room, "One-Room Project", "One Room", "room",
     "Try first-person movement in a furnished room. Move the table and crate to change the path through it."},
    {Starter::KeyDoor, "Key and Door Project", "Key and Door", "key",
     "Collect the brass key and unlock a second room. Travel back to see how the inventory remembers your pickup."},
    {Starter::Tiles, "2D Collection Game", "Gem Trail", "tiles",
     "Collect four gems on a small tile map. Paint new paths and edit the two frames of each sprite."},
    {Starter::Exploration, "3D Exploration Game", "Beacon Run", "beacon",
     "Open the locked door and reach the animated exit beacon. Edit the key, door and finish rules in two rooms."},
    {Starter::Maze, "2D Maze Runner", "Maze Runner", "maze",
     "Find seven stars in a winding 17 × 13 maze. Paint shortcuts through the walls or hide stars in dead ends."},
    {Starter::Escape, "3D Escape Room", "The Locked Cell", "escape",
     "Read the note, search the crates and unlock the cell. Change the clues or move the hidden key."},
    {Starter::Dungeon, "3D Dungeon Explorer", "Vault of Echoes", "dungeon",
     "Explore three rooms. Find the key in the crypt, return to the hall and claim the relic in the vault."},
    {Starter::Quest, "3D Adventure Quest", "Forest Courier", "quest",
     "Talk to the courier, search the grove for a parcel and bring it back. Edit the request and delivery messages."},
    {Starter::Mystery, "3D Mystery Game", "The Missing Exhibit", "mystery",
     "Investigate an empty stand, follow the evidence into the store and tell the keeper what happened."},
    {Starter::Arena, "3D Arena Shooter", "Pulse Circuit", "arena",
     "Face five rivals across three lanes. Turn with Left/Right and fire with Space or a click. A gold X shows a hit and a red X marks a rival out."}
};

class Destination : public QWizardPage {
  public:
    QLineEdit *name = new QLineEdit;
    QLineEdit *location = new QLineEdit(QDir::homePath());
    QLabel *result = new QLabel;

    Destination() {
        setTitle("Create your project");
        auto *form = new QFormLayout(this);
        form->addRow("Project &name", name);
        auto *path = new QHBoxLayout;
        auto *browse = new QPushButton("Browse…");
        path->addWidget(location);
        path->addWidget(browse);
        auto *label = new QLabel("&Parent folder");
        label->setBuddy(location);
        form->addRow(label, path);
        result->setTextFormat(Qt::PlainText);
        result->setWordWrap(true);
        form->addRow(result);
        connect(browse, &QPushButton::clicked, this, [this] {
            auto dir = QFileDialog::getExistingDirectory(this, "Choose parent folder", location->text());
            if (!dir.isEmpty()) location->setText(dir);
        });
        for (auto *edit : {name, location})
            connect(edit, &QLineEdit::textChanged, this, [this] {
                result->setText(problem().isEmpty() ? "New folder\n" + folder() : problem());
                emit completeChanged();
            });
    }
    QString folder() const { return QDir(location->text()).absoluteFilePath(name->text().trimmed()); }
    QString problem() const {
        const auto text = name->text().trimmed();
        if (text.isEmpty() || text == "." || text == ".." || text.contains('/') || text.contains('\\'))
            return "Enter a project name without path separators.";
        if (!QDir::isAbsolutePath(location->text()) || !QDir(location->text()).exists())
            return "Choose an existing parent folder.";
        if (QFileInfo::exists(folder())) return "That name is already in use. Choose another name or folder.";
        return {};
    }
    bool isComplete() const override { return problem().isEmpty(); }
};
}

std::optional<NewGame> chooseNewGame(QWidget *parent) {
    QWizard wizard(parent);
    wizard.setWizardStyle(QWizard::ClassicStyle);
    wizard.setWindowTitle("New Game");
    wizard.setOption(QWizard::NoBackButtonOnStartPage);
    wizard.setButtonText(QWizard::FinishButton, "Create Project");
    auto *page = new QWizardPage;
    page->setTitle("Choose a game preset");
    auto *row = new QHBoxLayout(page);
    row->setSpacing(16);
    auto *list = new QListWidget;
    list->setAccessibleName("Game presets");
    list->setIconSize({40,40});
    list->setMinimumWidth(255);
    list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    row->addWidget(list);
    auto *details = new QVBoxLayout;
    auto *image = new QLabel;
    auto *title = new QLabel;
    auto *description = new QLabel;
    description->setWordWrap(true);
    details->addWidget(image, 0, Qt::AlignHCenter);
    details->addWidget(title);
    details->addWidget(description);
    details->addStretch();
    row->addLayout(details);
    wizard.addPage(page);
    auto *destination = new Destination;
    wizard.addPage(destination);
    for (const auto &preset : presets) {
        const auto path = QString(":/scene/previews/%1.png").arg(preset.preview);
        auto *item = new QListWidgetItem(QIcon(path), preset.label, list);
        item->setData(Qt::UserRole, path);
    }
    QObject::connect(list, &QListWidget::currentRowChanged, page, [=](int index) {
        if (index < 0) return;
        const auto &preset = presets[index];
        image->setPixmap(QPixmap(list->item(index)->data(Qt::UserRole).toString()));
        title->setText(QString("<h2>%1</h2>").arg(preset.name));
        description->setText(preset.description);
        if (!destination->name->isModified()) destination->name->setText(preset.name);
        destination->setSubTitle(preset.label);
    });
    QObject::connect(list, &QListWidget::itemActivated, &wizard, &QWizard::next);
    list->setCurrentRow(0);
    wizard.resize(700, 640);
    if (wizard.exec() != QDialog::Accepted) return {};
    return NewGame{presets[list->currentRow()].starter, destination->folder()};
}
