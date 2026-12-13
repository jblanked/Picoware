#include "studio_log.hpp"
#include <QApplication>
#include <QDateTime>
#include <QDebug>
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QMenu>
#include <QMessageBox>
#include <QMutex>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollBar>
#include <QSysInfo>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>
#include <cstdio>

namespace StudioLog {
namespace {
QString fileName;
QtMessageHandler previous = nullptr;
QMutex mutex;
constexpr qint64 limit = 1024 * 1024;

void append(const QString &level, const QString &message) {
    const auto line = QString("%1 [%2] %3 %4\n")
        .arg(QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs))
        .arg(QCoreApplication::applicationPid()).arg(level, message.left(4096).simplified()).toUtf8();
    QMutexLocker lock(&mutex);
    QFile file(fileName);
    if (file.size() + line.size() > limit) {
        const auto old = fileName + ".1";
        if (QFile::exists(old) && !QFile::remove(old)) return;
        if (!QFile::rename(fileName, old)) return;
    }
    if (file.open(QIODevice::WriteOnly | QIODevice::Append, QFile::ReadOwner | QFile::WriteOwner))
        file.write(line); // Close on each entry so the last message survives an abnormal exit.
}

void handle(QtMsgType type, const QMessageLogContext &context, const QString &message) {
    const char *level = type == QtWarningMsg ? "WARN" : type == QtCriticalMsg ? "ERROR" :
                        type == QtFatalMsg ? "FATAL" : type == QtInfoMsg ? "INFO" : "DEBUG";
    if (type != QtDebugMsg) append(level, message);
    if (previous) previous(type, context, message);
    else std::fprintf(stderr, "%s\n", qPrintable(qFormatLogMessage(type, context, message)));
}

class DialogLog final : public QObject {
  public:
    using QObject::QObject;
    bool eventFilter(QObject *object, QEvent *event) override {
        if (event->type() == QEvent::Show) {
            auto *box = qobject_cast<QMessageBox *>(object);
            if (box && (box->icon() == QMessageBox::Warning || box->icon() == QMessageBox::Critical))
                append(box->icon() == QMessageBox::Warning ? "WARN" : "ERROR",
                       box->windowTitle() + " · " + box->text());
        }
        return false;
    }
};
}

QString path() { return fileName; }

void start(const QString &base) {
    if (!fileName.isEmpty()) return;
    if (base.isEmpty() || !QDir(base).mkpath("logs")) {
        qWarning("Could not create the Studio log folder.");
        return;
    }
    fileName = QDir(base).filePath("logs/studio.log");
    previous = qInstallMessageHandler(handle);
    qApp->installEventFilter(new DialogLog(qApp));
    qInfo().noquote() << "Pico Scene Studio" << qApp->applicationVersion() << "started on"
                      << QSysInfo::prettyProductName() << QSysInfo::currentCpuArchitecture()
                      << "Qt" << qVersion() << qApp->platformName();
    QObject::connect(qApp, &QCoreApplication::aboutToQuit, [] { qInfo("Studio closing"); });
    QObject::connect(qApp, &QObject::destroyed, [] { qInstallMessageHandler(previous); });
}

void addMenuActions(QMenu *menu) {
    auto openFolder = [menu] {
        const QFileInfo log(path());
        if (!log.exists()) {
            QMessageBox::warning(menu, "Studio log", "Cannot write the Studio log. " + path());
        } else if (!QDesktopServices::openUrl(QUrl::fromLocalFile(log.absolutePath()))) {
            QMessageBox::information(menu, "Studio log", QDir::toNativeSeparators(log.absoluteFilePath()));
        }
    };
    menu->addAction("View Log…", menu, [menu, openFolder] {
        QDialog dialog(menu->parentWidget());
        dialog.setWindowTitle("Studio Log");
        dialog.resize(820, 460);
        auto *layout = new QVBoxLayout(&dialog);
        auto *text = new QPlainTextEdit;
        text->setReadOnly(true);
        layout->addWidget(text);
        auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close);
        layout->addWidget(buttons);
        auto refresh = [text] {
            QFile file(path());
            if (!file.open(QIODevice::ReadOnly)) {
                text->setPlainText("Cannot read the Studio log. " + file.errorString());
                return;
            }
            text->setPlainText(QString::fromUtf8(file.read(limit)));
            text->verticalScrollBar()->setValue(text->verticalScrollBar()->maximum());
        };
        QObject::connect(buttons->addButton("Refresh", QDialogButtonBox::ActionRole),
                         &QPushButton::clicked, &dialog, refresh);
        QObject::connect(buttons->addButton("Open Log Folder", QDialogButtonBox::ActionRole),
                         &QPushButton::clicked, &dialog, openFolder);
        QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
        QTimer::singleShot(0, &dialog, refresh);
        dialog.exec();
    });
    menu->addAction("Open Log Folder", menu, openFolder);
}
}
