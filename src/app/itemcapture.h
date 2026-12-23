#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QTimer>

#include <functional>

namespace ec {

/// The text clipboard. An interface so that the capture can be tested alone.
class Clipboard {
public:
    virtual ~Clipboard() = default;
    [[nodiscard]] virtual QString text() const = 0;
    virtual void setText(const QString &text) = 0;
};

class SystemClipboard final : public Clipboard {
public:
    [[nodiscard]] QString text() const override;
    void setText(const QString &text) override;
};

/// Gets the text of the item under the cursor: asks the game to copy it and
/// waits for it to arrive in the clipboard. Never logs clipboard contents, which
/// may be anything the user copied before.
class ItemCapture : public QObject {
    Q_OBJECT
public:
    static constexpr int pollIntervalMs = 25;
    static constexpr int timeoutMs = 600;

    explicit ItemCapture(Clipboard &clipboard, QObject *parent = nullptr);

    void setRestoreClipboard(bool restore) { m_restore = restore; }
    [[nodiscard]] bool isRunning() const { return m_timer.isActive(); }

    /// `sendCopy` makes the game copy the item. It is called exactly once.
    /// Ignored while a capture is running, so a key press is never doubled.
    void start(const std::function<void()> &sendCopy);

Q_SIGNALS:
    void captured(const QString &text);
    /// No item text arrived in time, usually as no item was under the cursor.
    void timedOut();

private:
    void poll();

    Clipboard &m_clipboard;
    QTimer m_timer;
    QElapsedTimer m_elapsed;
    QString m_previousText;
    bool m_restore = false;
};

} // namespace ec
