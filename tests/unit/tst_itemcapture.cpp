#include "app/itemcapture.h"

#include <QSignalSpy>
#include <QTest>

using namespace ec;
using namespace Qt::StringLiterals;

namespace {
class FakeClipboard final : public Clipboard {
public:
    QString content;
    QString text() const override { return content; }
    void setText(const QString &text) override { content = text; }
};
const QString ring = u"Item Class: Rings\nRarity: Rare"_s;
} // namespace

class TestItemCapture : public QObject {
    Q_OBJECT
private Q_SLOTS:
    void capturesAndKeepsItem()
    {
        FakeClipboard clipboard{};
        clipboard.content = u"mine"_s;
        ItemCapture capture(clipboard);
        QSignalSpy captured(&capture, &ItemCapture::captured);
        capture.start([&] { QTimer::singleShot(60, &capture, [&] { clipboard.content = ring; }); });
        QVERIFY(captured.wait(1000));
        QCOMPARE(captured.at(0).at(0).toString(), ring);
        QCOMPARE(clipboard.content, ring);
        QVERIFY(!capture.isRunning());
    }
    void restoresWhenAsked()
    {
        FakeClipboard clipboard{};
        clipboard.content = u"mine"_s;
        ItemCapture capture(clipboard);
        capture.setRestoreClipboard(true);
        QSignalSpy captured(&capture, &ItemCapture::captured);
        capture.start([&] { clipboard.content = ring; });
        QVERIFY(captured.wait(1000));
        QCOMPARE(clipboard.content, u"mine"_s);
    }
    void previousItemIsNotMistakenForNewOne()
    {
        FakeClipboard clipboard{};
        clipboard.content = ring;
        ItemCapture capture(clipboard);
        QSignalSpy captured(&capture, &ItemCapture::captured);
        QSignalSpy timedOut(&capture, &ItemCapture::timedOut);
        capture.start([] {});
        QVERIFY(timedOut.wait(2000));
        QCOMPARE(captured.count(), 0);
    }
    void failureGivesTheClipboardBack()
    {
        FakeClipboard clipboard{};
        clipboard.content = u"mine"_s;
        ItemCapture capture(clipboard);
        QSignalSpy timedOut(&capture, &ItemCapture::timedOut);
        capture.start([] {});
        QVERIFY(timedOut.wait(2000));
        QCOMPARE(clipboard.content, u"mine"_s);
    }
    void copiesOncePerStart()
    {
        FakeClipboard clipboard{};
        ItemCapture capture(clipboard);
        int copies = 0;
        capture.start([&] { ++copies; });
        capture.start([&] { ++copies; });
        QCOMPARE(copies, 1);
    }
};

QTEST_GUILESS_MAIN(TestItemCapture)
#include "tst_itemcapture.moc"
