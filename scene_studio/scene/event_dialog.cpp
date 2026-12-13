#include "event_dialog.hpp"
#include "node_presets.hpp"
#include "project.hpp"
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDirIterator>
#include <QFormLayout>
#include <QLineEdit>
#include <QUuid>

void itemChoices(QComboBox &box, const Scene &scene, const QString &value) {
    QStringList names;
    for (const auto &obj : scene.objects) names << obj.event.required << obj.event.give;
    names << scene.hud.item << value;
    names.removeAll(""); names.removeDuplicates(); names.sort(Qt::CaseInsensitive);
    box.clear(); box.setEditable(true); box.addItem(""); box.addItems(names); box.setCurrentText(value);
    box.lineEdit()->setMaxLength(28);
}

void sceneChoices(QComboBox &dest, const QString &manifest, const QString &current) {
    dest.clear();
    dest.addItem("Stay here",QString());
    if (!manifest.isEmpty()) {
        QDirIterator entries(QFileInfo(manifest).absolutePath(),{"*.picoscene"},QDir::Files,QDirIterator::Subdirectories);
        while (entries.hasNext()) {
            const QString path = relativeProjectScene(manifest,entries.next());
            if (!path.isEmpty()) dest.addItem(path,path);
        }
    }
    if (!current.isEmpty() && dest.findData(current)<0) dest.addItem(current,current);
    dest.setCurrentIndex(dest.findData(current));
    if (dest.currentIndex()<0) dest.setCurrentIndex(0);
}

namespace {
void buttons(QDialog &dialog, QFormLayout &form) {
    auto *bar = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    QObject::connect(bar,&QDialogButtonBox::accepted,&dialog,&QDialog::accept);
    QObject::connect(bar,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    form.addRow(bar);
}
}
bool editObjectEvent(QWidget *parent, ObjectEvent &event, const Scene &scene, const QString &manifest, bool &fromPreset) {
    fromPreset=false;
    QDialog dialog(parent); dialog.setWindowTitle("Object event");
    QFormLayout form(&dialog);
    QComboBox preset, when, need, give, dest;
    QLineEdit prompt, message, otherwise;
    QCheckBox once("Run once"), remove("Remove this object"), finish("Finish game"), sound("Play chime");
    const auto examples=studio_nodes::objectPresets();
    preset.addItem("Custom rule");
    for (int i=0;i<examples.size();++i) {
        const auto &example=examples[i];
        if (example.destination && manifest.isEmpty()) continue;
        preset.addItem(example.name,i);
    }
    when.addItems({"No event","Player touches object","Player interacts"});
    form.addRow("Start from", &preset); form.addRow("When",&when);
    form.addRow("Interaction prompt",&prompt);
    itemChoices(need,scene,event.required); itemChoices(give,scene,event.give);
    form.addRow("If player has item",&need); form.addRow("Give item",&give);
    form.addRow("Show message",&message); form.addRow("Go to scene",&dest);
    form.addRow("Otherwise show",&otherwise); form.addRow(&remove); form.addRow(&once); form.addRow(&sound); form.addRow(&finish);
    sceneChoices(dest,manifest,event.destination);
    when.setCurrentIndex(event.trigger=="touch" ? 1 : event.trigger=="interact" ? 2 : 0);
    prompt.setMaxLength(24); message.setMaxLength(80); otherwise.setMaxLength(80);
    prompt.setText(event.prompt); message.setText(event.message); otherwise.setText(event.otherwise);
    finish.setChecked(event.finish); sound.setChecked(event.sound);
    once.setChecked(event.once); remove.setChecked(event.remove);
    QObject::connect(&preset,&QComboBox::activated,&dialog,[&](int i) {
        if (!i) return;
        ObjectEvent example;
        if (!studio_nodes::chooseEvent(&dialog,examples.at(preset.itemData(i).toInt()),manifest,example)) {
            preset.setCurrentIndex(0);
            return;
        }
        fromPreset=true;
        when.setCurrentIndex(example.trigger=="touch" ? 1 : 2);
        give.setCurrentText(example.give); need.setCurrentText(example.required);
        message.setText(example.message); otherwise.setText(example.otherwise);
        prompt.setText(example.prompt); once.setChecked(example.once); remove.setChecked(example.remove);
        finish.setChecked(example.finish); sound.setChecked(example.sound);
        sceneChoices(dest,manifest,example.destination);
    });
    auto refresh = [&] {
        bool enabled = when.currentIndex()!=0;
        prompt.setEnabled(when.currentIndex()==2); need.setEnabled(enabled); give.setEnabled(enabled);
        message.setEnabled(enabled); dest.setEnabled(enabled && !manifest.isEmpty() && !finish.isChecked());
        finish.setEnabled(enabled); sound.setEnabled(enabled);
        otherwise.setEnabled(enabled && !need.currentText().trimmed().isEmpty());
        once.setEnabled(enabled); remove.setEnabled(enabled);
    };
    QObject::connect(&when,&QComboBox::currentIndexChanged,&dialog,refresh);
    QObject::connect(&need,&QComboBox::currentTextChanged,&dialog,refresh);
    QObject::connect(&finish,&QCheckBox::toggled,&dialog,refresh);
    refresh(); buttons(dialog,form);
    if (dialog.exec()!=QDialog::Accepted) return false;
    ObjectEvent result;
    if (when.currentIndex()) {
        result = {when.currentIndex()==1 ? "touch" : "interact", prompt.text().trimmed(),need.currentText().trimmed(),
                  give.currentText().trimmed(),message.text().trimmed(),otherwise.text().trimmed(),
                  finish.isChecked() ? QString() : dest.currentData().toString(),event.id.isEmpty() ? QUuid::createUuid().toString(QUuid::WithoutBraces) : event.id,
                  once.isChecked(),remove.isChecked(),finish.isChecked(),sound.isChecked()};
    }
    if (result.json()==event.json()) return false;
    event=result; return true;
}

bool editIndicator(QWidget *parent, ItemIndicator &hud, const Scene &scene) {
    QDialog dialog(parent); dialog.setWindowTitle("HUD item indicator");
    QFormLayout form(&dialog);
    QComboBox item, corner;
    itemChoices(item,scene,hud.item); item.lineEdit()->setPlaceholderText("Choose or type an item");
    corner.addItems({"Top left","Top right","Bottom left","Bottom right"}); corner.setCurrentText(hud.corner);
    form.addRow("Show when carrying",&item); form.addRow("Screen corner",&corner);
    buttons(dialog,form);
    if (dialog.exec()!=QDialog::Accepted) return false;
    ItemIndicator result{item.currentText().trimmed(),corner.currentText()};
    if (result.json()==hud.json()) return false;
    hud=result; return true;
}
