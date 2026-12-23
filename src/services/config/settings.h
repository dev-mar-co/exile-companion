#pragma once

#include "core/common/result.h"

#include <QColor>
#include <QObject>
#include <QTimer>

namespace ec {

/// User preferences, stored as versioned JSON. Invalid values are rejected by
/// the setters, so every reader can trust what it gets. Changes are written
/// shortly after they happen and on destruction.
class Settings : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString theme READ theme WRITE setTheme NOTIFY changed)
    Q_PROPERTY(QColor accent READ accent WRITE setAccent NOTIFY changed)
    Q_PROPERTY(qreal uiScale READ uiScale WRITE setUiScale NOTIFY changed)
    Q_PROPERTY(bool reduceMotion READ reduceMotion WRITE setReduceMotion NOTIFY changed)
    Q_PROPERTY(QString language READ language WRITE setLanguage NOTIFY changed)
    Q_PROPERTY(QString quickCheckHotkey READ quickCheckHotkey NOTIFY changed)
    Q_PROPERTY(QString pinnedCheckHotkey READ pinnedCheckHotkey NOTIFY changed)
    Q_PROPERTY(bool restoreClipboard READ restoreClipboard WRITE setRestoreClipboard NOTIFY changed)
    Q_PROPERTY(QString league READ league WRITE setLeague NOTIFY changed)
    Q_PROPERTY(int tolerance READ tolerance WRITE setTolerance NOTIFY changed)
    Q_PROPERTY(QString sellers READ sellers WRITE setSellers NOTIFY changed)
    Q_PROPERTY(bool keepHistory READ keepHistory WRITE setKeepHistory NOTIFY changed)
    Q_PROPERTY(QString gameWindowTitle READ gameWindowTitle WRITE setGameWindowTitle NOTIFY changed)

public:
    static constexpr int currentVersion = 1;

    explicit Settings(QString filePath, QObject *parent = nullptr);
    ~Settings() override;

    /// Reads the file. A missing file is not an error. An unreadable file is
    /// kept as `<name>.invalid` and the defaults stay in use.
    Status load();
    Status save();

    [[nodiscard]] QString theme() const { return m_data.theme; }
    [[nodiscard]] QColor accent() const { return m_data.accent; }
    [[nodiscard]] qreal uiScale() const { return m_data.uiScale; }
    [[nodiscard]] bool reduceMotion() const { return m_data.reduceMotion; }
    [[nodiscard]] QString language() const { return m_data.language; }
    [[nodiscard]] QString quickCheckHotkey() const { return m_data.quickCheckHotkey; }
    [[nodiscard]] QString pinnedCheckHotkey() const { return m_data.pinnedCheckHotkey; }
    [[nodiscard]] bool restoreClipboard() const { return m_data.restoreClipboard; }
    /// Empty until the user has chosen one.
    [[nodiscard]] QString league() const { return m_data.league; }
    /// By how many percent a value may be worse than that of the item.
    [[nodiscard]] int tolerance() const { return m_data.tolerance; }
    /// Whose listings a search starts with: `securable` (instant buyout),
    /// `available`, `online` or `any`.
    [[nodiscard]] QString sellers() const { return m_data.sellers; }
    [[nodiscard]] bool keepHistory() const { return m_data.keepHistory; }
    [[nodiscard]] QString gameWindowTitle() const { return m_data.gameWindowTitle; }

    void setTheme(const QString &value);
    void setAccent(const QColor &value);
    void setUiScale(qreal value);
    void setReduceMotion(bool value);
    void setLanguage(const QString &value);
    void setRestoreClipboard(bool value);
    void setLeague(const QString &value);
    /// Sets a private league, which the trade site does not list. False if this is
    /// not its full name, such as "My League (PL12345)".
    Q_INVOKABLE bool setPrivateLeague(const QString &name);
    [[nodiscard]] Q_INVOKABLE static bool isPrivateLeague(const QString &name);
    void setTolerance(int value);
    void setSellers(const QString &value);
    void setKeepHistory(bool value);
    void setGameWindowTitle(const QString &value);

    /// Sets one of the hotkeys: `quickCheck` or `pinnedCheck`. Returns an empty
    /// string on success, or why it was refused: `invalid`, `reserved`,
    /// `unsafe` or `duplicate`.
    Q_INVOKABLE QString setHotkey(const QString &action, const QString &combo);
    Q_INVOKABLE void resetHotkeys();

Q_SIGNALS:
    void changed();

private:
    struct Data {
        QString theme = QStringLiteral("auto");
        QColor accent = QColor(0x3D, 0x7E, 0xFF);
        qreal uiScale = 1.0;
        bool reduceMotion = false;
        QString language = QStringLiteral("auto");
        QString quickCheckHotkey = QStringLiteral("Ctrl + D");
        QString pinnedCheckHotkey = QStringLiteral("Ctrl + Alt + D");
        bool restoreClipboard = false;
        QString league;
        int tolerance = 10;
        QString sellers = QStringLiteral("securable");
        bool keepHistory = true;
        QString gameWindowTitle = QStringLiteral("Path of Exile 2");
    };

    template<typename T>
    void assign(T &field, const T &value);

    QString m_filePath;
    Data m_data;
    QTimer m_saveTimer;
};

} // namespace ec
