#include "services/config/settings.h"

#include "core/common/keycombo.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLoggingCategory>
#include <QRegularExpression>
#include <QSaveFile>

#include <algorithm>

Q_LOGGING_CATEGORY(lcSettings, "ec.settings")

namespace ec {

Settings::Settings(QString filePath, QObject *parent)
    : QObject(parent), m_filePath(std::move(filePath))
{
    m_saveTimer.setSingleShot(true);
    m_saveTimer.setInterval(400);
    connect(&m_saveTimer, &QTimer::timeout, this, [this] { (void)save(); });
}

Settings::~Settings()
{
    if (m_saveTimer.isActive())
        (void)save();
}

template<typename T>
void Settings::assign(T &field, const T &value)
{
    if (field == value)
        return;
    field = value;
    m_saveTimer.start();
    Q_EMIT changed();
}

void Settings::setTheme(const QString &value)
{
    static const QStringList allowed{QStringLiteral("auto"), QStringLiteral("light"),
                                     QStringLiteral("dark")};
    if (allowed.contains(value))
        assign(m_data.theme, value);
}

void Settings::setAccent(const QColor &value)
{
    if (value.isValid())
        assign(m_data.accent, QColor(value.rgb()));
}

void Settings::setUiScale(qreal value)
{
    assign(m_data.uiScale, std::clamp(value, 0.8, 1.5));
}

void Settings::setReduceMotion(bool value) { assign(m_data.reduceMotion, value); }

void Settings::setLanguage(const QString &value)
{
    static const QStringList allowed{QStringLiteral("auto"), QStringLiteral("en"),
                                     QStringLiteral("pt_BR")};
    if (allowed.contains(value))
        assign(m_data.language, value);
}

void Settings::setRestoreClipboard(bool value) { assign(m_data.restoreClipboard, value); }

void Settings::setLeague(const QString &value) { assign(m_data.league, value.trimmed()); }

bool Settings::isPrivateLeague(const QString &name)
{
    static const QRegularExpression pattern(QStringLiteral(R"(^\S.*\(PL\d+\)$)"));
    return name.trimmed().contains(pattern);
}

bool Settings::setPrivateLeague(const QString &name)
{
    if (!isPrivateLeague(name))
        return false;
    setLeague(name);
    return true;
}

void Settings::setTolerance(int value) { assign(m_data.tolerance, std::clamp(value, 0, 50)); }

void Settings::setSellers(const QString &value)
{
    static const QStringList allowed{QStringLiteral("securable"), QStringLiteral("available"),
                                     QStringLiteral("online"), QStringLiteral("any")};
    if (allowed.contains(value))
        assign(m_data.sellers, value);
}

void Settings::setKeepHistory(bool value) { assign(m_data.keepHistory, value); }

void Settings::setGameWindowTitle(const QString &value)
{
    if (!value.trimmed().isEmpty())
        assign(m_data.gameWindowTitle, value.trimmed());
}

QString Settings::setHotkey(const QString &action, const QString &text)
{
    const bool quick = action == QLatin1StringView("quickCheck");
    if (!quick && action != QLatin1StringView("pinnedCheck"))
        return QStringLiteral("invalid");

    const auto combo = KeyCombo::parse(text);
    if (!combo)
        return QStringLiteral("invalid");
    if (combo->isReservedByGame())
        return QStringLiteral("reserved");
    if (!combo->isSafeGlobalShortcut())
        return QStringLiteral("unsafe");

    const QString canonical = combo->toString();
    if (canonical == (quick ? m_data.pinnedCheckHotkey : m_data.quickCheckHotkey))
        return QStringLiteral("duplicate");
    assign(quick ? m_data.quickCheckHotkey : m_data.pinnedCheckHotkey, canonical);
    return {};
}

void Settings::resetHotkeys()
{
    const Data defaults;
    assign(m_data.quickCheckHotkey, defaults.quickCheckHotkey);
    assign(m_data.pinnedCheckHotkey, defaults.pinnedCheckHotkey);
}

Status Settings::load()
{
    QFile file(m_filePath);
    if (!file.exists())
        return success();
    if (!file.open(QIODevice::ReadOnly))
        return Error{QStringLiteral("settings.read"), file.errorString()};

    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &parseError);
    file.close();

    const QJsonObject root = document.object();
    const int version = root.value(QLatin1StringView("version")).toInt();
    if (!document.isObject() || version < 1 || version > currentVersion) {
        const QString backup = m_filePath + QStringLiteral(".invalid");
        QFile::remove(backup);
        QFile::copy(m_filePath, backup);
        const QString detail = document.isObject()
            ? QStringLiteral("unsupported version %1").arg(version)
            : parseError.errorString();
        qCWarning(lcSettings).noquote() << "Settings ignored, copy kept at" << backup << "-" << detail;
        return Error{QStringLiteral("settings.invalid"), detail};
    }

    QSignalBlocker blocker(this);
    const auto text = [&](QLatin1StringView key, const QString &fallback) {
        return root.value(key).toString(fallback);
    };
    const auto flag = [&](QLatin1StringView key, bool fallback) {
        return root.value(key).toBool(fallback);
    };
    setTheme(text(QLatin1StringView("theme"), m_data.theme));
    setAccent(QColor::fromString(text(QLatin1StringView("accent"), m_data.accent.name())));
    setUiScale(root.value(QLatin1StringView("uiScale")).toDouble(m_data.uiScale));
    setReduceMotion(flag(QLatin1StringView("reduceMotion"), m_data.reduceMotion));
    setLanguage(text(QLatin1StringView("language"), m_data.language));
    setRestoreClipboard(flag(QLatin1StringView("restoreClipboard"), m_data.restoreClipboard));
    setLeague(text(QLatin1StringView("league"), m_data.league));
    setTolerance(root.value(QLatin1StringView("tolerance")).toInt(m_data.tolerance));
    setSellers(text(QLatin1StringView("sellers"), m_data.sellers));
    setKeepHistory(flag(QLatin1StringView("keepHistory"), m_data.keepHistory));
    setGameWindowTitle(text(QLatin1StringView("gameWindowTitle"), m_data.gameWindowTitle));

    // Both hotkeys are read before either is applied: the stored pair may be a
    // swap of the defaults, which setHotkey() would refuse as a duplicate.
    const auto quick = KeyCombo::parse(text(QLatin1StringView("quickCheckHotkey"), m_data.quickCheckHotkey));
    const auto pinned = KeyCombo::parse(text(QLatin1StringView("pinnedCheckHotkey"), m_data.pinnedCheckHotkey));
    const auto usable = [](const std::optional<KeyCombo> &c) {
        return c && !c->isReservedByGame() && c->isSafeGlobalShortcut();
    };
    if (usable(quick) && usable(pinned) && *quick != *pinned) {
        m_data.quickCheckHotkey = quick->toString();
        m_data.pinnedCheckHotkey = pinned->toString();
    }

    m_saveTimer.stop();
    blocker.unblock();
    Q_EMIT changed();
    return success();
}

Status Settings::save()
{
    m_saveTimer.stop();
    const QJsonObject root{
        {QStringLiteral("version"), currentVersion},
        {QStringLiteral("theme"), m_data.theme},
        {QStringLiteral("accent"), m_data.accent.name()},
        {QStringLiteral("uiScale"), m_data.uiScale},
        {QStringLiteral("reduceMotion"), m_data.reduceMotion},
        {QStringLiteral("language"), m_data.language},
        {QStringLiteral("quickCheckHotkey"), m_data.quickCheckHotkey},
        {QStringLiteral("pinnedCheckHotkey"), m_data.pinnedCheckHotkey},
        {QStringLiteral("restoreClipboard"), m_data.restoreClipboard},
        {QStringLiteral("league"), m_data.league},
        {QStringLiteral("tolerance"), m_data.tolerance},
        {QStringLiteral("sellers"), m_data.sellers},
        {QStringLiteral("keepHistory"), m_data.keepHistory},
        {QStringLiteral("gameWindowTitle"), m_data.gameWindowTitle},
    };

    QDir().mkpath(QFileInfo(m_filePath).absolutePath());
    QSaveFile file(m_filePath);
    if (!file.open(QIODevice::WriteOnly) || file.write(QJsonDocument(root).toJson()) < 0
        || !file.commit()) {
        qCWarning(lcSettings).noquote() << "Could not save the settings:" << file.errorString();
        return Error{QStringLiteral("settings.write"), file.errorString()};
    }
    return success();
}

} // namespace ec
