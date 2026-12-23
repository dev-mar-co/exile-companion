#include "services/logging/logger.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMutex>

#include <cstdio>

namespace ec::logging {
namespace {

struct State {
    QMutex mutex;
    QFile file;
    qint64 maxBytes = 0;
};

State &state()
{
    static State instance;
    return instance;
}

const char *levelName(QtMsgType type)
{
    switch (type) {
    case QtDebugMsg: return "debug";
    case QtInfoMsg: return "info";
    case QtWarningMsg: return "warn";
    case QtCriticalMsg: return "error";
    case QtFatalMsg: return "fatal";
    }
    return "?";
}

/// Must not log: it runs inside the message handler.
void rotate(QFile &file)
{
    const QString path = file.fileName();
    const QString previous = path + QStringLiteral(".1");
    file.close();
    QFile::remove(previous);
    QFile::rename(path, previous);
    (void)file.open(QIODevice::WriteOnly | QIODevice::Append);
}

void handler(QtMsgType type, const QMessageLogContext &context, const QString &message)
{
    const QByteArray line = QStringLiteral("%1 %2 [%3] %4\n")
                                .arg(QDateTime::currentDateTime().toString(Qt::ISODateWithMs),
                                     QLatin1StringView(levelName(type)),
                                     QString::fromUtf8(context.category ? context.category : "app"),
                                     message)
                                .toUtf8();
    State &s = state();
    const QMutexLocker lock(&s.mutex);
    std::fwrite(line.constData(), 1, static_cast<size_t>(line.size()), stderr);
    if (s.file.isOpen()) {
        if (s.file.size() + line.size() > s.maxBytes)
            rotate(s.file);
        s.file.write(line);
        s.file.flush();
    }
}

} // namespace

void install(const QString &filePath, qint64 maxBytes)
{
    QString openError;
    {
        State &s = state();
        const QMutexLocker lock(&s.mutex);
        s.file.close();
        s.maxBytes = maxBytes;
        if (!filePath.isEmpty()) {
            QDir().mkpath(QFileInfo(filePath).absolutePath());
            s.file.setFileName(filePath);
            if (!s.file.open(QIODevice::WriteOnly | QIODevice::Append))
                openError = s.file.errorString();
        }
        qInstallMessageHandler(handler);
    }
    if (!openError.isEmpty())
        qWarning("Could not open the log file: %s", qUtf8Printable(openError));
}

void uninstall()
{
    qInstallMessageHandler(nullptr);
    State &s = state();
    const QMutexLocker lock(&s.mutex);
    s.file.close();
}

} // namespace ec::logging
