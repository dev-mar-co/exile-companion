#include "services/config/settings.h"

#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using ec::Settings;
using namespace Qt::StringLiterals;

class TestSettings : public QObject {
    Q_OBJECT
    QTemporaryDir m_dir;
    QString path(const char *name) const { return m_dir.filePath(QString::fromLatin1(name)); }
    static void write(const QString &file, const QByteArray &content)
    {
        QFile f(file);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(content);
    }

private Q_SLOTS:
    void missingFileGivesDefaults()
    {
        Settings settings(path("missing.json"));
        QVERIFY(settings.load().ok());
        QCOMPARE(settings.theme(), u"auto"_s);
        QCOMPARE(settings.quickCheckHotkey(), u"Ctrl + D"_s);
    }
    void roundTrip()
    {
        const QString file = path("sub/dir/roundtrip.json");
        {
            Settings settings(file);
            settings.setTheme(u"dark"_s);
            settings.setAccent(QColor(u"#e5484d"_s));
            settings.setUiScale(1.15);
            settings.setLanguage(u"pt_BR"_s);
            settings.setLeague(u"HC Example"_s);
            settings.setTolerance(5);
            settings.setSellers(u"any"_s);
            settings.setKeepHistory(false);
            QCOMPARE(settings.setHotkey(u"quickCheck"_s, u"F6"_s), QString());
        } // Pending changes are written on destruction.
        Settings settings(file);
        QVERIFY(settings.load().ok());
        QCOMPARE(settings.theme(), u"dark"_s);
        QCOMPARE(settings.accent(), QColor(u"#e5484d"_s));
        QCOMPARE(settings.uiScale(), 1.15);
        QCOMPARE(settings.language(), u"pt_BR"_s);
        QCOMPARE(settings.league(), u"HC Example"_s);
        QCOMPARE(settings.quickCheckHotkey(), u"F6"_s);
        QCOMPARE(settings.tolerance(), 5);
        QCOMPARE(settings.sellers(), u"any"_s);
        QVERIFY(!settings.keepHistory());
    }
    void privateLeague()
    {
        Settings settings(path("private.json"));
        QVERIFY(!settings.setPrivateLeague(u"Friends"_s));
        QVERIFY(!settings.setPrivateLeague(u"(PL123)"_s.left(5)));
        QCOMPARE(settings.league(), QString());
        QVERIFY(settings.setPrivateLeague(u" Friends (PL12345) "_s));
        QCOMPARE(settings.league(), u"Friends (PL12345)"_s);
    }
    void corruptFileIsKept()
    {
        const QString file = path("corrupt.json");
        write(file, "{ not json");
        Settings settings(file);
        const auto status = settings.load();
        QVERIFY(!status.ok());
        QCOMPARE(status.error().code, u"settings.invalid"_s);
        QCOMPARE(settings.theme(), u"auto"_s);
        QVERIFY(QFile::exists(file + u".invalid"_s));
    }
    void newerVersionIsNotMisread()
    {
        const QString file = path("newer.json");
        write(file, R"({"version": 999, "theme": "dark"})");
        Settings settings(file);
        QVERIFY(!settings.load().ok());
        QCOMPARE(settings.theme(), u"auto"_s);
    }
    void invalidValuesAreIgnored()
    {
        const QString file = path("values.json");
        write(file, R"({"version": 1, "theme": "pink", "accent": "nope", "uiScale": 99, "tolerance": -3, "sellers": "friends",
                        "quickCheckHotkey": "Ctrl + C", "pinnedCheckHotkey": 5})");
        Settings settings(file);
        QVERIFY(settings.load().ok());
        QCOMPARE(settings.theme(), u"auto"_s);
        QVERIFY(settings.accent().isValid());
        QCOMPARE(settings.uiScale(), 1.5);
        QCOMPARE(settings.tolerance(), 0);
        QCOMPARE(settings.sellers(), u"securable"_s);
        QCOMPARE(settings.quickCheckHotkey(), u"Ctrl + D"_s);
    }
    void swappedHotkeysLoad()
    {
        const QString file = path("swapped.json");
        write(file, R"({"version": 1, "quickCheckHotkey": "Ctrl + Alt + D", "pinnedCheckHotkey": "Ctrl + D"})");
        Settings settings(file);
        QVERIFY(settings.load().ok());
        QCOMPARE(settings.quickCheckHotkey(), u"Ctrl + Alt + D"_s);
        QCOMPARE(settings.pinnedCheckHotkey(), u"Ctrl + D"_s);
    }
    void hotkeyRules()
    {
        Settings settings(path("hotkeys.json"));
        QSignalSpy changed(&settings, &Settings::changed);
        QCOMPARE(settings.setHotkey(u"quickCheck"_s, u"Ctrl + C"_s), u"reserved"_s);
        QCOMPARE(settings.setHotkey(u"quickCheck"_s, u"D"_s), u"unsafe"_s);
        QCOMPARE(settings.setHotkey(u"quickCheck"_s, u"Ctrl + Alt + D"_s), u"duplicate"_s);
        QCOMPARE(settings.setHotkey(u"quickCheck"_s, u"?"_s), u"invalid"_s);
        QCOMPARE(settings.setHotkey(u"other"_s, u"F6"_s), u"invalid"_s);
        QCOMPARE(changed.count(), 0);
    }
};

QTEST_GUILESS_MAIN(TestSettings)
#include "tst_settings.moc"
