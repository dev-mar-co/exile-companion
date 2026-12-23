#include "platform/null/nullplatform.h"

#include <QCursor>

namespace ec {
namespace {

class NullTracker final : public GameWindowTracker {
public:
    void setWindowTitle(const QString &) override {}
    bool isAttached() const override { return false; }
    bool isActive() const override { return false; }
    QRect geometry() const override { return {}; }
};

class NullHotkeys final : public GlobalHotkeys {
public:
    void setBindings(std::vector<Binding>) override {}
    void setEnabled(bool) override {}
};

class NullPlatform final : public Platform, GameInput, OverlayHost {
public:
    QString name() const override { return QStringLiteral("none"); }
    bool isSupported() const override { return false; }
    GameWindowTracker &gameWindow() override { return m_tracker; }
    GlobalHotkeys &hotkeys() override { return m_hotkeys; }
    GameInput &input() override { return *this; }
    OverlayHost &overlay() override { return *this; }

private:
    void sendCopy(const KeyCombo &) override {}
    PointerState pointer() const override { return {.position = QCursor::pos()}; }
    bool anyKeyDown() const override { return false; }
    void prepare(QWindow &) override {}
    void raise(QWindow &panel) override { panel.raise(); }
    void focusPanel(QWindow &panel) override { panel.requestActivate(); }
    void focusGame() override {}

    NullTracker m_tracker;
    NullHotkeys m_hotkeys;
};

} // namespace

std::unique_ptr<Platform> createNullPlatform() { return std::make_unique<NullPlatform>(); }

} // namespace ec
