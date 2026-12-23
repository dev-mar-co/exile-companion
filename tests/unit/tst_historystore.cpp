#include "services/history/historystore.h"

#include <QFile>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;
using namespace ec;

class TestHistoryStore : public QObject {
    Q_OBJECT
    QTemporaryDir m_dir;
    QString path(const QString &name) const { return m_dir.filePath(name); }

    static HistoryEntry entry(const QString &text, const QDateTime &time = QDateTime::currentDateTime())
    {
        HistoryEntry entry;
        entry.time = time;
        entry.text = text;
        entry.name = u"Name of "_s + text;
        entry.rarity = u"rare"_s;
        entry.league = u"Standard"_s;
        return entry;
    }

private Q_SLOTS:
    void roundTrip()
    {
        const QString file = path(u"sub/history.json"_s);
        {
            HistoryStore store(file);
            QVERIFY(store.load().ok());
            const QString first = store.record(entry(u"one\r\nlínea"_s));
            store.record(entry(u"two"_s));
            store.setResult(first, Money{0.25, u"divine"_s}, 12);
        } // Written on destruction.
        HistoryStore store(file);
        QVERIFY(store.load().ok());
        QCOMPARE(store.entries().size(), 2);
        QCOMPARE(store.entries().at(0).text, u"two"_s);
        QCOMPARE(store.entries().at(0).total, -1);
        QVERIFY(!store.entries().at(0).price);
        const HistoryEntry &one = store.entries().at(1);
        QCOMPARE(one.text, u"one\r\nlínea"_s);
        QCOMPARE(one.price, (Money{0.25, u"divine"_s}));
        QCOMPARE(one.total, 12);
        QCOMPARE(one.league, u"Standard"_s);
        QVERIFY(std::abs(one.time.secsTo(QDateTime::currentDateTime())) < 60);
    }
    void sameItemContinuesForAWhile()
    {
        HistoryStore store(path(u"same.json"_s));
        const QDateTime now = QDateTime::currentDateTime();
        const QString id = store.record(entry(u"ring"_s, now.addSecs(-7'200)));
        store.setResult(id, Money{1, u"divine"_s}, 3);
        // Two hours later it is worth a line of its own.
        const QString later = store.record(entry(u"ring"_s, now));
        QVERIFY(later != id);
        store.setResult(later, Money{2, u"divine"_s}, 3);
        store.record(entry(u"bow"_s, now));
        QCOMPARE(store.record(entry(u"ring"_s, now.addSecs(60))), later);
        QCOMPARE(store.entries().size(), 3);
        QCOMPARE(store.entries().first().id, later); // The newest again.
        QCOMPARE(store.entries().first().price->amount, 2.);
        HistoryEntry elsewhere = entry(u"ring"_s, now);
        elsewhere.league = u"Hardcore"_s;
        QVERIFY(store.record(elsewhere) != later);
    }
    void withoutALeagueAtFirst()
    {
        HistoryStore store(path(u"league.json"_s));
        HistoryEntry early = entry(u"ring"_s);
        early.league.clear();
        const QString id = store.record(early);
        QCOMPARE(store.record(entry(u"ring"_s)), id);
        QCOMPARE(store.entries().size(), 1);
        QCOMPARE(store.entries().first().league, u"Standard"_s);
    }
    void oldestGoFirst()
    {
        HistoryStore store(path(u"limit.json"_s));
        for (int i = 0; i < HistoryStore::limit + 5; ++i)
            store.record(entry(QString::number(i)));
        QCOMPARE(store.entries().size(), HistoryStore::limit);
        QCOMPARE(store.entries().last().text, u"5"_s);
    }
    void removeAndClear()
    {
        const QString file = path(u"clear.json"_s);
        HistoryStore store(file);
        const QString id = store.record(entry(u"one"_s));
        store.record(entry(u"two"_s));
        store.remove(id);
        QVERIFY(!store.find(id));
        QCOMPARE(store.entries().size(), 1);
        QVERIFY(store.save().ok());
        store.clear();
        HistoryStore again(file); // Gone from the file at once.
        QVERIFY(again.load().ok());
        QVERIFY(again.entries().isEmpty());
    }
    void damagedFileIsKept()
    {
        const QString name = path(u"damaged.json"_s);
        QFile file(name);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("{ no");
        file.close();
        HistoryStore store(name);
        QCOMPARE(store.load().error().code, u"history.invalid"_s);
        QVERIFY(store.entries().isEmpty());
        QVERIFY(QFile::exists(name + u".invalid"_s));
    }
};

QTEST_GUILESS_MAIN(TestHistoryStore)
#include "tst_historystore.moc"
