#include "blender.hpp"
#include "asset_document.hpp"
#include <QDataStream>
#include <QJsonDocument>
#include <QProgressDialog>
#include <QFile>
#include <QDialog>
#include <QEventLoop>
#include <QPushButton>
#include <QDir>
#include <QLabel>
#include <QProcess>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTimer>
#include <memory>
#ifdef Q_OS_WIN
#include <qt_windows.h>
#else
#include <cerrno>
#include <csignal>
#endif

namespace Blender {
// An interactive Blender session can outlive Studio. Watch its startup without
// taking ownership of the user's Blender process.
static bool exited(qint64 pid) {
    if (pid <= 0) return false;
#ifdef Q_OS_WIN
    HANDLE handle = OpenProcess(SYNCHRONIZE, FALSE, DWORD(pid));
    if (!handle) return GetLastError() == ERROR_INVALID_PARAMETER;
    const bool done = WaitForSingleObject(handle, 0) == WAIT_OBJECT_0;
    CloseHandle(handle);
    return done;
#else
    return ::kill(pid_t(pid), 0) == -1 && errno == ESRCH;
#endif
}

static void logDetail(const QTemporaryDir &session, const QString &name) {
    QFile file(session.filePath(name));
    if (!file.open(QIODevice::ReadOnly)) return;
    file.seek(qMax<qint64>(0, file.size() - 4096));
    const auto text = QString::fromUtf8(file.read(4096)).trimmed();
    if (!text.isEmpty()) qWarning().noquote() << "Blender:" << text;
}

QString executable(QString configured) {
    QStringList candidates;
    if (!configured.trimmed().isEmpty()) {
        candidates << QDir::fromNativeSeparators(configured.trimmed());
    } else {
        candidates << QStandardPaths::findExecutable("blender");
#if defined(Q_OS_MACOS)
        candidates << "/Applications/Blender.app" << QDir::homePath() + "/Applications/Blender.app";
#elif defined(Q_OS_WIN)
        QDir foundation(qEnvironmentVariable("ProgramFiles", "C:/Program Files") + "/Blender Foundation");
        for (const auto &folder : foundation.entryList({"Blender *"}, QDir::Dirs, QDir::Name | QDir::Reversed))
            candidates << foundation.filePath(folder + "/blender.exe");
#endif
    }
    for (auto path : candidates) {
#ifdef Q_OS_MACOS
        if (path.endsWith(".app", Qt::CaseInsensitive)) path += "/Contents/MacOS/Blender";
#endif
        QFileInfo file(path);
        if (file.isAbsolute() && file.isFile() && file.isExecutable()) return file.absoluteFilePath();
    }
    return {};
}

static void write(const QTemporaryDir &session, const QString &name, const QByteArray &data) {
    QFile file(session.filePath(name));
    if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size() || !file.flush())
        throw file.errorString();
}

static void prepare(QProcess &process, const QTemporaryDir &session, const Asset &draft) {
    const auto configured = QSettings("PicoGameEngine", "SceneStudio").value(setting).toString();
    const auto path = executable(configured);
    qInfo().noquote() << "Blender executable:" << (path.isEmpty() ? "not found " + configured : path);
    if (path.isEmpty()) throw QString("Choose Blender in Options → Editor Settings… → Blender before editing.");
    if (!session.isValid()) throw session.errorString();
    write(session, "draft.sprite3d", draft.mesh);
    if (!draft.uv.isEmpty()) write(session, "draft.sprite3d.uv", draft.uv);
    if (!draft.texture.isEmpty()) {
        write(session, "draft.sprite3d.rgb565", draft.texture);
    }
    const auto script = session.filePath("session.py");
    if (!QFile::copy(":/scene/blender_session.py", script) ||
        !QFile::copy(":/scene/bridge.zip", session.filePath("bridge.zip")))
        throw QString("Could not prepare the bundled Picoware Blender bridge.");

    process.setProgram(path);
    process.setArguments({"--factory-startup", "--disable-autoexec", "--python-exit-code", "1", "--python", script});
    auto env = QProcessEnvironment::systemEnvironment();
    if (env.contains("STUDIO_APPDIR")) {
        const auto dir = env.value("STUDIO_APPDIR");
        auto paths = env.value("LD_LIBRARY_PATH").split(':');
        paths.removeAll(dir + "/usr/lib");
        if (paths.isEmpty()) env.remove("LD_LIBRARY_PATH");
        else env.insert("LD_LIBRARY_PATH", paths.join(':'));
        env.remove("QT_PLUGIN_PATH");
        env.remove("STUDIO_APPDIR");
        process.setProcessEnvironment(env);
    }
}

std::optional<Asset> bake(QWidget *parent, const author::Document &doc, int pose) {
    const auto &clip = doc.clip;
    if (clip.side > 64 || clip.elevation > 45)
        throw QString("Blender supports up to 64 pixels and 45° elevation. Adjust these or use Bake in Studio.");
    QTemporaryDir session;
    QProcess process;
    prepare(process, session, doc.compile("Draft", false));
    const int count = clip.animated ? clip.poses.size() : 1;
    const QStringList front{"POS_X", "NEG_Y", "NEG_X", "POS_Y"};
    const QJsonObject options{{"resolution", clip.side}, {"directions", clip.views}, {"poses", count},
                              {"loop", clip.loop}, {"playback_fps", clip.fps}, {"forward", front.at(clip.front)},
                              {"elevation", clip.elevation}, {"pixel_art", clip.palette}, {"outline", clip.outline}};
    write(session, "bake.json", QJsonDocument(options).toJson());
    for (int i = 0; i < count; ++i) {
        QByteArray points;
        QDataStream data(&points, QIODevice::WriteOnly);
        data.setByteOrder(QDataStream::LittleEndian);
        data.setFloatingPointPrecision(QDataStream::SinglePrecision);
        for (const auto &face : doc.posed(clip.animated ? i : pose))
            for (const auto &v : face.v) data << v.p.x() << v.p.y() << v.p.z();
        write(session, QString("pose-%1").arg(i), points);
    }

    auto args = process.arguments();
    args.prepend("--background");
    process.setArguments(args);
    process.setStandardOutputFile(QProcess::nullDevice());
    QProgressDialog wait("Rendering billboard frames in Blender…", "Cancel", 0, 0, parent);
    wait.setWindowTitle("Bake in Blender");
    wait.setMinimumDuration(0);
    QObject::connect(&process, &QProcess::finished, &wait, &QDialog::accept);
    QObject::connect(&process, &QProcess::errorOccurred, &wait, [&wait](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart) wait.reject();
    });
    qInfo() << "Blender background bake:" << count << "poses," << clip.views << "views";
    process.start();
    if (process.state() != QProcess::NotRunning) wait.exec();
    if (process.error() == QProcess::FailedToStart) throw process.errorString();
    if (wait.wasCanceled() || process.state() != QProcess::NotRunning) {
        qInfo("Blender bake cancelled");
        // This is a private background renderer. Interactive edit sessions are detached.
        if (process.state() != QProcess::NotRunning) {
            process.kill();
            process.waitForFinished();
        }
        return std::nullopt;
    }
    qInfo() << "Blender bake exit:" << process.exitCode() << process.exitStatus();
    QFile detail(session.filePath("error"));
    if (detail.open(QIODevice::ReadOnly)) {
        logDetail(session, "traceback");
        throw QString::fromUtf8(detail.read(1024));
    }
    if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0)
        throw QString("Blender bake failed. ") + QString::fromLocal8Bit(process.readAllStandardError().right(600));
    Asset result;
    QString error;
    if (!readBillboard(session.filePath("bake.bin"), result, error)) throw error;
    if (result.poses != count || result.directions != clip.views || result.resolution != clip.side)
        throw QString("Blender returned an unexpected billboard size or frame count.");
    return result;
}

std::optional<Asset> edit(Asset draft, QLabel &status, QPushButton &cancel) {
    auto exchange = std::make_shared<QTemporaryDir>();
    auto &session = *exchange;
    QProcess process;
    prepare(process, session, draft);
    QSettings settings("PicoGameEngine", "SceneStudio");
    const auto closeKey = QStringLiteral("tools/blenderCloseAfterSend");
    if (settings.value(closeKey, false).toBool()) write(session, "close_after_send", {});
    // A detached process lets users keep their Blender document open after sending or cancelling.
#ifdef Q_OS_UNIX
    // Unix can unlink this temporary file even when the detached editor remains open.
    process.setStandardErrorFile(session.filePath("stderr"));
#endif
    qint64 pid = 0;
    if (!process.startDetached(&pid)) throw QString("Cannot start Blender. ") + process.errorString();
    qInfo() << "Blender edit launched, PID" << pid << "triangles" << draft.mesh.size() / 40;

    QEventLoop wait;
    QObject::connect(&cancel, &QPushButton::clicked, &wait, &QEventLoop::quit);
    auto read = [&](QString name, int limit) {
        QFile file(session.filePath(name));
        if (!file.open(QIODevice::ReadOnly)) throw file.errorString();
        return file.read(limit + 1);
    };
    QTimer poll;
    bool opened = false, earlyExit = false, ready = false;
    QObject::connect(&poll, &QTimer::timeout, &wait, [&] {
        if (QFile::exists(session.filePath("error"))) wait.quit();
        else if (QFile::exists(session.filePath("ready"))) {
            ready = true;
            wait.quit();
        } else if (QFile::exists(session.filePath("closed"))) wait.quit();
        else if (!opened && QFile::exists(session.filePath("opened"))) {
            opened = true;
            qInfo() << "Blender bridge opened, PID" << pid;
            status.setText("Waiting for Send to Studio…");
        } else if (!opened && exited(pid)) {
            earlyExit = true;
            wait.quit();
        }
    });
    QTimer::singleShot(30000, &wait, [&] {
        if (!opened) {
            qWarning() << "Blender has not opened after 30 seconds, PID" << pid;
            logDetail(session, "stderr");
            status.setText("Still starting. If Blender did not open, cancel and check its path in Editor Settings.");
        }
    });
    poll.start(250);
    wait.exec();
    if (!ready) {
        if (QFile::exists(session.filePath("error"))) {
            logDetail(session, "traceback");
            throw QString::fromUtf8(read("error", 1024)) + "\nSee Help → Open Log Folder.";
        }
        if (earlyExit) {
            logDetail(session, "stderr");
            throw QString("Blender exited before opening the draft. See Help → Open Log Folder.");
        }
        qInfo() << "Blender session ended without changes, PID" << pid;
        return std::nullopt;
    }
    draft.mesh = read("edited.sprite3d", 2048 * 40);
    if (!draft.uv.isEmpty() || QFile::exists(session.filePath("edited.uv"))) {
        draft.uv = read("edited.uv", 2048 * 24);
        if (draft.uv.isEmpty()) throw QString("Blender returned an empty UV map.");
    }
    draft.editor.clear(); // Face indices and quad pairings may have changed.
    Asset checked;
    QString error;
    if (!unpackAsset(draft.pack(), checked, error)) throw error;
    qInfo() << "Blender edit received, PID" << pid << "triangles" << checked.faces.size();
    const bool close = QFile::exists(session.filePath("close_after_send"));
    settings.setValue(closeKey, close);
    if (close) {
        // Keep the acknowledgement readable for Blender's timer after edit() returns.
        // Losing the acknowledgement must never discard an otherwise valid draft.
        QFile accepted(session.filePath("accepted"));
        if (accepted.open(QIODevice::WriteOnly)) {
            qInfo() << "Blender close after send acknowledged, PID" << pid;
            QTimer::singleShot(10000, [exchange] {});
        } else {
            qWarning() << "Could not acknowledge Blender close request:" << accepted.errorString();
        }
    }
    return checked;
}
}
