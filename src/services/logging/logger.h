#pragma once

#include <QString>

namespace ec::logging {

/// Sends every Qt log message to `filePath` as well as to stderr. The previous
/// file is kept as `<name>.1` once the limit is reached. Safe to call from any
/// thread. Passing an empty path logs to stderr only.
void install(const QString &filePath, qint64 maxBytes = 2 * 1024 * 1024);

/// Restores Qt's default handler and closes the file.
void uninstall();

} // namespace ec::logging
