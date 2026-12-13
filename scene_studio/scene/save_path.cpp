#include "save_path.hpp"
#include "game_package.hpp"
#include <QDir>
#include <QFileDialog>
#include <QMessageBox>

QString chooseSavePath(QWidget *parent, const QString &title, const QString &suggestion,
                       const QString &filters, bool appModule) {
    QFileDialog dialog(parent, title, suggestion, filters);
    dialog.setAcceptMode(QFileDialog::AcceptSave);
    if (dialog.exec() != QDialog::Accepted) return {};
    const auto chosen = dialog.selectedFiles().value(0);
    if (chosen.isEmpty()) return {};
    auto filter = dialog.selectedNameFilter();
    if (!filter.contains("*.")) filter = filters.section(";;",0,0);
    const QString suffix = filter.section('*', -1).section(')', 0, 0);
    QString path = chosen;
    if (appModule) {
        const QFileInfo target(chosen);
        QString base = target.fileName();
        if (base.endsWith(".py", Qt::CaseInsensitive)) base.chop(3);
        if (base.startsWith("Game_")) base.remove(0,5);
        path = target.dir().filePath(GamePackage::appName(base) + ".py");
    } else {
        const auto ext = QFileInfo(chosen).suffix();
        if (ext.isEmpty() || !filters.contains("(*." + ext + ")", Qt::CaseInsensitive))
            path += suffix;
    }
    // Qt already checked the typed name. A changed destination may be a different file.
    if (path != chosen && QFileInfo::exists(path)) {
        QMessageBox confirm(QMessageBox::Warning, title, "Replace the existing file?\n" +
            QDir::toNativeSeparators(path), QMessageBox::Yes | QMessageBox::Cancel, parent);
        confirm.setTextFormat(Qt::PlainText);
        confirm.setDefaultButton(QMessageBox::Cancel);
        if (confirm.exec() != QMessageBox::Yes) return {};
    }
    return path;
}
