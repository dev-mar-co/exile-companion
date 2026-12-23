#pragma once

#include <QString>
#include <QStringList>

namespace ec::itemtext {

/// True if the text looks like an item copied from the English game client.
[[nodiscard]] bool looksLikeItem(QStringView text);

/// Splits the copied text in its `--------` sections. Line endings are
/// normalised and empty sections are dropped.
[[nodiscard]] QList<QStringList> sections(QStringView text);

} // namespace ec::itemtext
