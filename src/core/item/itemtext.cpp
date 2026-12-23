#include "core/item/itemtext.h"

#include <utility>

namespace ec::itemtext {

bool looksLikeItem(QStringView text)
{
    // Uncut gems have no "Item Class" line, so they start with the rarity.
    return text.startsWith(QLatin1StringView("Item Class: "))
        || text.startsWith(QLatin1StringView("Rarity: "));
}

QList<QStringList> sections(QStringView text)
{
    QList<QStringList> result;
    QStringList current;
    const auto flush = [&] {
        while (!current.isEmpty() && current.last().isEmpty())
            current.removeLast();
        if (!current.isEmpty())
            result.append(std::exchange(current, {}));
    };

    for (QStringView line : text.split(u'\n')) {
        if (line.endsWith(u'\r'))
            line.chop(1);
        if (line == QLatin1StringView("--------"))
            flush();
        else if (!line.isEmpty() || !current.isEmpty())
            current.append(line.toString());
    }
    flush();
    return result;
}

} // namespace ec::itemtext
