#include "game_package.hpp"
#include <QCryptographicHash>
#include <QRegularExpression>
#include <QSaveFile>
#include <QDir>
#include "project.hpp"
#include <archive.h>
#include <archive_entry.h>
#include <cerrno>
#include <memory>

namespace GamePackage {
QString appName(const QString &projectName) {
    // Picoware imports the basename as a module. A shared namespace also keeps
    // projects named e.g. "math" from resolving to an existing firmware module.
    QString slug = projectName.normalized(QString::NormalizationForm_D);
    slug.remove(QRegularExpression("\\p{M}"));
    slug.replace(QRegularExpression("[^A-Za-z0-9]+"), "_");
    if (slug.endsWith('_')) slug.chop(1);
    if (slug.startsWith('_')) slug.remove(0,1);
    if (slug.isEmpty() || slug.size() > 192 || slug != projectName) {
        const auto id = QCryptographicHash::hash(projectName.toUtf8(), QCryptographicHash::Sha256).toHex().left(10);
        slug = (slug.isEmpty() ? QStringLiteral("Untitled") : slug.left(180)) + "_" + QString::fromLatin1(id);
    }
    return "Game_" + slug;
}

static la_ssize_t writeBytes(archive *zip, void *client, const void *data, size_t count) {
    auto *file = static_cast<QSaveFile *>(client);
    const auto written = file->write(static_cast<const char *>(data), qint64(count));
    if (written != qint64(count)) {
        archive_set_error(zip, EIO, "%s", qPrintable(file->errorString()));
        return -1;
    }
    return written;
}

static bool addFile(archive *zip, const QByteArray &path, const QByteArray &bytes) {
    std::unique_ptr<archive_entry, decltype(&archive_entry_free)> entry(archive_entry_new(), archive_entry_free);
    if (!entry) return false;
    archive_entry_set_pathname_utf8(entry.get(), path.constData());
    archive_entry_set_filetype(entry.get(), AE_IFREG);
    archive_entry_set_perm(entry.get(), 0644);
    archive_entry_set_size(entry.get(), bytes.size());
    return archive_write_header(zip,entry.get()) == ARCHIVE_OK &&
           archive_write_data(zip,bytes.constData(),bytes.size()) == bytes.size() &&
           archive_write_finish_entry(zip) == ARCHIVE_OK;
}

template<class Fill>
static QString writeZip(const QString &path, Fill fill) {
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) return file.errorString();
    std::unique_ptr<archive, decltype(&archive_write_free)> zip(archive_write_new(), archive_write_free);
    if (!zip) return "Could not allocate the ZIP writer.";
    if (archive_write_set_format_zip(zip.get()) != ARCHIVE_OK ||
        archive_write_set_bytes_per_block(zip.get(), 0) != ARCHIVE_OK ||
        archive_write_open(zip.get(), &file, nullptr, writeBytes, nullptr) != ARCHIVE_OK ||
        !fill(zip.get()) ||
        archive_write_close(zip.get()) != ARCHIVE_OK) {
        const char *reason = archive_error_string(zip.get());
        return reason ? QString::fromLocal8Bit(reason) : QStringLiteral("Could not write the ZIP contents.");
    }
    return file.commit() ? QString() : file.errorString();
}

QString archiveProject(const QString &path, const QString &manifest, const QStringList &scenes) {
    QString opening;
    auto error = projectOpeningScene(manifest,opening);
    if (!error.isEmpty()) return error;
    if (!scenes.contains(relativeProjectScene(manifest,opening))) return "The opening scene is missing from this archive.";
    const auto root = QFileInfo(manifest).absoluteDir();
    const auto result = writeZip(path,[&](archive *zip) {
        auto store = [&](const QString &source, const QString &name) {
            QFile f(source);
            if (!f.open(QIODevice::ReadOnly) || f.size()>32*1024*1024) return false;
            const auto bytes = f.readAll();
            return !bytes.isEmpty() && bytes.size()==f.size() && addFile(zip,name.toUtf8(),bytes);
        };
        if (!store(manifest,QFileInfo(manifest).fileName())) return false;
        for (const auto &name : scenes) {
            const auto source = root.filePath(name);
            if (name.contains('\\') || relativeProjectScene(manifest,source)!=name || !store(source,name)) {
                error = "Could not archive " + name;
                return false;
            }
        }
        return true;
    });
    return error.isEmpty() ? result : error;
}

QString write(const QString &path, const QString &name, const QByteArray &app, bool tiles, bool arena, const QJsonObject &info, bool flow) {
    const auto inside = QByteArray(gamesDir) + name.toLatin1() + ".py";
    QString controls = tiles
        ? "Press Center to start. Move with the arrows. Collect all gems, then press Center to restart."
        : arena ? "Move with Up/Down, turn with Left/Right and press Center to fire. Clear all rivals before your shield runs out. Press Center to restart."
        : "Use Up and Down to walk, Left and Right to turn, and Center to interact.";
    if (flow) {
        if (tiles) controls="Move with the arrows and collect the gems.";
        controls="Use Up and Down to choose a menu item and Center to select or continue. "+controls;
    }
    const auto readme = QString("%1\n%2\n\n"
        "1. Unzip the package on your computer.\n"
        "2. Copy %3 to the same path on your PicoCalc SD card. Create the games folder if needed. "
        "Check before replacing an existing game. If picoware/apps/%1.py exists, back it up off the card "
        "and move it out of Apps so Picoware loads the new version.\n"
        "3. Insert the card, start Picoware and open %1 under Applications > Games.\n\n"
        "%4 Press Back to exit. If updating an installed game, restart Picoware before opening it.\n")
        .arg(name, target, QString::fromLatin1(inside), controls).toUtf8();

    QString credits;
    for (const auto &key : {"title","author","version"}) {
        const auto text = info.value(key).toString().trimmed();
        if (!text.isEmpty()) credits += QString::fromLatin1(key) + "   " + text + "\n";
    }
    if (!credits.isEmpty()) credits += "\n";
    return writeZip(path,[&](archive *zip) {
        return addFile(zip,inside,app) && addFile(zip,"README.txt",credits.toUtf8()+readme);
    });
}
}
