#include "app/appcontext.h"

#include <QCoreApplication>
#include <QDesktopServices>
#include <QFileInfo>
#include <QUrl>

namespace ec {

AppContext *AppContext::s_instance = nullptr;

AppContext::AppContext(Settings &settings, OverlayController &overlay, PriceCheck &priceCheck,
                       ItemHistory &history, QString logFile, QObject *parent)
    : QObject(parent), m_settings(settings), m_overlay(overlay), m_priceCheck(priceCheck), m_history(history), m_logFile(std::move(logFile))
{
    Q_ASSERT(!s_instance);
    s_instance = this;
}

AppContext::~AppContext() { s_instance = nullptr; }

AppContext *AppContext::create(QQmlEngine *, QJSEngine *)
{
    Q_ASSERT(s_instance);
    QJSEngine::setObjectOwnership(s_instance, QJSEngine::CppOwnership);
    return s_instance;
}

QString AppContext::version() const { return QCoreApplication::applicationVersion(); }

QString AppContext::comboFromKey(int key, int modifiers) const
{
    const auto combo = KeyCombo::fromQtKey(key, Qt::KeyboardModifiers(modifiers));
    return combo ? combo->toString() : QString();
}

void AppContext::openLogFolder() const
{
    QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(m_logFile).absolutePath()));
}

} // namespace ec
