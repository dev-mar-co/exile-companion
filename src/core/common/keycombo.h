#pragma once

#include <QString>

#include <optional>

namespace ec {

/// A keyboard shortcut in a platform neutral form, such as `Ctrl + Alt + D`.
struct KeyCombo {
    bool ctrl = false;
    bool alt = false;
    bool shift = false;
    /// Canonical key name: `A`-`Z`, `0`-`9`, `F1`-`F24` or a name from namedKeys().
    QString key;

    static std::optional<KeyCombo> parse(QStringView text);
    /// Builds a combo from a Qt key event. Returns nothing for lone modifiers
    /// and for keys that cannot be used as a global shortcut.
    static std::optional<KeyCombo> fromQtKey(int key, Qt::KeyboardModifiers modifiers);

    [[nodiscard]] QString toString() const;
    /// True if the game itself uses this combination, so it must not be taken.
    [[nodiscard]] bool isReservedByGame() const;
    /// True if it has a modifier or is a function key, and so is safe while chatting.
    [[nodiscard]] bool isSafeGlobalShortcut() const;

    bool operator==(const KeyCombo &) const = default;
};

} // namespace ec
