#include "game_package.hpp"
#include "device_install.hpp"
#include <QCryptographicHash>
#include <QDialog>
#include <QDir>
#include <QFile>
#include <QInputDialog>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QProcess>
#include <QProgressBar>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTimer>
#include <QVBoxLayout>

namespace {
class TransferDialog : public QDialog {
public:
    using QDialog::QDialog;
    // The device may be replacing the previous app. Finish the transaction or
    // let the inactivity timer release the serial port before closing.
    void reject() override {}
};

struct CommandResult {
    QString output, error;
};

CommandResult run(QWidget *parent, const QString &exe, const QStringList &args, const QString &message) {
    TransferDialog dialog(parent);
    dialog.setWindowTitle("Install on PicoCalc");
    dialog.setWindowFlag(Qt::WindowCloseButtonHint,false);
    dialog.setMinimumWidth(420);
    QVBoxLayout layout(&dialog);
    QLabel detail(message);
    QProgressBar progress;
    progress.setRange(0,0);
    layout.addWidget(&detail);
    layout.addWidget(&progress);

    QProcess process;
    auto env = QProcessEnvironment::systemEnvironment();
    env.insert("PYTHONUNBUFFERED","1");
    process.setProcessEnvironment(env);
    process.setProcessChannelMode(QProcess::MergedChannels);
    QTimer watchdog;
    watchdog.setSingleShot(true);
    watchdog.setInterval(60000);
    CommandResult result;
    QByteArray output;
    qsizetype consumed = 0;
    auto read = [&] {
        output += process.readAll();
        qsizetype end;
        while ((end = output.indexOf('\n', consumed)) >= 0) {
            const QByteArray line = output.mid(consumed,end-consumed).trimmed();
            if (line.startsWith("STUDIO: ")) detail.setText(QString::fromUtf8(line.mid(8)));
            consumed = end+1;
        }
    };
    QObject::connect(&process,&QProcess::readyRead,&dialog,[&] { watchdog.start(); read(); });
    QObject::connect(&watchdog,&QTimer::timeout,&dialog,[&] {
        result.error = "Timed out waiting for mpremote. Reconnect the board and retry.";
        process.kill();
    });
    QObject::connect(&process,&QProcess::finished,&dialog,[&](int code,QProcess::ExitStatus status) {
        read();
        if (result.error.isEmpty() && (code != 0 || status != QProcess::NormalExit))
            result.error = "mpremote could not complete the command.";
        dialog.accept();
    });
    QObject::connect(&process,&QProcess::errorOccurred,&dialog,[&](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart) {
            result.error = process.errorString();
            dialog.accept();
        }
    });
    QTimer::singleShot(0,&dialog,[&] { watchdog.start(); process.start(exe,args); });
    dialog.exec();
    result.output = QString::fromUtf8(output).trimmed();
    return result;
}

bool store(const QString &path, const QByteArray &bytes) {
    QFile f(path);
    return f.open(QIODevice::WriteOnly) && f.write(bytes)==bytes.size() && f.flush();
}

QString commandError(const CommandResult &cmd) {
    return cmd.output.isEmpty() ? cmd.error : cmd.error + "\n" + cmd.output.right(2000);
}
}

InstallResult installOnPicoCalc(QWidget *parent, const QString &name, const QByteArray &app) {
    QString tool = QStandardPaths::findExecutable("mpremote");
    if (tool.isEmpty())
        tool = QStandardPaths::findExecutable("mpremote",{QDir::home().filePath(".local/bin")});
    if (tool.isEmpty()) return {{}, "Install mpremote with 'uv tool install mpremote' or 'pipx install mpremote', "
                                    "then make it available on PATH and retry."};
    const auto list = run(parent,tool,{"connect","list"},"Looking for a connected PicoCalc…");
    if (!list.error.isEmpty()) return {{},commandError(list)};
    // Raspberry Pi MicroPython CDC interface. The on-device script checks the
    // Picoware board ID before mounting the SD card or changing any files.
    const QRegularExpression pico(R"(^(.+?)\s+(\S+)\s+2e8a:0005(?:\s|$))",
                                  QRegularExpression::CaseInsensitiveOption);
    QStringList ports, devices, serials;
    for (const auto &line : list.output.split('\n')) {
        const auto match = pico.match(line.trimmed());
        if (!match.hasMatch()) continue;
        ports << match.captured(1);
        serials << match.captured(2);
        devices << (match.captured(2)=="None" ? ports.last() : ports.last()+"  ("+match.captured(2)+")");
    }
    if (ports.isEmpty()) return {{}, "No PicoCalc USB serial port found. Connect a powered PicoCalc "
                                     "with a USB data cable and start Picoware normally."};
    int index = 0;
    if (ports.size()>1) {
        bool ok = false;
        const QString choice = QInputDialog::getItem(parent,"Install on PicoCalc","Choose the connected PicoCalc",
                                                      devices,0,false,&ok);
        if (!ok) return {{},{},true};
        index = devices.indexOf(choice);
    }
    const QString device = ports[index];
    const QString serial = serials[index];
    const QString selector = serial != "None" && serials.count(serial)==1 ? "id:"+serial : "port:"+device;
    const QByteArray digest = QCryptographicHash::hash(app,QCryptographicHash::Sha256).toHex();
    QTemporaryDir tmp;
    QFile script(":/scene/install_app.py");
    if (!tmp.isValid() || !QDir(tmp.path()).mkdir("upload") || !script.open(QIODevice::ReadOnly) ||
        !store(tmp.filePath("upload/game.bin"),app))
        return {device,"Could not prepare the temporary install files."};

    const auto installer = "APP_NAME = '"+name.toLatin1()+"'\nEXPECTED = '"+digest+"'\n";
    const auto source = script.readAll();
    const QString path = tmp.filePath("install.py");
    QByteArray approved, legacyApproved;
    for (;;) {
        if (!store(path,installer+"APPROVED = '"+approved+"'\nLEGACY_APPROVED = '"+legacyApproved+"'\n"+source))
            return {device,"Could not prepare the install script."};
        // Keep Picoware stopped during the prompt. Booting the desktop here can
        // take the USB connection away before the approved transfer begins.
        const auto cmd = run(parent,tool,{"connect",selector,"soft-reset","mount",tmp.filePath("upload"),
                                         "run",path,"umount","exec","--no-follow",
                                         "if not conflict:\n import time, machine\n time.sleep_ms(100)\n machine.reset()"},
                             "Connecting to "+device+"…");
        bool verified = false, legacy = false;
        QByteArray conflict;
        for (const auto &raw : cmd.output.split('\n')) {
            const auto line = raw.trimmed();
            if (line.startsWith("STUDIO_ERROR ")) return {device,line.mid(13)};
            if (line == "STUDIO_VERIFIED "+QString::fromLatin1(digest)) verified = true;
            const auto match = QRegularExpression("^STUDIO_(CONFLICT|LEGACY) ([0-9a-f]{64})$").match(line);
            if (match.hasMatch()) {
                legacy = match.captured(1)=="LEGACY";
                conflict = match.captured(2).toLatin1();
            }
        }
        if (!cmd.error.isEmpty()) {
            const QString context = verified ? "The SD app was verified. Restart Picoware to finish.\n" : QString();
            return {device,context+commandError(cmd)};
        }
        if (verified) return {device,{}};
        auto &approval = legacy ? legacyApproved : approved;
        if (conflict.isEmpty() || !approval.isEmpty())
            return {device,"The PicoCalc did not confirm the SD checksum. Reconnect and retry."};

        const auto dest = QString::fromLatin1(GamePackage::gamesDir)+name+".py";
        const auto message = legacy
            ? "Picoware may load picoware/apps/"+name+".py before the game. Install and verify "+dest+
              ", then rename the Apps copy to "+name+".py.studio-previous?"
            : "The SD card already contains a different file at "+dest+". Replace it with this build?";
        QMessageBox prompt(QMessageBox::Warning, legacy ? "Move game to Games?" : "Replace installed game?",
                           message, QMessageBox::Cancel, parent);
        auto *replace = prompt.addButton(legacy ? "Back Up and Install" : "Replace", QMessageBox::AcceptRole);
        prompt.setDefaultButton(QMessageBox::Cancel);
        prompt.exec();
        if (prompt.clickedButton() != replace) {
            const auto reset = run(parent, tool, {"connect",selector,"resume","reset"}, "Restarting Picoware…");
            if (!reset.error.isEmpty()) return {device,"Install cancelled. Restart Picoware manually.\n"+commandError(reset)};
            return {device,{},true};
        }
        approval = conflict;
    }
}
