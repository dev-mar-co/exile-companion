#pragma once

#include <QString>
#include <QStringList>

namespace ec::datalocation {

/// Where a data pack may be, relative to the directory of the executable.
[[nodiscard]] QStringList candidates(const QString &applicationDir, const QString &language);

/// The first candidate that holds a pack, or an empty string.
[[nodiscard]] QString find(const QString &applicationDir, const QString &language);

} // namespace ec::datalocation
