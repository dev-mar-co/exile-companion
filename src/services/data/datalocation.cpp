#include "services/data/datalocation.h"

#include <QDir>
#include <QFileInfo>

namespace ec::datalocation {

QStringList candidates(const QString &applicationDir, const QString &language)
{
    const QDir dir(applicationDir);
    return {
        // Beside the executable: Windows and the build tree.
        QDir::cleanPath(dir.filePath(QStringLiteral("data/") + language)),
        // Linux packages.
        QDir::cleanPath(dir.filePath(QStringLiteral("../share/exile-companion/data/") + language)),
        // A macOS bundle.
        QDir::cleanPath(dir.filePath(QStringLiteral("../Resources/data/") + language)),
    };
}

QString find(const QString &applicationDir, const QString &language)
{
    for (const QString &path : candidates(applicationDir, language)) {
        if (QFileInfo::exists(path + QStringLiteral("/manifest.json")))
            return path;
    }
    return {};
}

} // namespace ec::datalocation
