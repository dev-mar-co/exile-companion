#pragma once

#include "app/history/itemhistory.h"
#include "app/overlaycontroller.h"
#include "app/price/pricecheck.h"

#include <QQmlEngine>

namespace ec {

/// Lets QML see the settings type without making the services depend on QML.
struct SettingsForeign {
    Q_GADGET
    QML_FOREIGN(ec::Settings)
    QML_NAMED_ELEMENT(Settings)
    QML_UNCREATABLE("Provided by App")
};

/// The `App` singleton: the single entry point from QML to the application.
class AppContext : public QObject {
    Q_OBJECT
    QML_NAMED_ELEMENT(App)
    QML_SINGLETON
    Q_PROPERTY(ec::Settings *settings READ settings CONSTANT)
    Q_PROPERTY(ec::OverlayController *overlay READ overlay CONSTANT)
    Q_PROPERTY(ec::PriceCheck *priceCheck READ priceCheck CONSTANT)
    Q_PROPERTY(ec::ItemHistory *history READ history CONSTANT)
    Q_PROPERTY(QString version READ version CONSTANT)
    Q_PROPERTY(QString logFile READ logFile CONSTANT)

public:
    AppContext(Settings &settings, OverlayController &overlay, PriceCheck &priceCheck,
               ItemHistory &history, QString logFile, QObject *parent = nullptr);
    ~AppContext() override;

    /// Called by the QML engine. The application creates the instance first.
    static AppContext *create(QQmlEngine *engine, QJSEngine *scriptEngine);

    [[nodiscard]] Settings *settings() const { return &m_settings; }
    [[nodiscard]] OverlayController *overlay() const { return &m_overlay; }
    [[nodiscard]] PriceCheck *priceCheck() const { return &m_priceCheck; }
    [[nodiscard]] ItemHistory *history() const { return &m_history; }
    [[nodiscard]] QString version() const;
    [[nodiscard]] QString logFile() const { return m_logFile; }

    /// Text of a shortcut for a Qt key event, or empty while it is incomplete.
    Q_INVOKABLE QString comboFromKey(int key, int modifiers) const;
    Q_INVOKABLE void openLogFolder() const;

private:
    static AppContext *s_instance;
    Settings &m_settings;
    OverlayController &m_overlay;
    PriceCheck &m_priceCheck;
    ItemHistory &m_history;
    QString m_logFile;
};

} // namespace ec
