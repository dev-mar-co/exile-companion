#include "core/common/keycombo.h"

#include <QStringList>

#include <algorithm>
#include <array>

namespace ec {
namespace {

struct NamedKey {
    QLatin1StringView name;
    int qtKey;
};

constexpr std::array namedKeys{
    NamedKey{QLatin1StringView("Space"), Qt::Key_Space},
    NamedKey{QLatin1StringView("Tab"), Qt::Key_Tab},
    NamedKey{QLatin1StringView("Enter"), Qt::Key_Return},
    NamedKey{QLatin1StringView("Escape"), Qt::Key_Escape},
    NamedKey{QLatin1StringView("Insert"), Qt::Key_Insert},
    NamedKey{QLatin1StringView("Delete"), Qt::Key_Delete},
    NamedKey{QLatin1StringView("Home"), Qt::Key_Home},
    NamedKey{QLatin1StringView("End"), Qt::Key_End},
    NamedKey{QLatin1StringView("PageUp"), Qt::Key_PageUp},
    NamedKey{QLatin1StringView("PageDown"), Qt::Key_PageDown},
    NamedKey{QLatin1StringView("Up"), Qt::Key_Up},
    NamedKey{QLatin1StringView("Down"), Qt::Key_Down},
    NamedKey{QLatin1StringView("Left"), Qt::Key_Left},
    NamedKey{QLatin1StringView("Right"), Qt::Key_Right},
};

std::optional<QString> canonicalKey(QStringView text)
{
    if (text.size() == 1) {
        const QChar c = text.front().toUpper();
        if ((c >= u'A' && c <= u'Z') || (c >= u'0' && c <= u'9'))
            return QString(c);
        return std::nullopt;
    }
    if (text.startsWith(u'F', Qt::CaseInsensitive)) {
        bool ok = false;
        const int number = text.sliced(1).toInt(&ok);
        if (ok && number >= 1 && number <= 24)
            return QStringLiteral("F%1").arg(number);
    }
    const auto it = std::ranges::find_if(namedKeys, [&](const NamedKey &k) {
        return text.compare(k.name, Qt::CaseInsensitive) == 0;
    });
    if (it == namedKeys.end())
        return std::nullopt;
    return QString(it->name);
}

} // namespace

std::optional<KeyCombo> KeyCombo::parse(QStringView text)
{
    KeyCombo combo;
    for (QStringView part : text.split(u'+')) {
        part = part.trimmed();
        if (part.compare(QLatin1StringView("Ctrl"), Qt::CaseInsensitive) == 0) {
            combo.ctrl = true;
        } else if (part.compare(QLatin1StringView("Alt"), Qt::CaseInsensitive) == 0) {
            combo.alt = true;
        } else if (part.compare(QLatin1StringView("Shift"), Qt::CaseInsensitive) == 0) {
            combo.shift = true;
        } else {
            const auto key = canonicalKey(part);
            if (!key || !combo.key.isEmpty())
                return std::nullopt;
            combo.key = *key;
        }
    }
    if (combo.key.isEmpty())
        return std::nullopt;
    return combo;
}

std::optional<KeyCombo> KeyCombo::fromQtKey(int key, Qt::KeyboardModifiers modifiers)
{
    KeyCombo combo;
    combo.ctrl = modifiers.testFlag(Qt::ControlModifier);
    combo.alt = modifiers.testFlag(Qt::AltModifier);
    combo.shift = modifiers.testFlag(Qt::ShiftModifier);

    if ((key >= Qt::Key_A && key <= Qt::Key_Z) || (key >= Qt::Key_0 && key <= Qt::Key_9)) {
        combo.key = QString(QChar(key));
    } else if (key >= Qt::Key_F1 && key <= Qt::Key_F24) {
        combo.key = QStringLiteral("F%1").arg(key - Qt::Key_F1 + 1);
    } else {
        const auto it = std::ranges::find(namedKeys, key, &NamedKey::qtKey);
        if (it == namedKeys.end())
            return std::nullopt;
        combo.key = QString(it->name);
    }
    return combo;
}

QString KeyCombo::toString() const
{
    QStringList parts;
    if (ctrl)
        parts << QStringLiteral("Ctrl");
    if (alt)
        parts << QStringLiteral("Alt");
    if (shift)
        parts << QStringLiteral("Shift");
    parts << key;
    return parts.join(QStringLiteral(" + "));
}

bool KeyCombo::isReservedByGame() const
{
    static const QStringList reserved{
        QStringLiteral("Ctrl + C"), QStringLiteral("Ctrl + V"), QStringLiteral("Ctrl + A"),
        QStringLiteral("Ctrl + F"), QStringLiteral("Ctrl + Enter"), QStringLiteral("Home"),
        QStringLiteral("Delete"), QStringLiteral("Enter"), QStringLiteral("Escape"),
        QStringLiteral("Up"), QStringLiteral("Down"), QStringLiteral("Left"),
        QStringLiteral("Right"),
    };
    return reserved.contains(toString());
}

bool KeyCombo::isSafeGlobalShortcut() const
{
    const bool functionKey = key.size() > 1 && key.front() == u'F' && key.at(1).isDigit();
    return ctrl || alt || functionKey || (shift && key == QLatin1StringView("Space"));
}

} // namespace ec
