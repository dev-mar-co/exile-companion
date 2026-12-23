#include "app/itemcapture.h"

#include "core/item/itemtext.h"

#include <QClipboard>
#include <QGuiApplication>
#include <QLoggingCategory>

Q_LOGGING_CATEGORY(lcCapture, "ec.capture")

namespace ec {
namespace {

// Written before every copy. An empty clipboard would not do: Plasma's clipboard
// manager puts the old content back, which could be the previous item.
const QString marker = QStringLiteral("[Exile Companion] waiting for the item");

} // namespace

QString SystemClipboard::text() const { return QGuiApplication::clipboard()->text(); }
void SystemClipboard::setText(const QString &text) { QGuiApplication::clipboard()->setText(text); }

ItemCapture::ItemCapture(Clipboard &clipboard, QObject *parent)
    : QObject(parent), m_clipboard(clipboard)
{
    m_timer.setInterval(pollIntervalMs);
    connect(&m_timer, &QTimer::timeout, this, &ItemCapture::poll);
}

void ItemCapture::start(const std::function<void()> &sendCopy)
{
    if (isRunning())
        return;
    m_previousText = m_clipboard.text();
    if (itemtext::looksLikeItem(m_previousText) || m_previousText == marker)
        m_previousText.clear();
    m_clipboard.setText(marker);
    sendCopy();
    m_elapsed.start();
    m_timer.start();
}

void ItemCapture::poll()
{
    const QString text = m_clipboard.text();
    if (itemtext::looksLikeItem(text)) {
        m_timer.stop();
        qCInfo(lcCapture) << "Item text received after" << m_elapsed.elapsed() << "ms";
        if (m_restore && !m_previousText.isEmpty())
            m_clipboard.setText(m_previousText);
        m_previousText.clear();
        Q_EMIT captured(text);
        return;
    }
    if (m_elapsed.elapsed() < timeoutMs)
        return;
    m_timer.stop();
    // Nothing was copied, so leave the clipboard as the user had it. If the text
    // is not our marker, someone else wrote to it meanwhile and it stays.
    if (text == marker)
        m_clipboard.setText(m_previousText);
    m_previousText.clear();
    qCInfo(lcCapture) << "No item text arrived";
    Q_EMIT timedOut();
}

} // namespace ec
