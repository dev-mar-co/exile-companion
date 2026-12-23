#include "platform/x11/x11platform.h"

#include <QHash>
#include <QLoggingCategory>
#include <QSocketNotifier>
#include <QTimer>

#include <xcb/xcb.h>
#include <xcb/xcb_keysyms.h>
#include <xcb/xtest.h>
#include <xkbcommon/xkbcommon-keysyms.h>

#include <algorithm>
#include <array>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <optional>
#include <utility>

Q_LOGGING_CATEGORY(lcX11, "ec.x11")

namespace ec {
namespace {

struct FreeDeleter {
    void operator()(void *p) const { std::free(p); }
};
template<typename T>
using Reply = std::unique_ptr<T, FreeDeleter>;

/// A connection of our own, apart from Qt's. This keeps our event masks and key
/// grabs from interfering with the ones Qt manages.
class Connection final : public QObject {
public:
    using Handler = std::function<void(const xcb_generic_event_t &)>;

    static std::unique_ptr<Connection> open()
    {
        int screenNumber = 0;
        std::unique_ptr<Connection> self(new Connection(xcb_connect(nullptr, &screenNumber)));
        if (xcb_connection_has_error(self->m_xcb)) {
            qCWarning(lcX11) << "Could not connect to the X server";
            return nullptr;
        }
        const auto *xtest = xcb_get_extension_data(self->m_xcb, &xcb_test_id);
        if (!xtest || !xtest->present) {
            qCWarning(lcX11) << "The X server has no XTEST extension";
            return nullptr;
        }
        auto it = xcb_setup_roots_iterator(xcb_get_setup(self->m_xcb));
        for (int i = 0; i < screenNumber; ++i)
            xcb_screen_next(&it);
        self->m_root = it.data->root;
        self->m_keySymbols = xcb_key_symbols_alloc(self->m_xcb);
        self->listen();
        return self;
    }

    ~Connection() override
    {
        if (m_keySymbols)
            xcb_key_symbols_free(m_keySymbols);
        xcb_disconnect(m_xcb);
    }

    xcb_connection_t *xcb() const { return m_xcb; }
    xcb_window_t root() const { return m_root; }
    void flush() const { xcb_flush(m_xcb); }
    void addHandler(Handler handler) { m_handlers.push_back(std::move(handler)); }

    xcb_atom_t atom(const char *name) const
    {
        const Reply<xcb_intern_atom_reply_t> reply(xcb_intern_atom_reply(
            m_xcb, xcb_intern_atom(m_xcb, 0, static_cast<uint16_t>(std::strlen(name)), name), nullptr));
        return reply ? reply->atom : static_cast<xcb_atom_t>(XCB_ATOM_NONE);
    }

    /// The first key code that produces the symbol, or 0.
    xcb_keycode_t keycode(xcb_keysym_t symbol) const
    {
        const Reply<xcb_keycode_t> codes(xcb_key_symbols_get_keycode(m_keySymbols, symbol));
        return codes ? codes.get()[0] : static_cast<xcb_keycode_t>(XCB_NO_SYMBOL);
    }

    /// Which keys are down, one bit per key code.
    Reply<xcb_query_keymap_reply_t> keymap() const
    {
        return Reply<xcb_query_keymap_reply_t>(
            xcb_query_keymap_reply(m_xcb, xcb_query_keymap(m_xcb), nullptr));
    }

private:
    explicit Connection(xcb_connection_t *xcb) : m_xcb(xcb) {}

    void listen()
    {
        m_notifier = std::make_unique<QSocketNotifier>(xcb_get_file_descriptor(m_xcb),
                                                       QSocketNotifier::Read);
        connect(m_notifier.get(), &QSocketNotifier::activated, this, &Connection::dispatch);
        // Waiting for a reply can pull events into xcb's queue, which leaves the
        // socket silent. The timer makes sure those are picked up as well.
        connect(&m_queueTimer, &QTimer::timeout, this, &Connection::dispatch);
        m_queueTimer.start(50);
    }

    void dispatch()
    {
        while (const Reply<xcb_generic_event_t> event{xcb_poll_for_event(m_xcb)}) {
            if ((event->response_type & 0x7f) == XCB_MAPPING_NOTIFY)
                xcb_refresh_keyboard_mapping(
                    m_keySymbols, reinterpret_cast<xcb_mapping_notify_event_t *>(event.get()));
            for (const Handler &handler : m_handlers)
                handler(*event);
        }
        if (xcb_connection_has_error(m_xcb)) {
            qCCritical(lcX11) << "Lost the connection to the X server";
            m_notifier->setEnabled(false);
            m_queueTimer.stop();
        }
    }

    xcb_connection_t *m_xcb = nullptr;
    xcb_window_t m_root = XCB_WINDOW_NONE;
    xcb_key_symbols_t *m_keySymbols = nullptr;
    std::unique_ptr<QSocketNotifier> m_notifier;
    QTimer m_queueTimer;
    std::vector<Handler> m_handlers;
};

template<typename Event>
const Event &as(const xcb_generic_event_t &event)
{
    return reinterpret_cast<const Event &>(event);
}

class X11Tracker final : public GameWindowTracker {
public:
    explicit X11Tracker(Connection &connection)
        : m_x(connection),
          m_activeWindowAtom(connection.atom("_NET_ACTIVE_WINDOW")),
          m_nameAtom(connection.atom("_NET_WM_NAME")),
          m_utf8Atom(connection.atom("UTF8_STRING"))
    {
        m_x.addHandler([this](const auto &event) { handle(event); });
        selectEvents(m_x.root(), XCB_EVENT_MASK_PROPERTY_CHANGE);
        m_x.flush();
    }

    void setWindowTitle(const QString &title) override
    {
        if (m_title == title)
            return;
        m_title = title;
        detach();
        readActiveWindow();
    }
    bool isAttached() const override { return m_game != XCB_WINDOW_NONE; }
    bool isActive() const override { return m_active; }
    QRect geometry() const override { return m_geometry; }
    xcb_window_t window() const { return m_game; }

private:
    void selectEvents(xcb_window_t window, uint32_t mask)
    {
        xcb_change_window_attributes(m_x.xcb(), window, XCB_CW_EVENT_MASK, &mask);
    }

    void handle(const xcb_generic_event_t &event)
    {
        switch (event.response_type & 0x7f) {
        case XCB_PROPERTY_NOTIFY: {
            const auto &e = as<xcb_property_notify_event_t>(event);
            if (e.window == m_x.root() && e.atom == m_activeWindowAtom)
                readActiveWindow();
            else if (e.window == m_focused && e.window != m_game && e.atom == m_nameAtom)
                readActiveWindow(); // Windows may get their title after being focused.
            break;
        }
        case XCB_CONFIGURE_NOTIFY:
            if (as<xcb_configure_notify_event_t>(event).window == m_game)
                updateGeometry();
            break;
        case XCB_DESTROY_NOTIFY:
            if (as<xcb_destroy_notify_event_t>(event).window == m_game)
                detach();
            break;
        default:
            break;
        }
    }

    void readActiveWindow()
    {
        const Reply<xcb_get_property_reply_t> reply(xcb_get_property_reply(
            m_x.xcb(),
            xcb_get_property(m_x.xcb(), 0, m_x.root(), m_activeWindowAtom, XCB_ATOM_WINDOW, 0, 1),
            nullptr));
        xcb_window_t active = XCB_WINDOW_NONE;
        if (reply && xcb_get_property_value_length(reply.get()) >= int(sizeof(active)))
            std::memcpy(&active, xcb_get_property_value(reply.get()), sizeof(active));

        if (m_focused != active) {
            if (m_focused != XCB_WINDOW_NONE && m_focused != m_game)
                selectEvents(m_focused, XCB_EVENT_MASK_NO_EVENT);
            m_focused = active;
            if (active != XCB_WINDOW_NONE && active != m_game)
                selectEvents(active, XCB_EVENT_MASK_PROPERTY_CHANGE);
        }

        if (active != XCB_WINDOW_NONE && active != m_game && title(active) == m_title)
            attach(active);
        setActive(active != XCB_WINDOW_NONE && active == m_game);
        m_x.flush();
    }

    QString title(xcb_window_t window) const
    {
        const Reply<xcb_get_property_reply_t> reply(xcb_get_property_reply(
            m_x.xcb(), xcb_get_property(m_x.xcb(), 0, window, m_nameAtom, m_utf8Atom, 0, 1024),
            nullptr));
        if (!reply)
            return {};
        return QString::fromUtf8(static_cast<const char *>(xcb_get_property_value(reply.get())),
                                 xcb_get_property_value_length(reply.get()));
    }

    void attach(xcb_window_t window)
    {
        const bool wasAttached = isAttached();
        m_game = window;
        selectEvents(window, XCB_EVENT_MASK_PROPERTY_CHANGE | XCB_EVENT_MASK_STRUCTURE_NOTIFY);
        updateGeometry();
        qCInfo(lcX11) << "Found the game window" << Qt::hex << window << Qt::dec << m_geometry;
        if (!wasAttached)
            Q_EMIT attachedChanged(true);
    }

    void detach()
    {
        if (!isAttached())
            return;
        setActive(false);
        m_game = XCB_WINDOW_NONE;
        m_geometry = {};
        qCInfo(lcX11) << "The game window is gone";
        Q_EMIT attachedChanged(false);
    }

    void setActive(bool active)
    {
        if (m_active == active)
            return;
        m_active = active;
        Q_EMIT activeChanged(active);
    }

    void updateGeometry()
    {
        const auto sizeCookie = xcb_get_geometry(m_x.xcb(), m_game);
        const auto originCookie = xcb_translate_coordinates(m_x.xcb(), m_game, m_x.root(), 0, 0);
        const Reply<xcb_get_geometry_reply_t> size(
            xcb_get_geometry_reply(m_x.xcb(), sizeCookie, nullptr));
        const Reply<xcb_translate_coordinates_reply_t> origin(
            xcb_translate_coordinates_reply(m_x.xcb(), originCookie, nullptr));
        if (!size || !origin)
            return;
        const QRect geometry(origin->dst_x, origin->dst_y, size->width, size->height);
        if (geometry == m_geometry)
            return;
        m_geometry = geometry;
        Q_EMIT geometryChanged(geometry);
    }

    Connection &m_x;
    const xcb_atom_t m_activeWindowAtom;
    const xcb_atom_t m_nameAtom;
    const xcb_atom_t m_utf8Atom;
    QString m_title;
    xcb_window_t m_focused = XCB_WINDOW_NONE;
    xcb_window_t m_game = XCB_WINDOW_NONE;
    bool m_active = false;
    QRect m_geometry;
};

xcb_keysym_t keysymFor(const QString &key)
{
    static const QHash<QString, xcb_keysym_t> named{
        {QStringLiteral("Space"), XKB_KEY_space},     {QStringLiteral("Tab"), XKB_KEY_Tab},
        {QStringLiteral("Enter"), XKB_KEY_Return},    {QStringLiteral("Escape"), XKB_KEY_Escape},
        {QStringLiteral("Insert"), XKB_KEY_Insert},   {QStringLiteral("Delete"), XKB_KEY_Delete},
        {QStringLiteral("Home"), XKB_KEY_Home},       {QStringLiteral("End"), XKB_KEY_End},
        {QStringLiteral("PageUp"), XKB_KEY_Page_Up},  {QStringLiteral("PageDown"), XKB_KEY_Page_Down},
        {QStringLiteral("Up"), XKB_KEY_Up},           {QStringLiteral("Down"), XKB_KEY_Down},
        {QStringLiteral("Left"), XKB_KEY_Left},       {QStringLiteral("Right"), XKB_KEY_Right},
    };
    if (key.size() == 1)
        return key.front().toLower().unicode(); // Latin-1 key symbols match Unicode.
    if (const auto it = named.constFind(key); it != named.cend())
        return *it;
    return XKB_KEY_F1 + key.sliced(1).toUInt() - 1;
}

class X11Hotkeys final : public GlobalHotkeys {
public:
    explicit X11Hotkeys(Connection &connection) : m_x(connection)
    {
        m_x.addHandler([this](const auto &event) { handle(event); });
    }

    void setBindings(std::vector<Binding> bindings) override
    {
        release();
        m_pressed.reset();
        m_bindings = std::move(bindings);
        if (m_enabled)
            grab();
    }

    void setEnabled(bool enabled) override
    {
        if (m_enabled == enabled)
            return;
        m_enabled = enabled;
        if (enabled)
            grab();
        else
            release();
    }

private:
    struct Grab {
        xcb_keycode_t keycode;
        uint16_t modifiers;
        Binding binding;
    };
    // Caps Lock and Num Lock must not change what a shortcut does.
    static constexpr std::array<uint16_t, 4> lockStates{
        0, XCB_MOD_MASK_LOCK, XCB_MOD_MASK_2, XCB_MOD_MASK_LOCK | XCB_MOD_MASK_2};
    static constexpr uint16_t relevantModifiers =
        XCB_MOD_MASK_CONTROL | XCB_MOD_MASK_SHIFT | XCB_MOD_MASK_1 | XCB_MOD_MASK_4;

    void grab()
    {
        QStringList conflicts;
        for (const Binding &binding : m_bindings) {
            const uint16_t modifiers = static_cast<uint16_t>(
                (binding.combo.ctrl ? XCB_MOD_MASK_CONTROL : 0)
                | (binding.combo.alt ? XCB_MOD_MASK_1 : 0)
                | (binding.combo.shift ? XCB_MOD_MASK_SHIFT : 0));
            const xcb_keycode_t keycode = m_x.keycode(keysymFor(binding.combo.key));
            bool ok = keycode != XCB_NO_SYMBOL;
            for (const uint16_t locks : lockStates) {
                if (!ok)
                    break;
                const auto cookie = xcb_grab_key_checked(
                    m_x.xcb(), 1, m_x.root(), modifiers | locks, keycode, XCB_GRAB_MODE_ASYNC,
                    XCB_GRAB_MODE_ASYNC);
                ok = !Reply<xcb_generic_error_t>(xcb_request_check(m_x.xcb(), cookie));
            }
            // Also kept on failure, so that a partial grab is released later.
            if (keycode != XCB_NO_SYMBOL)
                m_grabs.push_back({keycode, modifiers, binding});
            if (!ok) {
                conflicts << binding.id;
                qCWarning(lcX11).noquote() << "Shortcut not available:" << binding.combo.toString();
            }
        }
        Q_EMIT conflictsChanged(conflicts);
    }

    void release()
    {
        for (const Grab &grab : m_grabs) {
            for (const uint16_t locks : lockStates)
                xcb_ungrab_key(m_x.xcb(), grab.keycode, m_x.root(), grab.modifiers | locks);
        }
        m_grabs.clear();
        m_x.flush();
    }

    void handle(const xcb_generic_event_t &event)
    {
        const uint8_t type = event.response_type & 0x7f;
        if (type == XCB_MAPPING_NOTIFY && m_enabled) {
            release();
            grab();
            return;
        }
        if (type == XCB_KEY_RELEASE) {
            onRelease(as<xcb_key_release_event_t>(event).detail);
            return;
        }
        if (type != XCB_KEY_PRESS)
            return;
        const auto &e = as<xcb_key_press_event_t>(event);
        const auto it = std::ranges::find_if(m_grabs, [&](const Grab &grab) {
            return grab.keycode == e.detail && grab.modifiers == (e.state & relevantModifiers);
        });
        if (it == m_grabs.end())
            return;
        // Holding the key repeats the press, perhaps with fewer modifiers, which
        // may make it look like another shortcut. The first press counts.
        if (!m_pressed || m_pressed->keycode != e.detail)
            m_pressed = Pressed{e.detail, it->binding};
    }

    /// The server keeps the keyboard away from the game until the key is up.
    /// Acting any sooner would mean giving the game a key that is still down.
    void onRelease(xcb_keycode_t keycode)
    {
        if (!m_pressed || m_pressed->keycode != keycode)
            return;
        // Auto repeat also reports releases, but there the key remains down.
        const auto keymap = m_x.keymap();
        if (keymap && (keymap->keys[keycode / 8] >> (keycode % 8)) & 1)
            return;
        const Binding binding = std::exchange(m_pressed, std::nullopt)->binding;
        if (m_enabled)
            Q_EMIT triggered(binding.id, binding.combo);
    }

    Connection &m_x;
    std::vector<Binding> m_bindings;
    std::vector<Grab> m_grabs;
    bool m_enabled = false;
    struct Pressed {
        xcb_keycode_t keycode;
        Binding binding;
    };
    std::optional<Pressed> m_pressed;
};

class X11Input final : public GameInput {
public:
    explicit X11Input(Connection &connection) : m_x(connection) {}

    void sendCopy(const KeyCombo &trigger) override
    {
        const PointerState held = pointer();
        // A modifier that went up before the key of the shortcut did so unseen
        // by the game, which takes it for held until it sees another release.
        const auto letGo = [this](xcb_keycode_t keycode, bool isHeld, bool inTrigger) {
            if (!isHeld && inTrigger)
                fake(keycode, true);
            if (isHeld || inTrigger)
                fake(keycode, false);
        };
        letGo(m_x.keycode(XKB_KEY_Alt_L), held.alt, trigger.alt);
        letGo(m_x.keycode(XKB_KEY_Shift_L), held.shift, trigger.shift);

        const xcb_keycode_t ctrl = m_x.keycode(XKB_KEY_Control_L);
        const xcb_keycode_t c = m_x.keycode(XKB_KEY_c);
        if (!held.ctrl)
            fake(ctrl, true);
        fake(c, true);
        fake(c, false);
        m_x.flush();

        if (!held.ctrl) {
            // The game can miss a modifier that is released in the same instant.
            QTimer::singleShot(10, &m_x, [this, ctrl] {
                fake(ctrl, false);
                m_x.flush();
            });
        }
    }

    PointerState pointer() const override
    {
        const Reply<xcb_query_pointer_reply_t> reply(xcb_query_pointer_reply(
            m_x.xcb(), xcb_query_pointer(m_x.xcb(), m_x.root()), nullptr));
        if (!reply)
            return {};
        constexpr uint16_t buttons =
            XCB_BUTTON_MASK_1 | XCB_BUTTON_MASK_2 | XCB_BUTTON_MASK_3;
        return {
            .position = {reply->root_x, reply->root_y},
            .ctrl = (reply->mask & XCB_MOD_MASK_CONTROL) != 0,
            .alt = (reply->mask & XCB_MOD_MASK_1) != 0,
            .shift = (reply->mask & XCB_MOD_MASK_SHIFT) != 0,
            .buttonDown = (reply->mask & buttons) != 0,
        };
    }

    bool anyKeyDown() const override
    {
        const auto keymap = m_x.keymap();
        return keymap && std::ranges::any_of(keymap->keys, [](uint8_t keys) { return keys != 0; });
    }

private:
    void fake(xcb_keycode_t keycode, bool press)
    {
        if (keycode == XCB_NO_SYMBOL)
            return;
        xcb_test_fake_input(m_x.xcb(), press ? XCB_KEY_PRESS : XCB_KEY_RELEASE, keycode,
                            XCB_CURRENT_TIME, XCB_WINDOW_NONE, 0, 0, 0);
    }

    Connection &m_x;
};

class X11Overlay final : public OverlayHost {
public:
    X11Overlay(Connection &connection, X11Tracker &tracker) : m_x(connection), m_tracker(tracker) {}

    void prepare(QWindow &panel) override
    {
        // Unmanaged windows are the only ones the window manager keeps above a
        // full screen game without asking the user to configure anything.
        panel.setFlags(panel.flags() | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint
                       | Qt::BypassWindowManagerHint);
    }

    void raise(QWindow &panel) override
    {
        const uint32_t above = XCB_STACK_MODE_ABOVE;
        xcb_configure_window(m_x.xcb(), id(panel), XCB_CONFIG_WINDOW_STACK_MODE, &above);
        m_x.flush();
    }

    void focusPanel(QWindow &panel) override { focus(id(panel)); }

    void focusGame() override
    {
        if (m_tracker.window() != XCB_WINDOW_NONE)
            focus(m_tracker.window());
    }

private:
    static xcb_window_t id(const QWindow &window) { return static_cast<xcb_window_t>(window.winId()); }

    void focus(xcb_window_t window)
    {
        xcb_set_input_focus(m_x.xcb(), XCB_INPUT_FOCUS_PARENT, window, XCB_CURRENT_TIME);
        m_x.flush();
    }

    Connection &m_x;
    X11Tracker &m_tracker;
};

class X11Platform final : public Platform {
public:
    explicit X11Platform(std::unique_ptr<Connection> connection)
        : m_connection(std::move(connection)),
          m_tracker(*m_connection),
          m_hotkeys(*m_connection),
          m_input(*m_connection),
          m_overlay(*m_connection, m_tracker)
    {
    }

    QString name() const override
    {
        return qEnvironmentVariableIsSet("WAYLAND_DISPLAY") ? QStringLiteral("XWayland")
                                                            : QStringLiteral("X11");
    }
    bool isSupported() const override { return true; }
    GameWindowTracker &gameWindow() override { return m_tracker; }
    GlobalHotkeys &hotkeys() override { return m_hotkeys; }
    GameInput &input() override { return m_input; }
    OverlayHost &overlay() override { return m_overlay; }

private:
    std::unique_ptr<Connection> m_connection;
    X11Tracker m_tracker;
    X11Hotkeys m_hotkeys;
    X11Input m_input;
    X11Overlay m_overlay;
};

} // namespace

std::unique_ptr<Platform> createX11Platform()
{
    auto connection = Connection::open();
    if (!connection)
        return nullptr;
    return std::make_unique<X11Platform>(std::move(connection));
}

} // namespace ec
